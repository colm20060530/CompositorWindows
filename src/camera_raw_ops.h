#pragma once
#include "core.h"
#include "curves_ops.h"
#include "camera_raw_rows.h"
namespace comp {
#include "camera_raw_curve_mixer_ops.h"
#include "camera_raw_geometry_model.h"
// CameraRawDetailSettings, MIT Document/CameraRawDetailOptics.swift.
struct CameraRawDetail {
    std::array<double,10> values{{0,10,25,0,0,50,0,0,50,50}};bool enabled=true;
    std::pair<double,double> limits(int i)const{return {0,i==0?150:100};}
    bool valid()const{for(int i=0;i<10;++i){auto b=limits(i);if(!std::isfinite(values[size_t(i)])||values[size_t(i)]<b.first||values[size_t(i)]>b.second)return false;}return true;}
    bool identity()const{return !enabled||(values[0]==0&&values[4]==0&&values[7]==0);}
    bool operator==(const CameraRawDetail& s)const{return values==s.values&&enabled==s.enabled;}
};
// CameraRawOpticsSettings, MIT CameraRawDetailOptics.swift; rendered-layer generic profile.
struct CameraRawOptics {
    std::array<double,11> values{{100,100,0,0,270,310,0,60,120,0,50}};
    bool chromatic=false,profile=false,enabled=true;
    std::pair<double,double> limits(int i)const{return i==2||i==9?std::pair<double,double>{-100,100}:i==4||i==5||i==7||i==8?std::pair<double,double>{0,360}:std::pair<double,double>{0,100};}
    bool valid()const{for(int i=0;i<11;++i){auto b=limits(i);if(!std::isfinite(values[size_t(i)])||values[size_t(i)]<b.first||values[size_t(i)]>b.second)return false;}return true;}
    bool identity()const{return !enabled||(!chromatic&&!profile&&values[2]==0&&values[3]==0&&values[6]==0&&values[9]==0);}
    bool operator==(const CameraRawOptics& s)const{return values==s.values&&chromatic==s.chromatic&&profile==s.profile&&enabled==s.enabled;}
    CameraRawOptics normalized()const{auto s=*this;if(s.values[4]>s.values[5])std::swap(s.values[4],s.values[5]);if(s.values[7]>s.values[8])std::swap(s.values[7],s.values[8]);return s;}
    double distortionK()const{return values[2]/100*.35+(profile?values[0]/100*.35:0);}
    void sample(const std::array<double,3>& rgb){
        double r=rgb[0],g=rgb[1],b=rgb[2],hi=std::max({r,g,b}),lo=std::min({r,g,b}),chroma=hi-lo,hue=0;
        if(chroma>1e-6){hue=(hi==r?std::fmod((g-b)/chroma,6.):hi==g?(b-r)/chroma+2:(r-g)/chroma+4)*60;if(hue<0)hue+=360;}
        int start=std::abs(hue-290)<std::abs(hue-90)?3:6;values[size_t(start+1)]=std::clamp(hue-25,0.,360.);values[size_t(start+2)]=std::clamp(hue+25,0.,360.);if(values[size_t(start)]==0)values[size_t(start)]=50;
    }
};
// CameraRawSettings Effects defaults, ranges and shared group visibility.
struct CameraRawEffects {
    std::array<double,15> values{{0,0,0,0,0,0,0,0,50,0,50,0,0,25,50}};
    int glowStyle=0,vignetteStyle=0;bool enabled=true;
    std::pair<double,double> limits(int i)const{return i==0||i==1||i==2||i==4||i==5||i==6||i==7||i==9?std::pair<double,double>{-100,100}:std::pair<double,double>{0,100};}
    bool valid()const{if(glowStyle<0||glowStyle>2||vignetteStyle<0||vignetteStyle>2)return false;for(int i=0;i<15;++i){auto b=limits(i);if(!std::isfinite(values[size_t(i)])||values[size_t(i)]<b.first||values[size_t(i)]>b.second)return false;}return true;}
    bool identity()const{return !enabled||(values[0]==0&&values[1]==0&&values[2]==0&&values[3]==0&&values[7]==0&&values[12]==0);}
    bool operator==(const CameraRawEffects& s)const{return values==s.values&&glowStyle==s.glowStyle&&vignetteStyle==s.vignetteStyle&&enabled==s.enabled;}
};
// CameraRawGradingSettings / CameraRawCalibrationSettings, translated from pinned Swift.
struct CameraRawGrading {
    std::array<double,14> values{{0,0,0,0,0,0,0,0,0,0,0,0,50,0}};
    bool enabled=true;
    std::pair<double,double> limits(int i)const{return i==12?std::pair<double,double>{0,100}:i==13||i%3==2?std::pair<double,double>{-100,100}:i%3==0?std::pair<double,double>{0,360}:std::pair<double,double>{0,100};}
    bool valid()const{for(int i=0;i<14;++i){auto b=limits(i);if(!std::isfinite(values[size_t(i)])||values[size_t(i)]<b.first||values[size_t(i)]>b.second)return false;}return true;}
    bool identity()const{if(!enabled)return true;for(int i=0;i<4;++i)if(values[size_t(i*3+1)]!=0||values[size_t(i*3+2)]!=0)return false;return true;}
    bool operator==(const CameraRawGrading& s)const{return values==s.values&&enabled==s.enabled;}
    std::array<float,12> floats()const{std::array<float,12> out{};for(int i=0;i<12;++i)out[size_t(i)]=float(values[size_t(i)]/(i%3==0?360:100));return out;}
};
struct CameraRawCalibration {
    std::array<double,7> values{};int process=6;bool enabled=true;
    bool valid()const{if(process<1||process>6)return false;for(auto v:values)if(!std::isfinite(v)||v<-100||v>100)return false;return true;}
    bool identity()const{return !enabled||std::all_of(values.begin(),values.end(),[](double v){return v==0;});}
    bool operator==(const CameraRawCalibration& s)const{return values==s.values&&process==s.process&&enabled==s.enabled;}
};
inline int cameraRawPageRows(int page){return std::array<int,9>{{6,4,3,4,5,3,2,5,2}}.at(size_t(page));}
inline int cameraRawPageIndex(int page,int row){return std::array<int,9>{{0,6,10,13,17,22,37,39,44}}.at(size_t(page))+row;}
inline const wchar_t* cameraRawAxisLabel(int axis){static const wchar_t* names[]={L"Exposure",L"Contrast",L"Highlights",L"Shadows",L"Whites",L"Blacks",L"Temperature",L"Tint (green / magenta)",L"Vibrance",L"Saturation",L"Texture",L"Clarity",L"Dehaze",L"Glow",L"Range",L"Spread",L"Warmth",L"Amount",L"Midpoint",L"Roundness",L"Feather",L"Highlights",L"Amount",L"Size",L"Roughness",L"Hue",L"Saturation",L"Luminance",L"Hue",L"Saturation",L"Luminance",L"Hue",L"Saturation",L"Luminance",L"Hue",L"Saturation",L"Luminance",L"Blending",L"Balance",L"Shadow Tint",L"Red Primary Hue",L"Red Primary Saturation",L"Green Primary Hue",L"Green Primary Saturation",L"Blue Primary Hue",L"Blue Primary Saturation"};return names[axis];}
// CameraRawSettings.gains / neutralize / averageLinear (Compositor, MIT).
inline std::array<double,3> cameraRawGains(double temperature,double tint){
    const double warm=temperature/100,magenta=tint/100;
    return {1+.35*warm+.15*magenta,1-.30*magenta,1-.35*warm+.15*magenta};
}
inline double cameraRawDecode(double v){return v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4);}
inline std::optional<std::array<double,2>> cameraRawNeutralize(double r,double g,double b){
    if(!std::isfinite(r)||!std::isfinite(g)||!std::isfinite(b)||r<=1e-4||g<=1e-4||b<=1e-4)return {};
    const double a1=.35*r,b1=.15*r+.30*g,c1=g-r,a2=-.35*b,b2=.15*b+.30*g,c2=g-b,det=a1*b2-a2*b1;
    if(std::abs(det)<=1e-8)return {};
    double warm=(c1*b2-c2*b1)/det*100,magenta=(a1*c2-a2*c1)/det*100;
    if(!std::isfinite(warm)||!std::isfinite(magenta))return {};
    return std::array<double,2>{std::clamp(warm,-100.,100.),std::clamp(magenta,-100.,100.)};
}
inline std::optional<std::array<double,2>> cameraRawAutoBalance(const Image& source,const std::atomic<bool>* cancel=nullptr){
    double r=0,g=0,b=0,count=0;
    for(int y=0;y<source.height;++y){
        if(cancel&&cancel->load())throw std::runtime_error("Operation canceled.");
        for(int x=0;x<source.width;++x){const auto p=source.at(x,y);if(!p.a)continue;
            r+=cameraRawDecode(std::min(1.,p.r/double(p.a)));g+=cameraRawDecode(std::min(1.,p.g/double(p.a)));b+=cameraRawDecode(std::min(1.,p.b/double(p.a)));++count;
        }
    }
    return count?cameraRawNeutralize(r/count,g/count,b/count):std::optional<std::array<double,2>>{};
}
}
