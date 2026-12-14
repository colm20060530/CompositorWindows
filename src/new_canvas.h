#pragma once
#include "core.h"
#include <optional>
#include <cwctype>
#include <sstream>
#include <iomanip>
#include <locale>
namespace comp {
// UI/NewCanvasSheet.swift and EditorSession.firstLayer (MIT).
enum class NewCanvasUnit {Pixels,Inches,Centimeters,Millimeters};
enum class NewCanvasBackground {Transparent,White,Black};
struct CanvasPreset {const wchar_t* title;int width,height,group;};
inline const std::vector<CanvasPreset>& canvasPresets(){
    static const std::vector<CanvasPreset> presets={
        {L"HD (720p)",1280,720,0},{L"HD laptop",1366,768,0},{L"HD+ (900p)",1600,900,0},
        {L"Full HD (1080p)",1920,1080,0},{L"QHD (1440p)",2560,1440,0},{L"4K UHD (2160p)",3840,2160,0},
        {L"Instagram Square",1080,1080,2},{L"Instagram Portrait",1080,1350,2},
        {L"Instagram Story",1080,1920,2},{L"YouTube Thumb",1080,608,2}};return presets;
}
inline double newCanvasPerInch(NewCanvasUnit unit){return unit==NewCanvasUnit::Inches?1:unit==NewCanvasUnit::Centimeters?2.54:25.4;}
inline std::optional<int> newCanvasPixels(std::wstring input,NewCanvasUnit unit,double resolution){
    if(int(unit)<0||int(unit)>3||!std::isfinite(resolution)||resolution<1||resolution>9600)return {};
    auto first=input.find_first_not_of(L" \t\r\n"),last=input.find_last_not_of(L" \t\r\n");if(first==std::wstring::npos)return {};
    input=input.substr(first,last-first+1);std::replace(input.begin(),input.end(),L',',L'.');
    std::wistringstream stream(input);stream.imbue(std::locale::classic());double value=0;stream>>std::noskipws>>value;
    if(!stream||!stream.eof()||!std::isfinite(value)||value<=0)return {};
    double pixels=unit==NewCanvasUnit::Pixels?value:std::round(value/newCanvasPerInch(unit)*resolution);
    if(!std::isfinite(pixels)||pixels!=std::round(pixels)||pixels<1||pixels>MaxSide)return {};return int(pixels);
}
inline std::wstring newCanvasText(int pixels,NewCanvasUnit unit,double resolution){
    if(unit==NewCanvasUnit::Pixels)return std::to_wstring(pixels);
    std::wostringstream text;text.imbue(std::locale::classic());text<<std::fixed<<std::setprecision(2)<<double(pixels)/resolution*newCanvasPerInch(unit);
    auto result=text.str();while(!result.empty()&&result.back()==L'0')result.pop_back();if(!result.empty()&&result.back()==L'.')result.pop_back();return result;
}
struct NewCanvasOptions {
    int width=1920,height=1080;double resolution=72;NewCanvasBackground background=NewCanvasBackground::Transparent;
    bool valid()const{return width>=1&&height>=1&&width<=MaxSide&&height<=MaxSide&&uint64_t(width)*height<=MaxPixels&&std::isfinite(resolution)&&resolution>=1&&resolution<=9600&&int(background)>=0&&int(background)<=2;}
};
struct NewCanvasDraft {
    std::wstring width=L"1920",height=L"1080";NewCanvasUnit unit=NewCanvasUnit::Pixels;double resolution=72;NewCanvasBackground background=NewCanvasBackground::Transparent;
    std::optional<NewCanvasOptions> options()const{
        auto w=newCanvasPixels(width,unit,resolution),h=newCanvasPixels(height,unit,resolution);if(!w||!h)return {};
        NewCanvasOptions result{*w,*h,resolution,background};return result.valid()?std::optional<NewCanvasOptions>(result):std::nullopt;
    }
    void setPixels(int w,int h){width=newCanvasText(w,unit,resolution);height=newCanvasText(h,unit,resolution);}
    void switchUnit(NewCanvasUnit next){auto w=newCanvasPixels(width,unit,resolution),h=newCanvasPixels(height,unit,resolution);if(w&&h){width=newCanvasText(*w,next,resolution);height=newCanvasText(*h,next,resolution);}unit=next;}
    int preset()const{auto o=options();if(o)for(size_t i=0;i<canvasPresets().size();++i)if(canvasPresets()[i].width==o->width&&canvasPresets()[i].height==o->height)return int(i);return -1;}
};
inline Document newCanvasDocument(const NewCanvasOptions& o,const std::atomic<bool>* cancel=nullptr){
    if(!o.valid())throw std::runtime_error("Enter valid final canvas dimensions.");
    auto checkpoint=[&]{if(cancel&&cancel->load())throw std::runtime_error("Image decoding canceled.");};checkpoint();
    Document d;d.id=newID();d.width=o.width;d.height=o.height;d.resolution=o.resolution;
    Layer layer;layer.id=newID();layer.name=o.background==NewCanvasBackground::Transparent?L"Layer 1":L"Background";layer.width=o.width;layer.height=o.height;
    if(o.background!=NewCanvasBackground::Transparent){layer.image=std::make_shared<Image>(o.width,o.height);auto color=o.background==NewCanvasBackground::White?solid(255,255,255):solid(0,0,0);
        for(int y=0;y<o.height;++y){checkpoint();std::fill_n(layer.image->pixels.begin()+size_t(y)*o.width,o.width,color);}}
    d.layers.push_back(std::move(layer));d.active=0;validate(d);return d;
}
}
