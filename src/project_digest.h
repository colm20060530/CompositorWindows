#pragma once
#include "io.h"
#include <windows.h>
#include <bcrypt.h>
#include <fstream>
#include <array>
#include <algorithm>
#pragma comment(lib,"bcrypt.lib")
namespace comp {
inline std::filesystem::path projectDiskPath(std::filesystem::path p){
    p=std::filesystem::absolute(p).lexically_normal();if(p.filename()==L"manifest.json")p=p.parent_path();
    auto text=p.make_preferred().wstring();if(text.compare(0,4,L"\\\\?\\")==0)return text;
    return text.compare(0,2,L"\\\\")==0?std::filesystem::path(L"\\\\?\\UNC\\"+text.substr(2)):std::filesystem::path(L"\\\\?\\"+text);
}
// IO/ProjectDigest.swift: SHA256(manifest bytes, sorted UTF8 asset names and
// their little-endian UInt64 sizes). Deliberately not an asset-content hash.
struct ProjectDigest {
    std::array<uint8_t,32> value{};
    bool operator==(const ProjectDigest& rhs)const{return value==rhs.value;}
    bool operator!=(const ProjectDigest& rhs)const{return !(*this==rhs);}
};
inline ProjectDigest projectDigest(const std::filesystem::path& input){
    auto path=projectDiskPath(input),manifest=path/L"manifest.json";
    auto count=std::filesystem::file_size(manifest);if(count>4*1024*1024)throw std::runtime_error("Project manifest exceeds 4 MB.");
    std::ifstream file(manifest,std::ios::binary);if(!file)throw std::runtime_error("Could not read project manifest.");
    std::vector<uint8_t> bytes(size_t(count),uint8_t{});file.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size()));if(size_t(file.gcount())!=bytes.size()||file.bad())throw std::runtime_error("Could not read project manifest.");
    struct Hash {BCRYPT_ALG_HANDLE algorithm=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;~Hash(){if(hash)BCryptDestroyHash(hash);if(algorithm)BCryptCloseAlgorithmProvider(algorithm,0);}} hash;
    auto check=[](NTSTATUS status){if(status<0)throw std::runtime_error("Could not fingerprint project contents.");};
    check(BCryptOpenAlgorithmProvider(&hash.algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0));check(BCryptCreateHash(hash.algorithm,&hash.hash,nullptr,0,nullptr,0,0));
    auto update=[&](const void* data,size_t size){if(size)check(BCryptHashData(hash.hash,(PUCHAR)data,ULONG(size),0));};update(bytes.data(),bytes.size());
    std::vector<std::pair<std::string,uint64_t>> assets;std::error_code ec;auto images=path/L"images";
    std::filesystem::directory_iterator iterator(images,ec);if(!ec)for(const auto& asset:iterator)if(asset.is_regular_file())assets.emplace_back(utf8(asset.path().filename().wstring()),asset.file_size());
    std::sort(assets.begin(),assets.end(),[](const auto& a,const auto& b){return a.first<b.first;});
    for(const auto& asset:assets){update(asset.first.data(),asset.first.size());std::array<uint8_t,8> length{};for(size_t i=0;i<8;++i)length[i]=uint8_t((asset.second>>(8*i))&255);update(length.data(),length.size());}
    ProjectDigest result;check(BCryptFinishHash(hash.hash,result.value.data(),ULONG(result.value.size()),0));return result;
}
}
