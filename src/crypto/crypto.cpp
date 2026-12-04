// SPDX-FileCopyrightText: 2026 Cavanshirpro
// SPDX-License-Identifier: LGPL-3.0-only

#include "../internal.hpp"
#include <openssl/pem.h>
#include <openssl/crypto.h>
#include <openssl/kdf.h>
#include <climits>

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
EncryptionSuite encryption_suite_from_json(const Json& value) {
    if(value.is_string()) {
        const auto name=value.get<std::string>();
        if(name=="none")return EncryptionSuite::none;
        if(name=="aes-256-gcm")return EncryptionSuite::aes_256_gcm;
        if(name=="chacha20-poly1305")return EncryptionSuite::chacha20_poly1305;
    } else if(value.is_number_integer()) {
        if((value.is_number_unsigned()||value.get<int64_t>()>=0)&&value.get<uint64_t>()<=2)
            return static_cast<EncryptionSuite>(value.get<uint64_t>());
    }
    fail(Code::invalid_metadata,"unsupported encryption suite selector");
}
namespace {
struct DerivedKey {
    std::array<uint8_t,32> bytes{};
    ~DerivedKey(){OPENSSL_cleanse(bytes.data(),bytes.size());}
};
void derive_chacha_key(const std::array<uint8_t,32>& master,DerivedKey& derived) {
    // RFC 5869 HKDF-SHA256; fixed suite domain separates the new key from
    // legacy AES (which intentionally retains its original raw-key contract).
    constexpr char info[]="YLPlugin/payload/ChaCha20-Poly1305/v1";
    const std::array<uint8_t,32> salt{};
    std::unique_ptr<EVP_PKEY_CTX,decltype(&EVP_PKEY_CTX_free)> ctx(
        EVP_PKEY_CTX_new_id(EVP_PKEY_HKDF,nullptr),EVP_PKEY_CTX_free);
    require(bool(ctx),Code::memory,"HKDF context allocation failed");
    size_t count=derived.bytes.size();
    require(EVP_PKEY_derive_init(ctx.get())==1&&
            EVP_PKEY_CTX_set_hkdf_mode(ctx.get(),EVP_PKEY_HKDEF_MODE_EXTRACT_AND_EXPAND)==1&&
            EVP_PKEY_CTX_set_hkdf_md(ctx.get(),EVP_sha256())==1&&
            EVP_PKEY_CTX_set1_hkdf_salt(ctx.get(),salt.data(),static_cast<int>(salt.size()))==1&&
            EVP_PKEY_CTX_set1_hkdf_key(ctx.get(),master.data(),static_cast<int>(master.size()))==1&&
            EVP_PKEY_CTX_add1_hkdf_info(ctx.get(),reinterpret_cast<const unsigned char*>(info),static_cast<int>(sizeof(info)-1))==1&&
            EVP_PKEY_derive(ctx.get(),derived.bytes.data(),&count)==1&&count==derived.bytes.size(),
            Code::integrity,"ChaCha20-Poly1305 key derivation failed");
}
struct ClearOnFailure {
    Bytes& bytes;
    bool armed;
    ~ClearOnFailure(){if(armed&&!bytes.empty())OPENSSL_cleanse(bytes.data(),bytes.size());}
};
}
Bytes crypt(bool encrypt, std::span<const uint8_t> input, std::span<const uint8_t> aad,
            const std::array<uint8_t,32>& key, Resource& r) {
    require(input.size()<=INT_MAX && aad.size()<=INT_MAX,Code::resource_limit,"AEAD input limit");
    const EVP_CIPHER* cipher=nullptr;
    const uint8_t* content_key=key.data();
    DerivedKey derived;
    switch(static_cast<EncryptionSuite>(r.encryption)) {
    case EncryptionSuite::aes_256_gcm:cipher=EVP_aes_256_gcm();break;
    case EncryptionSuite::chacha20_poly1305:
        cipher=EVP_chacha20_poly1305();
        derive_chacha_key(key,derived);content_key=derived.bytes.data();break;
    default:fail(Code::unsupported,"unsupported record encryption suite");
    }
    require(cipher!=nullptr,Code::unsupported,"encryption provider unavailable");
    std::unique_ptr<EVP_CIPHER_CTX,decltype(&EVP_CIPHER_CTX_free)> ctx(EVP_CIPHER_CTX_new(),EVP_CIPHER_CTX_free);
    require(bool(ctx),Code::memory,"AEAD context allocation");
    require(EVP_CipherInit_ex(ctx.get(),cipher,nullptr,nullptr,nullptr,encrypt?1:0)==1,
            Code::unsupported,"encryption provider unavailable");
    auto ok=[](int result) { require(result==1,Code::integrity,"AEAD operation failed"); };
    ok(EVP_CIPHER_CTX_ctrl(ctx.get(),EVP_CTRL_AEAD_SET_IVLEN,12,nullptr));
    ok(EVP_CipherInit_ex(ctx.get(),nullptr,nullptr,content_key,r.nonce.data(),encrypt?1:0));
    int n=0, tail=0;
    ok(EVP_CipherUpdate(ctx.get(),nullptr,&n,aad.data(),static_cast<int>(aad.size())));
    Bytes out(input.size()+16);
    ClearOnFailure clear{out,!encrypt};
    n=0;
    if(!input.empty())ok(EVP_CipherUpdate(ctx.get(),out.data(),&n,input.data(),static_cast<int>(input.size())));
    if(!encrypt)ok(EVP_CIPHER_CTX_ctrl(ctx.get(),EVP_CTRL_AEAD_SET_TAG,16,r.tag.data()));
    require(EVP_CipherFinal_ex(ctx.get(),out.data()+n,&tail)==1,Code::integrity,"AEAD authentication failed");
    if(encrypt)ok(EVP_CIPHER_CTX_ctrl(ctx.get(),EVP_CTRL_AEAD_GET_TAG,16,r.tag.data()));
    require(n>=0&&tail>=0&&static_cast<size_t>(n)+static_cast<size_t>(tail)==input.size(),
            Code::integrity,"unexpected AEAD output size");
    out.resize(input.size());clear.armed=false;return out;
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
