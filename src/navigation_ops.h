#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cwchar>
#include <cwctype>
#include <optional>
#include <string>
namespace comp {
// Rendering/CanvasViewport.swift and EditorCanvas.swift (MIT, 1.4.6).
inline double navigationZoom(double value){return std::clamp(value,.001,32.);}
inline double keyboardZoomTarget(double zoom,int step){
    constexpr std::array<double,17> levels={.125,1./6,.25,1./3,.5,2./3,1,1.25,1.5,2,3,4,5,6,8,12,16};
    if(!std::isfinite(zoom)||!step)return zoom;const auto tolerance=std::max(1e-9,std::abs(zoom)*1e-9);
    if(step>0){for(auto value:levels)if(value>zoom+tolerance)return value;}
    else for(auto i=levels.rbegin();i!=levels.rend();++i)if(*i<zoom-tolerance)return *i;
    return zoom;
}
inline double scrubZoom(double initial,double logicalDelta){return navigationZoom(initial*std::exp2(std::clamp(logicalDelta/100.,-64.,64.)));}
inline std::optional<double> zoomPercent(const std::wstring& text){
    const wchar_t* start=text.c_str();while(iswspace(*start))++start;wchar_t* end=nullptr;double value=std::wcstod(start,&end);
    if(end==start||!std::isfinite(value)||value<=0)return {};while(iswspace(*end))++end;if(*end==L'%')++end;while(iswspace(*end))++end;if(*end)return {};return navigationZoom(value/100.);
}
inline std::wstring zoomPercentText(double zoom){wchar_t text[32];swprintf_s(text,L"%.2f",zoom*100);std::wstring result=text;while(!result.empty()&&result.back()==L'0')result.pop_back();if(!result.empty()&&result.back()==L'.')result.pop_back();return result;}
inline double fitZoom(double width,double height,double documentWidth,double documentHeight,double scale){return navigationZoom(std::min(std::max(1.,width-96*scale)/documentWidth,std::max(1.,height-96*scale)/documentHeight));}
}
