// SPDX-FileCopyrightText: 2026 Cavanshirpro
// SPDX-License-Identifier: LGPL-3.0-only

#include "../internal.hpp"
#include <openssl/pem.h>
#include <openssl/crypto.h>
#include <openssl/kdf.h>
#include <climits>
#include <algorithm>
#include <openssl/rand.h>
#ifdef YLPLUGIN_WITH_SODIUM
#include <sodium.h>
#endif

extern "C" {
int ylp_ascon_aead_encrypt(unsigned char*,unsigned long long*,const unsigned char*,unsigned long long,const unsigned char*,unsigned long long,const unsigned char*,const unsigned char*,const unsigned char*);
int ylp_ascon_aead_decrypt(unsigned char*,unsigned long long*,unsigned char*,const unsigned char*,unsigned long long,const unsigned char*,unsigned long long,const unsigned char*,const unsigned char*);
}
namespace ylp {
std::string hex(std::span<const uint8_t> bytes) {
    static constexpr char chars[]="0123456789abcdef";
    std::string out; out.reserve(bytes.size()*2);
    for(auto b:bytes) { out+=chars[b>>4]; out+=chars[b&15]; }
    return out;
}
Bytes unhex(const std::string& s) {
    require(s.size()%2==0,Code::invalid_metadata,"hex must have even length");
    auto nibble=[](char c)->uint8_t {
        if(c>='0'&&c<='9') return static_cast<uint8_t>(c-'0');
        if(c>='a'&&c<='f') return static_cast<uint8_t>(c-'a'+10);
        if(c>='A'&&c<='F') return static_cast<uint8_t>(c-'A'+10);
        fail(Code::invalid_metadata,"invalid hex digit");
    };
    Bytes out; out.reserve(s.size()/2);
    for(size_t i=0;i<s.size();i+=2) out.push_back(static_cast<uint8_t>((nibble(s[i])<<4)|nibble(s[i+1])));
    return out;
}
Bytes sha256(std::span<const uint8_t> input) {
    Bytes out(32); unsigned n=0;
    require(EVP_Digest(input.data(),input.size(),out.data(),&n,EVP_sha256(),nullptr)==1&&n==32,
            Code::integrity,"SHA256 failure"); return out;
}
namespace {
struct Suite {
    const char* name; const char* evp; size_t key, nonce, tag, overhead;
};
constexpr Suite suites[]={
    {"none","",0,0,0,0},
    {"aes-256-gcm","AES-256-GCM",32,12,16,0},
    {"chacha20-poly1305","ChaCha20-Poly1305",32,12,16,0},
    {"aes-128-gcm","AES-128-GCM",16,12,16,0},
    {"aes-192-gcm","AES-192-GCM",24,12,16,0},
    {"aes-128-ccm","AES-128-CCM",16,12,16,0},
    {"aes-256-ccm","AES-256-CCM",32,12,16,0},
    {"aes-128-gcm-siv","AES-128-GCM-SIV",16,12,16,0},
    {"aes-256-gcm-siv","AES-256-GCM-SIV",32,12,16,0},
    {"aes-256-ocb","AES-256-OCB",32,12,16,0},
    {"aes-256-siv","AES-256-SIV",64,12,16,1},
    {"xchacha20-poly1305","",32,24,16,40},
    {"aegis-128l","",16,16,32,48},
    {"aegis-256","",32,32,32,64},
    {"ascon-aead128","ASCON-AEAD128",16,16,16,32},
    {"aes-256-gcm+chacha20-poly1305","",32,24,32,56},
};
constexpr uint8_t last_suite=static_cast<uint8_t>(EncryptionSuite::aes_256_gcm_chacha20_poly1305);
const Suite& spec(uint8_t id) {
    require(id<=last_suite,Code::unsupported,"unknown encryption suite");
    return suites[id];
}
using Cipher=std::unique_ptr<EVP_CIPHER,decltype(&EVP_CIPHER_free)>;
Cipher fetch(const char* name) {return Cipher(EVP_CIPHER_fetch(nullptr,name,nullptr),EVP_CIPHER_free);}
bool available(uint8_t id) {
    const auto& s=spec(id);
    if(id==0||id==14)return true;
    if(id==15)return bool(fetch("AES-256-GCM"))&&bool(fetch("ChaCha20-Poly1305"));
    if(id>=11&&id<=13) {
#ifdef YLPLUGIN_WITH_SODIUM
        return sodium_init()>=0;
#else
        return false;
#endif
    }
    return bool(fetch(s.evp));
}
struct DerivedKey {
    std::array<uint8_t,64> bytes{};
    ~DerivedKey(){OPENSSL_cleanse(bytes.data(),bytes.size());}
};
void derive_key(const std::array<uint8_t,32>& master,DerivedKey& derived,size_t count,const std::string& domain) {
    const std::array<uint8_t,32> salt{};
    std::unique_ptr<EVP_PKEY_CTX,decltype(&EVP_PKEY_CTX_free)> ctx(
        EVP_PKEY_CTX_new_id(EVP_PKEY_HKDF,nullptr),EVP_PKEY_CTX_free);
    require(bool(ctx),Code::memory,"HKDF context allocation failed");
    size_t n=count;
    require(EVP_PKEY_derive_init(ctx.get())==1&&
            EVP_PKEY_CTX_set_hkdf_mode(ctx.get(),EVP_PKEY_HKDEF_MODE_EXTRACT_AND_EXPAND)==1&&
            EVP_PKEY_CTX_set_hkdf_md(ctx.get(),EVP_sha256())==1&&
            EVP_PKEY_CTX_set1_hkdf_salt(ctx.get(),salt.data(),static_cast<int>(salt.size()))==1&&
            EVP_PKEY_CTX_set1_hkdf_key(ctx.get(),master.data(),static_cast<int>(master.size()))==1&&
            EVP_PKEY_CTX_add1_hkdf_info(ctx.get(),reinterpret_cast<const unsigned char*>(domain.data()),static_cast<int>(domain.size()))==1&&
            EVP_PKEY_derive(ctx.get(),derived.bytes.data(),&n)==1&&n==count,
            Code::integrity,"payload key derivation failed");
}
struct ClearOnFailure {
    Bytes& bytes; bool armed;
    ~ClearOnFailure(){if(armed&&!bytes.empty())OPENSSL_cleanse(bytes.data(),bytes.size());}
};
Bytes evp_aead(bool encrypt,const Suite& s,uint8_t id,std::span<const uint8_t> input,
               std::span<const uint8_t> aad,const uint8_t* key,std::span<const uint8_t> nonce,
               std::span<uint8_t> tag) {
    require(input.size()<=INT_MAX&&aad.size()<=INT_MAX,Code::resource_limit,"AEAD input limit");
    auto cipher=fetch(s.evp);
    require(bool(cipher),Code::unsupported,"encryption provider unavailable: "+std::string(s.name));
    std::unique_ptr<EVP_CIPHER_CTX,decltype(&EVP_CIPHER_CTX_free)> ctx(EVP_CIPHER_CTX_new(),EVP_CIPHER_CTX_free);
    require(bool(ctx),Code::memory,"AEAD context allocation");
    auto ok=[](int result){require(result==1,Code::integrity,"AEAD operation/authentication failed");};
    ok(EVP_CipherInit_ex(ctx.get(),cipher.get(),nullptr,nullptr,nullptr,encrypt?1:0));
    const bool ccm=id==5||id==6, siv=id==10, gcm_siv=id==7||id==8;
    if(!siv)ok(EVP_CIPHER_CTX_ctrl(ctx.get(),EVP_CTRL_AEAD_SET_IVLEN,static_cast<int>(nonce.size()),nullptr));
    // CCM and SIV variants authenticate within their single payload update.
    // Install the expected tag before any data, not after a decrypt update.
    if(ccm||(!encrypt&&(siv||gcm_siv||id==2||id==14)))
        ok(EVP_CIPHER_CTX_ctrl(ctx.get(),EVP_CTRL_AEAD_SET_TAG,static_cast<int>(tag.size()),encrypt?nullptr:tag.data()));
    ok(EVP_CipherInit_ex(ctx.get(),nullptr,nullptr,key,siv?nullptr:nonce.data(),encrypt?1:0));
    int n=0,tail=0;
    if(ccm)ok(EVP_CipherUpdate(ctx.get(),nullptr,&n,nullptr,static_cast<int>(input.size())));
    if(!aad.empty())ok(EVP_CipherUpdate(ctx.get(),nullptr,&n,aad.data(),static_cast<int>(aad.size())));
    // For RFC 5297 the nonce is already included in the authenticated TOC;
    // it is not passed as an IV or as a second AAD component.
    Bytes out(input.size()+32); ClearOnFailure clear{out,!encrypt};
    n=0;const uint8_t dummy=0;
    ok(EVP_CipherUpdate(ctx.get(),out.data(),&n,input.empty()?&dummy:input.data(),static_cast<int>(input.size())));
    require(n>=0&&static_cast<size_t>(n)<=out.size(),Code::integrity,"invalid AEAD output length");
    if(!encrypt&&!ccm&&!siv&&!gcm_siv&&id!=2&&id!=14)
        ok(EVP_CIPHER_CTX_ctrl(ctx.get(),EVP_CTRL_AEAD_SET_TAG,static_cast<int>(tag.size()),tag.data()));
    if(!ccm||encrypt)ok(EVP_CipherFinal_ex(ctx.get(),out.data()+n,&tail));
    if(encrypt)ok(EVP_CIPHER_CTX_ctrl(ctx.get(),EVP_CTRL_AEAD_GET_TAG,static_cast<int>(tag.size()),tag.data()));
    require(tail>=0&&static_cast<size_t>(n)+static_cast<size_t>(tail)==input.size(),Code::integrity,"unexpected AEAD output size");
    out.resize(input.size());clear.armed=false;return out;
}
Bytes primitive(bool encrypt,uint8_t id,std::span<const uint8_t> input,std::span<const uint8_t> aad,
                const uint8_t* key,std::span<const uint8_t> nonce,std::span<uint8_t> tag) {
    const auto& s=spec(id);
    if(id<11)return evp_aead(encrypt,s,id,input,aad,key,nonce,tag);
    if(id==14) {
        // The pinned upstream NIST reference API uses combined ciphertext/tag.
        // Keep plaintext private until the function returns successful auth.
        Bytes output(input.size()+16);ClearOnFailure clean{output,!encrypt};
        unsigned long long length=0;const uint8_t dummy=0;
        if(encrypt) {
            require(ylp_ascon_aead_encrypt(output.data(),&length,input.empty()?&dummy:input.data(),input.size(),
                    aad.data(),aad.size(),nullptr,nonce.data(),key)==0&&length==input.size()+16,
                    Code::integrity,"Ascon encryption failed");
            std::copy_n(output.begin()+static_cast<ptrdiff_t>(input.size()),16,tag.begin());
        } else {
            Bytes combined(input.begin(),input.end());combined.insert(combined.end(),tag.begin(),tag.end());
            require(ylp_ascon_aead_decrypt(output.data(),&length,nullptr,combined.data(),combined.size(),
                    aad.data(),aad.size(),nonce.data(),key)==0&&length==input.size(),
                    Code::integrity,"Ascon authentication failed");
        }
        output.resize(input.size());clean.armed=false;return output;
    }
#ifdef YLPLUGIN_WITH_SODIUM
    require(sodium_init()>=0,Code::unsupported,"libsodium initialization failed");
    Bytes out(input.size()+1);ClearOnFailure clear{out,!encrypt};
    unsigned long long maclen=0;int rc=-1;const uint8_t dummy=0;
    const auto* data=input.empty()?&dummy:input.data();
    if(encrypt) {
        if(id==11)rc=crypto_aead_xchacha20poly1305_ietf_encrypt_detached(out.data(),tag.data(),&maclen,data,input.size(),aad.data(),aad.size(),nullptr,nonce.data(),key);
        else if(id==12)rc=crypto_aead_aegis128l_encrypt_detached(out.data(),tag.data(),&maclen,data,input.size(),aad.data(),aad.size(),nullptr,nonce.data(),key);
        else if(id==13)rc=crypto_aead_aegis256_encrypt_detached(out.data(),tag.data(),&maclen,data,input.size(),aad.data(),aad.size(),nullptr,nonce.data(),key);
        require(rc==0&&maclen==tag.size(),Code::integrity,"libsodium encryption failed");
    } else {
        if(id==11)rc=crypto_aead_xchacha20poly1305_ietf_decrypt_detached(out.data(),nullptr,data,input.size(),tag.data(),aad.data(),aad.size(),nonce.data(),key);
        else if(id==12)rc=crypto_aead_aegis128l_decrypt_detached(out.data(),nullptr,data,input.size(),tag.data(),aad.data(),aad.size(),nonce.data(),key);
        else if(id==13)rc=crypto_aead_aegis256_decrypt_detached(out.data(),nullptr,data,input.size(),tag.data(),aad.data(),aad.size(),nonce.data(),key);
        require(rc==0,Code::integrity,"libsodium authentication failed");
    }
    out.resize(input.size());clear.armed=false;return out;
#else
    (void)input;(void)aad;(void)key;(void)nonce;(void)tag;(void)encrypt;
    fail(Code::unsupported,"libsodium 1.0.19+ provider not built");
#endif
}
void random_bytes(std::span<uint8_t> bytes) {
    require(RAND_bytes(bytes.data(),static_cast<int>(bytes.size()))==1,Code::integrity,"nonce generation failed");
}
Bytes extend(std::span<const uint8_t> aad,std::span<const uint8_t> extra,uint8_t stage) {
    Bytes result(aad.begin(),aad.end());result.push_back(stage);result.insert(result.end(),extra.begin(),extra.end());return result;
}
}
EncryptionSuite encryption_suite_from_json(const Json& value) {
    if(value.is_string()) {
        const auto name=value.get<std::string>();
        for(uint8_t i=0;i<=last_suite;++i)if(name==spec(i).name)return static_cast<EncryptionSuite>(i);
    } else if(value.is_number_integer()&&(value.is_number_unsigned()||value.get<int64_t>()>=0)&&value.get<uint64_t>()<=last_suite)
        return static_cast<EncryptionSuite>(value.get<uint64_t>());
    fail(Code::invalid_metadata,"unsupported encryption suite selector");
}
Json encryption_suites() {
    Json result=Json::array();
    for(uint8_t i=0;i<=last_suite;++i) {
        const auto& s=spec(i);
        result.push_back({{"id",i},{"name",s.name},{"available",available(i)},{"nonce_bytes",s.nonce},{"tag_bytes",s.tag},{"payload_overhead",s.overhead}});
    }
    return result;
}
bool has_encryption_provider(uint8_t id){return available(id);}
uint64_t encryption_overhead(uint8_t id){return spec(id).overhead;}
void check_encryption_size(uint8_t id,uint64_t size) {
    spec(id);
    if(id)require(size<=static_cast<uint64_t>(INT_MAX)-64,Code::resource_limit,"AEAD input limit");
    if(id==5||id==6)require(size<=0xffffff,Code::resource_limit,"CCM 12-byte nonce message limit");
}
void prepare_encryption(Resource& r) {
    require(available(r.encryption),Code::unsupported,"encryption provider unavailable");
    if(r.encryption<11)random_bytes(r.nonce);
}
Bytes crypt(bool encrypt,std::span<const uint8_t> input,std::span<const uint8_t> aad,
            const std::array<uint8_t,32>& master,Resource& r) {
    const uint8_t id=r.encryption;const auto& s=spec(id);
    require(id!=0&&available(id),Code::unsupported,"encryption provider unavailable");
    require(encrypt||input.size()>=s.overhead,Code::invalid_container,"truncated encryption envelope");
    check_encryption_size(id,encrypt?input.size():input.size()-s.overhead);
    DerivedKey key;
    if(id==15) {
        // Two-layer fixed profile. Both nonces bind both stages; outer AAD
        // additionally binds the inner authentication tag. Keys are independent.
        Bytes prefix(56);if(encrypt)random_bytes(std::span(prefix).first(24));
        else std::copy_n(input.begin(),56,prefix.begin());
        auto p=std::span(prefix);auto n1=p.first(12),n2=p.subspan(12,12),t1=p.subspan(24,16),t2=p.subspan(40,16);
        DerivedKey outer;
        derive_key(master,key,32,"YLPlugin/payload/hybrid/aes-256-gcm+chacha20-poly1305/inner/v1");
        derive_key(master,outer,32,"YLPlugin/payload/hybrid/aes-256-gcm+chacha20-poly1305/outer/v1");
        auto a1=extend(aad,p.first(24),1);
        if(encrypt) {
            auto inner=primitive(true,1,input,a1,key.bytes.data(),n1,t1);ClearOnFailure clean{inner,true};
            auto a2=extend(aad,p.first(40),2);
            auto ciphertext=primitive(true,2,inner,a2,outer.bytes.data(),n2,t2);
            prefix.insert(prefix.end(),ciphertext.begin(),ciphertext.end());return prefix;
        }
        auto a2=extend(aad,p.first(40),2);
        auto inner=primitive(false,2,input.subspan(56),a2,outer.bytes.data(),n2,t2);ClearOnFailure clean{inner,true};
        return primitive(false,1,inner,a1,key.bytes.data(),n1,t1);
    }
    const uint8_t* k=master.data();
    if(id!=1) {
        const std::string domain=id==2?"YLPlugin/payload/ChaCha20-Poly1305/v1":"YLPlugin/payload/"+std::string(s.name)+"/v1";
        derive_key(master,key,s.key,domain);k=key.bytes.data();
    }
    if(id>=11) {
        Bytes prefix(s.overhead);
        if(encrypt)random_bytes(std::span(prefix).first(s.nonce));
        else std::copy_n(input.begin(),s.overhead,prefix.begin());
        auto p=std::span(prefix);auto nonce=p.first(s.nonce),tag=p.subspan(s.nonce,s.tag);
        auto bound=extend(aad,nonce,0);
        auto result=primitive(encrypt,id,encrypt?input:input.subspan(s.overhead),bound,k,nonce,tag);
        if(!encrypt)return result;
        prefix.insert(prefix.end(),result.begin(),result.end());return prefix;
    }
    if(id==10) {
        // OpenSSL AES-SIV has historically rejected empty payload updates.
        // Encrypt a mandatory 0x01 format marker followed by the encoded bytes.
        if(encrypt) {
            Bytes framed{1};framed.insert(framed.end(),input.begin(),input.end());ClearOnFailure clean{framed,true};
            return primitive(true,id,framed,aad,k,r.nonce,r.tag);
        }
        auto framed=primitive(false,id,input,aad,k,r.nonce,r.tag);ClearOnFailure clean{framed,true};
        require(!framed.empty()&&framed[0]==1,Code::integrity,"invalid SIV payload marker");
        return Bytes(framed.begin()+1,framed.end());
    }
    return primitive(encrypt,id,input,aad,k,r.nonce,r.tag);
}
Bytes sign_digest(std::span<const uint8_t> pem, std::span<const uint8_t> message) {
    require(pem.size()<=INT_MAX,Code::resource_limit,"private key input limit");
    std::unique_ptr<BIO,decltype(&BIO_free)> bio(BIO_new_mem_buf(pem.data(),static_cast<int>(pem.size())),BIO_free);
    require(bool(bio),Code::memory,"key BIO allocation");
    // An explicit password callback prevents OpenSSL from prompting on stdin.
    auto password=[](char*,int,int,void*)->int { return 0; };
    std::unique_ptr<EVP_PKEY,decltype(&EVP_PKEY_free)> key(PEM_read_bio_PrivateKey(bio.get(),nullptr,password,nullptr),EVP_PKEY_free);
    require(key && EVP_PKEY_is_a(key.get(),"ED25519"),Code::invalid_signature,"unencrypted Ed25519 PEM key required");
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(),EVP_MD_CTX_free);
    require(ctx && EVP_DigestSignInit(ctx.get(),nullptr,nullptr,nullptr,key.get())==1,Code::invalid_signature,"Ed25519 init failed");
    Bytes sig(64); size_t n=sig.size();
    require(EVP_DigestSign(ctx.get(),sig.data(),&n,message.data(),message.size())==1&&n==64,Code::invalid_signature,"Ed25519 sign failed");
    return sig;
}
bool verify_digest(const std::array<uint8_t,32>& pub, std::span<const uint8_t> message, std::span<const uint8_t> sig) {
    std::unique_ptr<EVP_PKEY,decltype(&EVP_PKEY_free)> key(EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519,nullptr,pub.data(),pub.size()),EVP_PKEY_free);
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(),EVP_MD_CTX_free);
    return key && ctx && EVP_DigestVerifyInit(ctx.get(),nullptr,nullptr,nullptr,key.get())==1 &&
        EVP_DigestVerify(ctx.get(),sig.data(),sig.size(),message.data(),message.size())==1;
}
} // namespace ylp
