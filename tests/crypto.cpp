// SPDX-FileCopyrightText: 2026 Cavanshirpro
// SPDX-License-Identifier: LGPL-3.0-only

#include "../src/internal.hpp"
#include <algorithm>
#include <iostream>
#ifdef YLPLUGIN_WITH_SODIUM
#include <sodium.h>
#endif

extern "C" int ylp_ascon_aead_encrypt(unsigned char*,unsigned long long*,const unsigned char*,unsigned long long,const unsigned char*,unsigned long long,const unsigned char*,const unsigned char*,const unsigned char*);
using namespace ylp;
namespace {
void check(bool ok,const std::string& message){if(!ok)throw std::runtime_error(message);}
template<class Fn> void reject(Fn fn,const std::string& label) {
    try {fn();}catch(const Error& e){check(e.code==Code::integrity||e.code==Code::invalid_container,label+" wrong error");return;}
    throw std::runtime_error(label+" unexpectedly authenticated");
}
// Independently generated with Python cryptography 46.0.4 and RFC5869 HMAC;
// XChaCha vector from libsodium 1.0.18, hybrid from separate AESGCM and
// ChaCha20Poly1305 operations. Master=00..1f, nonce=00..0b (inline modes).
struct Vector {uint8_t id;const char* ciphertext;const char* tag;};
constexpr Vector vectors[]={
    {1,"1e4e8677b082ab75ad22e5f2c19d174df5b3e4409f09","647f97d6c5e6f326b8dd60af424a0408"},
    {2,"865d217e8e411bf7b76896f2053bb3bc44ad5a386412","55517c9ca4a89af281a21880599b7bca"},
    {3,"7908c01526bd5ceb16fc8c22c46a2e2d2e0439d0b026","0bf9d4cbe958cc5fc65f2ddf847e728b"},
    {4,"d78cbf62b6799001de9509c3e300cfef48ff9ac64c85","1c9446425034e32455e78a5a47d50dd2"},
    {5,"65f1541ffeaa96916ce1b4f9090100792ef320ff3a46","647faa7faba84ed889fb3cc6d48bd081"},
    {6,"47257b5187acdc808474e967fcc5b11019b2985aa816","368b890fb6da7e06ec62493f17c54526"},
    {7,"085a3378bf5144d41e5c15a237136932b895c06392be","a2f8f49726b73d97c850094f3c53a486"},
    {8,"2eed5b020bbb52ecda44a37b4066061ffed74a681ca6","c2e88739fc6b5137bf7c7a5d56ee613b"},
    {9,"ca56ac43fb9cb26b78fe14247ca4902bd25533dc7f83","86a0b3aa39678b346c8e5be311a3a08d"},
    {10,"d87e7bb8599b14dab2ce35071c669bde5c6b67221e68e3","7d67ec3855848a419743bacb65218ae8"},
    {11,"000102030405060708090a0b0c0d0e0f10111213141516171296d714032e4fe6e84695565d687be37533a3115a73d4201d28be7e72ae7f7c81a60a067844",""},
    {15,"000102030405060708090a0b0c0d0e0f1011121314151617da212f5079c65f494ed19bcde48624dffc5ab28bd58f7be09cf7c41587b807f0b1446e56caff73b47205c886b594a7602d8e9adec2b2",""}
};
Bytes ascii(const std::string& s){return Bytes(s.begin(),s.end());}
void known_answers(const Json& capabilities) {
    std::array<uint8_t,32> master{};for(size_t i=0;i<32;++i)master[i]=static_cast<uint8_t>(i);
    const auto msg=ascii("YLPlugin crypto vector"),aad=ascii("canonical-test-aad");
    for(const auto& v:vectors) {
        if(!capabilities.at(v.id).at("available").get<bool>())continue;
        Resource record;record.encryption=v.id;
        if(v.id<11)for(size_t i=0;i<12;++i)record.nonce[i]=static_cast<uint8_t>(i);
        auto expected=unhex(v.ciphertext),tag=unhex(v.tag);
        if(v.id<11) {
            check(crypt(true,msg,aad,master,record)==expected,"KAT encrypt suite "+std::to_string(v.id));
            check(hex(record.tag)==v.tag,"KAT tag suite "+std::to_string(v.id));
            std::copy(tag.begin(),tag.end(),record.tag.begin());
        }
        check(crypt(false,expected,aad,master,record)==msg,"KAT decrypt suite "+std::to_string(v.id));
        auto tampered=expected;tampered.back()^=1;
        reject([&]{crypt(false,tampered,aad,master,record);},"KAT tamper");
    }
    // Upstream NIST SP 800-232 Ascon-AEAD128 KAT, Count=1.
    auto key=unhex("000102030405060708090a0b0c0d0e0f"),nonce=unhex("101112131415161718191a1b1c1d1e1f");
    Bytes out(16);unsigned long long n=0;uint8_t dummy=0;
    check(ylp_ascon_aead_encrypt(out.data(),&n,&dummy,0,&dummy,0,nullptr,nonce.data(),key.data())==0&&n==16&&hex(out)=="4f9c278211bec9316bf68f46ee8b2ec6","upstream Ascon KAT");
#ifdef YLPLUGIN_WITH_SODIUM
    // RFC 10032 A.2.2 / A.3.2, full 256-bit tags.
    key=unhex("10010000000000000000000000000000");nonce=unhex("10000200000000000000000000000000");
    Bytes plain(16),ct(16),mac(32);n=0;
    check(sodium_init()>=0,"libsodium initialization");
    check(crypto_aead_aegis128l_encrypt_detached(ct.data(),mac.data(),&n,plain.data(),plain.size(),nullptr,0,nullptr,nonce.data(),key.data())==0&&n==32&&hex(ct)=="c1c0e58bd913006feba00f4b3cc3594e"&&hex(mac)=="25835bfbb21632176cf03840687cb968cace4617af1bd0f7d064c639a5c79ee4","RFC AEGIS-128L KAT");
    key.resize(32);nonce.resize(32);n=0;
    check(crypto_aead_aegis256_encrypt_detached(ct.data(),mac.data(),&n,plain.data(),plain.size(),nullptr,0,nullptr,nonce.data(),key.data())==0&&n==32&&hex(ct)=="754fc3d8c973246dcc6d741412a4b236"&&hex(mac)=="1181a1d18091082bf0266f66297d167d2e68b845f61a3b0527d31fc7b7b89f13","RFC AEGIS-256 KAT");
#endif
}
}
int main(){
    try{
        auto capabilities=encryption_suites();
        check(capabilities.size()==16,"all suite IDs listed");
        known_answers(capabilities);
        unsigned tested=0;
        std::array<uint8_t,32> key{};key.fill(0xa5);
        auto wrong=key;wrong[0]^=1;
        for(const auto& entry:capabilities) {
            const auto id=entry.at("id").get<uint8_t>();if(!id)continue;
            const auto name=entry.at("name").get<std::string>();
            check(encryption_suite_from_json(name)==static_cast<EncryptionSuite>(id),"selector name "+name);
            check(encryption_suite_from_json(id)==static_cast<EncryptionSuite>(id),"selector ID "+name);
            if(!entry.at("available").get<bool>()){std::cout<<name<<": unavailable provider\n";continue;}
            for(const size_t size:{0u,1u,15u,16u,17u,4096u}) {
                Bytes msg(size,0x42),aad=ascii("public canonical record");
                Resource r;r.encryption=id;prepare_encryption(r);
                auto c=crypt(true,msg,aad,key,r);
                check(c.size()==msg.size()+encryption_overhead(id),name+" length");
                check(crypt(false,c,aad,key,r)==msg,name+" roundtrip");
                reject([&]{crypt(false,c,aad,wrong,r);},name+" wrong key");
                auto bad_aad=aad;bad_aad[0]^=1;
                reject([&]{crypt(false,c,bad_aad,key,r);},name+" AAD tamper");
                if(id>=11) {
                    for(size_t pos=0;pos<encryption_overhead(id);++pos) {
                        auto bad=c;bad[pos]^=1;reject([&]{crypt(false,bad,aad,key,r);},name+" envelope tamper");
                    }
                } else {
                    auto bad=r;bad.tag[0]^=1;reject([&]{crypt(false,c,aad,key,bad);},name+" tag tamper");
                    if(id!=10){bad=r;bad.nonce[0]^=1;reject([&]{crypt(false,c,aad,key,bad);},name+" nonce tamper");}
                }
                if(!c.empty()){auto bad=c;bad.back()^=1;reject([&]{crypt(false,bad,aad,key,r);},name+" ciphertext tamper");}
            }
            ++tested;std::cout<<name<<": verified\n";
        }
        check(tested>=2,"baseline providers");
#ifdef YLPLUGIN_REQUIRE_ALL_CRYPTO
        check(tested==15,"full-provider build must exercise all 15 encrypted suites");
#endif
        std::cout<<tested<<" encryption suites tested\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}
}
