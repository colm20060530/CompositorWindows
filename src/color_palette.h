#pragma once
#include "core.h"
#include "../vendor/json.hpp"
#include <windows.h>
#include <array>
#include <fstream>
#include <filesystem>
#include <cwctype>
namespace comp {
// ColorPalette.swift: sample the composited document pixel, never the checkerboard.
inline std::optional<COLORREF> sampleCompositeColor(const Image& image,double x,double y){
    if(!std::isfinite(x)||!std::isfinite(y)||x<0||y<0||x>=image.width||y>=image.height)return {};
    auto p=image.at(int(std::floor(x)),int(std::floor(y)));if(!p.a)return {};
    auto channel=[&](uint8_t c){return int(std::lround(std::min(c,p.a)*255./p.a));};
    return RGB(channel(p.r),channel(p.g),channel(p.b));
}
inline COLORREF paletteColor(COLORREF foreground,COLORREF background,bool mask,bool white,bool back){
    return mask?((back?!white:white)?RGB(255,255,255):RGB(0,0,0)):(back?background:foreground);
}
inline void swapPaletteColors(COLORREF& foreground,COLORREF& background,bool mask,bool& white){if(mask)white=!white;else std::swap(foreground,background);}
inline void resetPaletteColors(COLORREF& foreground,COLORREF& background,bool mask,bool& white){if(mask)white=false;else {foreground=RGB(0,0,0);background=RGB(255,255,255);}}
// PickerHSB and hex parsing translated from upstream ColorPalette.swift (MIT).
struct PickerHSB {
    double hue=0,saturation=0,brightness=0;
    COLORREF rgb()const {
        double h=std::fmod(std::fmod(hue,360.)+360.,360.)/60.,c=brightness*saturation,x=c*(1-std::abs(std::fmod(h,2.)-1)),m=brightness-c;
        double r=0,g=0,b=0;switch(int(h)){case 0:r=c;g=x;break;case 1:r=x;g=c;break;case 2:g=c;b=x;break;case 3:g=x;b=c;break;case 4:r=x;b=c;break;default:r=c;b=x;}
        return RGB(int(std::lround((r+m)*255)),int(std::lround((g+m)*255)),int(std::lround((b+m)*255)));
    }
    void setRGB(COLORREF color){
        double r=GetRValue(color)/255.,g=GetGValue(color)/255.,b=GetBValue(color)/255.,high=std::max({r,g,b}),low=std::min({r,g,b}),delta=high-low;
        brightness=high;if(high>0)saturation=delta/high;if(delta<=0)return;
        double h=high==r?(g-b)/delta:high==g?(b-r)/delta+2:(r-g)/delta+4;h*=60;hue=h<0?h+360:h;
    }
};
inline std::wstring colorHex(COLORREF color){wchar_t out[8];swprintf_s(out,L"#%02X%02X%02X",GetRValue(color),GetGValue(color),GetBValue(color));return out;}
inline std::optional<COLORREF> parseColorHex(std::wstring s){
    while(!s.empty()&&iswspace(s.front()))s.erase(s.begin());while(!s.empty()&&iswspace(s.back()))s.pop_back();if(!s.empty()&&s.front()==L'#')s.erase(s.begin());
    if(s.size()==3){std::wstring expanded;for(auto c:s){expanded+=c;expanded+=c;}s=expanded;}if(s.size()!=6)return {};
    unsigned value=0;for(auto c:s){int v=c>=L'0'&&c<=L'9'?c-L'0':c>=L'a'&&c<=L'f'?c-L'a'+10:c>=L'A'&&c<=L'F'?c-L'A'+10:-1;if(v<0)return {};value=value*16+v;}
    return RGB((value>>16)&255,(value>>8)&255,value&255);
}
using CommonColors=std::array<std::optional<COLORREF>,20>;
inline bool loadCommonColors(const std::filesystem::path& path,CommonColors& colors){
    try{if(!std::filesystem::exists(path))return true;if(std::filesystem::file_size(path)>8192)return false;
        std::ifstream in(path,std::ios::binary);auto j=nlohmann::json::parse(in);
        if(!j.is_object()||j.size()!=2||!j.contains("version")||!j["version"].is_number_integer()||j["version"]!=1||!j.contains("colors")||!j["colors"].is_array()||j["colors"].size()!=20)return false;
        CommonColors candidate{};for(size_t i=0;i<20;++i){auto& v=j["colors"][i];if(v.is_null())continue;if(!v.is_string())return false;auto hex=v.get<std::string>();if(hex.size()!=7||hex[0]!='#')return false;auto color=parseColorHex(std::wstring(hex.begin(),hex.end()));if(!color)return false;candidate[i]=*color;}
        colors=std::move(candidate);return true;
    }catch(...){return false;}
}
inline bool saveCommonColors(const std::filesystem::path& path,const CommonColors& colors){
    nlohmann::json j;j["version"]=1;j["colors"]=nlohmann::json::array();for(auto color:colors){if(color){if(*color>0xffffff)return false;auto hex=colorHex(*color);std::string ascii;for(auto c:hex)ascii.push_back(static_cast<char>(c));j["colors"].push_back(ascii);}else j["colors"].push_back(nullptr);}
    auto id=newID();auto temp=path;temp+=L".tmp-"+std::wstring(id.begin(),id.end());
    // Keep temporary settings beside the destination; replace atomically.
    bool ok=false;try{std::ofstream out(temp,std::ios::binary);out<<j.dump(2)<<'\n';out.flush();ok=bool(out);out.close();if(ok)ok=MoveFileEx(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;}catch(...){ok=false;}
    if(!ok){std::error_code ignored;std::filesystem::remove(temp,ignored);}return ok;
}
}
