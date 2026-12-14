#pragma once
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <vector>
inline void prepareRawSources(){
    wchar_t module[32768]{};if(!GetModuleFileNameW(nullptr,module,32768))throw std::runtime_error("Cannot locate RAW source bundle.");
    auto folder=std::filesystem::path(module).parent_path()/L"CompositorWindows-data"/L"raw";
    auto resource=FindResourceW(nullptr,MAKEINTRESOURCEW(209),RT_RCDATA);
    if(!resource)throw std::runtime_error("Embedded RAW source bundle is missing.");
    auto size=SizeofResource(nullptr,resource);auto bytes=static_cast<const char*>(LockResource(LoadResource(nullptr,resource)));
    if(!bytes||!size)throw std::runtime_error("Embedded RAW source bundle is damaged.");
    std::filesystem::create_directories(folder);auto path=folder/L"raw-source.zip";
    {std::ifstream in(path,std::ios::binary|std::ios::ate);if(in&&in.tellg()==std::streamoff(size)){in.seekg(0);std::vector<char> existing(size);in.read(existing.data(),size);if(in&&std::memcmp(existing.data(),bytes,size)==0)return;}}
    // Never replace a recipient's edited source archive. Use a fresh versioned
    // copy when a previous archive differs.
    if(std::filesystem::exists(path))path=folder/L"raw-source-0.112.0.zip";
    if(std::filesystem::exists(path))return;
    std::ofstream out(path,std::ios::binary);out.write(bytes,size);out.flush();if(!out)throw std::runtime_error("Cannot write RAW source bundle beside the program.");
}
