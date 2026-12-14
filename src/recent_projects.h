#pragma once
#include "io.h"
#include "../vendor/json.hpp"
#include <windows.h>
#include <fstream>
namespace comp {
// IO/RecentProjects.swift (MIT): note successful project opens/saves, expose
// existing entries only, and clear the menu. Windows replaces NSDocumentController
// with a bounded, portable UTF-8 list beside the other preferences.
struct RecentProjects {
    static constexpr size_t limit=20;
    std::vector<std::filesystem::path> paths;
    static std::optional<std::filesystem::path> normalized(std::filesystem::path path){
        try {
            if(path.empty()||path.native().size()>32767||path.native().find(L'\0')!=std::wstring::npos)return {};
            std::error_code ec;
            path=std::filesystem::absolute(path,ec).lexically_normal();if(ec)return {};
            if(CompareStringOrdinal(path.filename().c_str(),-1,L"manifest.json",-1,TRUE)==CSTR_EQUAL)path=path.parent_path();
            // Resolve aliases when they exist; missing records remain recoverable.
            auto canonical=std::filesystem::weakly_canonical(path,ec);if(!ec)path=canonical;
            return path;
        }catch(...){return {};}
    }
    static bool same(const std::filesystem::path& a,const std::filesystem::path& b){
        return CompareStringOrdinal(a.c_str(),-1,b.c_str(),-1,TRUE)==CSTR_EQUAL;
    }
    static bool available(const std::filesystem::path& path){
        std::error_code ec;return std::filesystem::is_directory(path,ec)&&std::filesystem::is_regular_file(path/L"manifest.json",ec);
    }
    bool note(const std::filesystem::path& path){
        auto p=normalized(path);if(!p||!available(*p))return false;
        paths.erase(std::remove_if(paths.begin(),paths.end(),[&](const auto& old){return same(old,*p);}),paths.end());
        paths.insert(paths.begin(),*p);if(paths.size()>limit)paths.resize(limit);return true;
    }
    std::vector<std::filesystem::path> visible()const{
        std::vector<std::filesystem::path> result;for(const auto& path:paths)if(available(path))result.push_back(path);return result;
    }
    bool load(const std::filesystem::path& file){
        try {
            std::error_code ec;if(!std::filesystem::exists(file,ec))return !ec;
            if(std::filesystem::file_size(file)>4*1024*1024)return false;
            std::ifstream in(file,std::ios::binary);auto j=nlohmann::json::parse(in);
            if(!j.is_object()||j.size()!=2||!j.contains("version")||!j["version"].is_number_integer()||j["version"]!=1||!j.contains("projects")||!j["projects"].is_array()||j["projects"].size()>limit)return false;
            RecentProjects next;
            for(const auto& item:j["projects"]){
                if(!item.is_string())return false;auto text=item.get<std::string>();auto decoded=wide(text);
                if(utf8(decoded)!=text||!std::filesystem::path(decoded).is_absolute())return false;
                auto p=normalized(decoded);if(!p)return false;
                if(std::none_of(next.paths.begin(),next.paths.end(),[&](const auto& old){return same(old,*p);}))next.paths.push_back(*p);
            }
            paths=std::move(next.paths);return true;
        }catch(...){return false;}
    }
    bool save(const std::filesystem::path& file)const{
        if(paths.size()>limit)return false;
        auto temp=file;auto id=newID();temp+=L".tmp-"+std::wstring(id.begin(),id.end());bool ok=false;
        try {
            nlohmann::json j={{"version",1},{"projects",nlohmann::json::array()}};
            for(const auto& path:paths)j["projects"].push_back(utf8(path.wstring()));
            std::ofstream out(temp,std::ios::binary);out<<j.dump(2)<<'\n';out.flush();ok=bool(out);out.close();
            if(ok)ok=MoveFileEx(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;
        }catch(...){ok=false;}
        if(!ok){std::error_code ignored;std::filesystem::remove(temp,ignored);}return ok;
    }
};
inline std::wstring recentProjectLabel(const std::filesystem::path& path,const std::vector<std::filesystem::path>& visible){
    auto name=path.stem().wstring();bool duplicate=false;
    for(const auto& other:visible)if(!RecentProjects::same(other,path)&&RecentProjects::same(other.stem(),path.stem()))duplicate=true;
    if(duplicate){auto parent=path.parent_path().wstring();if(parent.size()>100)parent=L"…"+parent.substr(parent.size()-99);name+=L"  —  "+parent;}
    std::wstring escaped;for(auto c:name){if(c==L'&')escaped+=L'&';escaped+=c==L'\t'||c==L'\n'||c==L'\r'?L' ':c;}return escaped;
}
}
