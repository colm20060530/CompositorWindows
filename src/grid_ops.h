#pragma once
#include "core.h"
#include <array>
namespace comp {
// MIT Compositor Document/Guides.swift: LayoutGrid and GridAppearance.
struct LayoutGrid {
    int spacing=64,subdivisions=8;
    LayoutGrid(int gap=64,int parts=8):spacing(std::clamp(gap,2,4096)),subdivisions(std::min({std::clamp(parts,1,64),std::clamp(gap,2,4096)})){}
    double step()const{return double(spacing)/subdivisions;}
    bool operator==(const LayoutGrid& g)const{return spacing==g.spacing&&subdivisions==g.subdivisions;}
    std::vector<double> lines(double length)const{
        if(!std::isfinite(length)||length<0)return {0};int count=int(std::floor(length/step()+.001));std::vector<double> values;values.reserve(size_t(count)+1);for(int i=0;i<=count;++i)values.push_back(std::round(i*step()));return values;
    }
    bool isMajor(double value)const{return std::abs(std::fmod(std::round(value),double(spacing)))<.001;}
};
enum class GridPreset {LightGray,LightBlue,LightRed,Green,MediumBlue,Yellow,Magenta,Cyan,Black,Custom};
enum class GridStyle {Lines,Dashed,Dots};
struct GridAppearance {
    GridPreset preset=GridPreset::LightGray;GridStyle style=GridStyle::Lines;int opacity=45;uint32_t custom=0xb3b3b3;
    bool valid()const{return int(preset)>=0&&int(preset)<=9&&int(style)>=0&&int(style)<=2&&opacity>=1&&opacity<=100&&custom<=0xffffff;}
    bool operator==(const GridAppearance& a)const{return preset==a.preset&&style==a.style&&opacity==a.opacity&&custom==a.custom;}
    std::array<double,3> color()const{
        static constexpr std::array<std::array<double,3>,9> colors{{{{.7,.7,.7}},{{.29,.78,1}},{{1,.4,.4}},{{.25,.8,.25}},{{.2,.4,1}},{{1,1,0}},{{1,0,1}},{{0,1,1}},{{0,0,0}}}};
        if(preset==GridPreset::Custom)return {{double(custom&255)/255,double((custom>>8)&255)/255,double((custom>>16)&255)/255}};return colors[size_t(preset)];
    }
    double majorAlpha()const{return std::clamp(opacity,1,100)/100.;}
    double minorAlpha()const{return majorAlpha()*28/45;}
    std::vector<double> dashes()const{return style==GridStyle::Lines?std::vector<double>{}:style==GridStyle::Dashed?std::vector<double>{4,3}:std::vector<double>{1,2};}
    void restoreDefaults(){auto kept=custom;*this=GridAppearance{};custom=kept;}
};
inline bool validGridDraft(int spacing,int subdivisions){return spacing>=2&&spacing<=4096&&subdivisions>=1&&subdivisions<=64&&subdivisions<=spacing;}
}
