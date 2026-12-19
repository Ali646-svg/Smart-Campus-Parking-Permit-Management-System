#include "Models.h"
#include <array>
#include <random>
#include <sstream>
#include <iomanip>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib,"bcrypt.lib")
#else
#include <openssl/evp.h>
#include <openssl/rand.h>
#endif

namespace campus {
static Text hex(const unsigned char* data,std::size_t n) {
    const char* digits="0123456789ABCDEF"; Text s; s.reserve(2*n);
    for(std::size_t i=0;i<n;++i) {s+=digits[data[i]>>4];s+=digits[data[i]&15];}return s;
}
static std::vector<unsigned char> unhex(const Text& s) {
    if(s.size()%2) throw RuleError("Invalid hash.");
    auto digit=[](char c)->unsigned char {if(c>='0'&&c<='9')return c-'0';if(c>='A'&&c<='F')return c-'A'+10;throw RuleError("Invalid hash.");};
    std::vector<unsigned char> result; for(std::size_t i=0;i<s.size();i+=2)result.push_back(static_cast<unsigned char>(digit(s[i])*16+digit(s[i+1])));return result;
}
Text randomHex(std::size_t n) {
    std::vector<unsigned char> bytes(n);
#ifdef _WIN32
    if(BCryptGenRandom(nullptr,bytes.data(),static_cast<ULONG>(n),BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0)
        throw std::runtime_error("Secure randomness failed.");
#else
    if(RAND_bytes(bytes.data(),static_cast<int>(n))!=1)throw std::runtime_error("Secure randomness failed.");
#endif
    return hex(bytes.data(),bytes.size());
}
static Text derive(const Text& password,const Text& saltHex) {
    auto salt=unhex(saltHex); if(salt.size()!=16)throw RuleError("Invalid hash.");
    std::array<unsigned char,32> digest{};
    constexpr int rounds=310000;
#ifdef _WIN32
    BCRYPT_ALG_HANDLE h=nullptr;
    if(BCryptOpenAlgorithmProvider(&h,BCRYPT_SHA256_ALGORITHM,nullptr,BCRYPT_ALG_HANDLE_HMAC_FLAG)!=0)
        throw std::runtime_error("Cryptographic provider failed.");
    auto rc=BCryptDeriveKeyPBKDF2(h,reinterpret_cast<PUCHAR>(const_cast<char*>(password.data())),
         static_cast<ULONG>(password.size()),salt.data(),static_cast<ULONG>(salt.size()),rounds,
         digest.data(),static_cast<ULONG>(digest.size()),0);
    BCryptCloseAlgorithmProvider(h,0);
    if(rc!=0)throw std::runtime_error("Password derivation failed.");
#else
    if(PKCS5_PBKDF2_HMAC(password.data(),static_cast<int>(password.size()),salt.data(),static_cast<int>(salt.size()),
          rounds,EVP_sha256(),static_cast<int>(digest.size()),digest.data())!=1)
        throw std::runtime_error("Password derivation failed.");
#endif
    return hex(digest.data(),digest.size());
}
Text hashPassword(const Text& p) {auto salt=randomHex(16);return salt+":"+derive(p,salt);}
bool verifyPassword(const Text& p,const Text& encoded) {
    if(p.size()>128||encoded.size()!=97||encoded[32]!=':')return false;
    auto calculated=derive(p,encoded.substr(0,32));unsigned char diff=0;
    for(std::size_t i=0;i<64;++i) diff|=static_cast<unsigned char>(calculated[i]^encoded[i+33]);
    return diff==0;
}
}
