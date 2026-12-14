#pragma once
#include "levels_ops.h"
#include <mutex>
#include <future>
#include <thread>
namespace comp {
// MIT Document/HueSaturation.swift: circular bands, HSL response and 33-cube.
inline double wrapHue(double h){double v=std::fmod(h,360.);return v<0?v+360:v;}
struct HueBand {
    double falloffStart=0,rangeStart=0,rangeEnd=360,falloffEnd=360;
    bool operator==(const HueBand& b)const{return falloffStart==b.falloffStart&&rangeStart==b.rangeStart&&rangeEnd==b.rangeEnd&&falloffEnd==b.falloffEnd;}
    static double forward(double a,double b){return wrapHue(b-a);}
    std::array<double,4> handles()const{return {{falloffStart,rangeStart,rangeEnd,falloffEnd}};}
    double weight(double hue)const{double span=forward(falloffStart,falloffEnd);if(span<=0)return 1;double p=forward(falloffStart,hue);if(p>span)return 0;double leading=forward(falloffStart,rangeStart),plateau=forward(falloffStart,rangeEnd);if(p<leading)return leading>0?p/leading:1;if(p<=plateau)return 1;double trailing=span-plateau;return trailing>0?(span-p)/trailing:1;}
    HueBand centered(double hue)const{double core=forward(rangeStart,rangeEnd),a=forward(falloffStart,rangeStart),b=forward(rangeEnd,falloffEnd),start=wrapHue(hue-core/2);return {wrapHue(start-a),start,wrapHue(start+core),wrapHue(start+core+b)};}
    void normalize(){falloffStart=wrapHue(falloffStart);rangeStart=wrapHue(rangeStart);rangeEnd=wrapHue(rangeEnd);falloffEnd=wrapHue(falloffEnd);if(forward(falloffStart,falloffEnd)>350)falloffEnd=wrapHue(falloffStart+350);}
    void include(double hue){if(weight(hue)>=1)return;double a=forward(falloffStart,rangeStart),b=forward(rangeEnd,falloffEnd);if(forward(hue,rangeStart)<=forward(rangeEnd,hue)){rangeStart=hue;falloffStart=hue-a;}else{rangeEnd=hue;falloffEnd=hue+b;}normalize();}
    void exclude(double hue){if(weight(hue)<=0)return;double a=forward(falloffStart,rangeStart),b=forward(rangeEnd,falloffEnd);if(forward(falloffStart,hue)<=forward(hue,falloffEnd)){falloffStart=hue+1;rangeStart=hue+1+a;}else{falloffEnd=hue-1;rangeEnd=hue-1-b;}normalize();}
    bool setHandle(int index,double degrees){if(index<0||index>3||!std::isfinite(degrees))return false;auto b=*this;auto values=b.handles();values[size_t(index)]=wrapHue(degrees);b={values[0],values[1],values[2],values[3]};double span=forward(b.falloffStart,b.falloffEnd),a=forward(b.falloffStart,b.rangeStart),end=forward(b.falloffStart,b.rangeEnd);if(span<=1||span>350||a>end||end>span||b==*this)return false;*this=b;return true;}
};
inline HueBand defaultHueBand(int range){if(range==0)return {};double center=(range-1)*60.;return {wrapHue(center-45),wrapHue(center-15),wrapHue(center+15),wrapHue(center+45)};}
struct HueAdjustment {double hue=0,saturation=0,lightness=0;bool operator==(const HueAdjustment& a)const{return hue==a.hue&&saturation==a.saturation&&lightness==a.lightness;}};
struct HueSettings {
    int range=0;bool colorize=false,invert=false;std::array<HueAdjustment,7> adjustments{};std::array<HueBand,7> bands;
    HueSettings(){for(int i=0;i<7;++i)bands[size_t(i)]=defaultHueBand(i);}
    bool operator==(const HueSettings& s)const{return range==s.range&&colorize==s.colorize&&invert==s.invert&&adjustments==s.adjustments&&bands==s.bands;}
    static HueSettings colorizeStart(){HueSettings s;s.colorize=true;s.adjustments[0].saturation=25;return s;}
    bool identity()const{return !colorize&&std::all_of(adjustments.begin(),adjustments.end(),[](auto a){return a==HueAdjustment{};});}
    bool valid()const{if(range<0||range>6)return false;for(auto a:adjustments)if(!std::isfinite(a.hue)||!std::isfinite(a.saturation)||!std::isfinite(a.lightness)||a.hue<(colorize?0:-180)||a.hue>(colorize?360:180)||a.saturation<(colorize?0:-100)||a.saturation>100||a.lightness<-100||a.lightness>100)return false;for(auto b:bands)for(double v:b.handles())if(!std::isfinite(v)||v<0||v>360)return false;return true;}
    double weight(int r,double h)const{if(!r)return 1;double w=bands[size_t(r)].weight(h);return invert&&r==range?1-w:w;}
};
using HueResponse=std::array<std::array<double,3>,361>;
inline HueResponse hueResponse(const HueSettings& s){HueResponse result{};for(int h=0;h<=360;++h)for(int r=0;r<7;++r){auto a=s.adjustments[size_t(r)];double w=s.weight(r,h);result[size_t(h)][0]+=a.hue*w;result[size_t(h)][1]+=a.saturation*w;result[size_t(h)][2]+=a.lightness*w;}return result;}
inline std::array<double,3> hueHSL(double r,double g,double b){double hi=std::max({r,g,b}),lo=std::min({r,g,b}),l=(hi+lo)/2,delta=hi-lo;if(delta<=0)return {{0,0,l}};double hue=hi==r?(g-b)/delta:hi==g?(b-r)/delta+2:(r-g)/delta+4;return {{wrapHue(hue*60),std::min(1.,delta/(1-std::abs(2*l-1))),l}};}
inline std::array<double,3> hueRGB(double h,double s,double l){if(s<=0)return {{l,l,l}};double c=(1-std::abs(2*l-1))*s,sector=wrapHue(h)/60,x=c*(1-std::abs(std::fmod(sector,2.)-1)),m=l-c/2;std::array<double,3> p{};switch(int(sector)){case 0:p={{c,x,0}};break;case 1:p={{x,c,0}};break;case 2:p={{0,c,x}};break;case 3:p={{0,x,c}};break;case 4:p={{x,0,c}};break;default:p={{c,0,x}};}for(auto& v:p)v=std::clamp(v+m,0.,1.);return p;}
inline double hueSaturationAmount(double s,double amount){double a=std::clamp(amount/100,-1.,1.);if(a<=0)return std::max(0.,s*(1+a));return a>=1?(s>0?1.:0.):std::min(1.,s/(1-a));}
inline std::array<double,3> hueAdjust(double r,double g,double b,const HueSettings& settings,const HueResponse& response){auto hsl=hueHSL(r,g,b);double lightness=0;if(settings.colorize){auto a=settings.adjustments[size_t(settings.range)];hsl[0]=wrapHue(a.hue);hsl[1]=std::clamp(a.saturation/100,0.,1.);lightness=a.lightness/100;}else{auto a=response[size_t(std::clamp(int(std::lround(hsl[0])),0,360))];hsl[0]=wrapHue(hsl[0]+a[0]);hsl[1]=hueSaturationAmount(hsl[1],a[1]);lightness=a[2]/100;}double a=std::clamp(lightness,-1.,1.);hsl[2]=a>=0?hsl[2]+(1-hsl[2])*a:hsl[2]*(1+a);return hueRGB(hsl[0],hsl[1],std::clamp(hsl[2],0.,1.));}
inline double shiftedHue(double hue,const HueSettings& s){double shifted=hue;for(int r=0;r<7;++r)shifted+=s.adjustments[size_t(r)].hue*s.weight(r,hue);return wrapHue(shifted);}
inline std::shared_ptr<const std::vector<float>> hueCube(const HueSettings& settings,const std::atomic<bool>* cancel=nullptr){
    if(!settings.valid())throw std::runtime_error("Invalid hue/saturation settings.");struct Entry{HueSettings settings;std::shared_ptr<const std::vector<float>> table;};static std::mutex mutex;static std::vector<Entry> cache;
    {std::lock_guard<std::mutex> lock(mutex);for(auto& entry:cache)if(entry.settings==settings)return entry.table;}
    auto response=hueResponse(settings);auto table=std::make_shared<std::vector<float>>(33*33*33*4);size_t i=0;
    // Original C sees RGBA; reorder cube axes and output channels for Windows BGRA.
    for(int r=0;r<33;++r){levelsCancelled(cancel);for(int g=0;g<33;++g)for(int b=0;b<33;++b){auto p=hueAdjust(r/32.,g/32.,b/32.,settings,response);(*table)[i++]=float(p[2]);(*table)[i++]=float(p[1]);(*table)[i++]=float(p[0]);(*table)[i++]=1;}}
    std::lock_guard<std::mutex> lock(mutex);for(auto& entry:cache)if(entry.settings==settings)return entry.table;cache.insert(cache.begin(),{settings,table});if(cache.size()>8)cache.pop_back();return table;
}
inline std::shared_ptr<Image> hueImage(const Layer& source,const HueSettings& s,const PixelSelectionPtr& selection,int w,int h,const std::atomic<bool>* cancel=nullptr,int workers=0){
    if(!source.image||!s.valid())throw std::runtime_error("Invalid hue/saturation settings.");levelsCancelled(cancel);if(s.identity()||selection&&selection->empty())return source.image;auto table=hueCube(s,cancel);auto out=std::make_shared<Image>(*source.image);
    auto rows=[&](int begin,int end){for(int y=begin;y<end;++y){levelsCancelled(cancel);cube_apply(reinterpret_cast<uint8_t*>(&out->at(0,y)),size_t(out->width),table->data(),33);if(selection)for(int x=0;x<out->width;++x){double a=levelsCoverage(source,selection,w,h,x,y)/255.;auto& p=out->at(x,y);auto old=source.image->at(x,y);for(int c=0;c<4;++c)(&p.b)[c]=uint8_t(std::lround((&old.b)[c]+((&p.b)[c]-(&old.b)[c])*a));}}};
    // BrushRaster.inBands: disjoint scanline bands retain exact original C bytes.
    // Leave capacity for the UI/compositor; tiny images stay on this worker.
    unsigned available=std::thread::hardware_concurrency();int count=workers>0?workers:int(available>2?available-2:1);count=std::clamp(count,1,8);count=std::min(count,std::max(1,out->height/32));if(out->pixels.size()<262144)count=1;
    std::vector<std::future<void>> bands;bands.reserve(size_t(count-1));for(int i=1;i<count;++i)bands.emplace_back(std::async(std::launch::async,rows,out->height*i/count,out->height*(i+1)/count));rows(0,out->height/count);for(auto& band:bands)band.get();return out;
}
inline std::optional<Document> revisedHue(const Document& d,const std::shared_ptr<Image>& base,const HueSettings& s,const std::atomic<bool>* cancel=nullptr){if(!canApplyLevels(d,false,false)||!base)return {};auto source=d.layers[d.active];source.image=base;auto image=hueImage(source,s,d.pixelSelection,d.width,d.height,cancel);auto old=d.layers[d.active].image;if(image==old||image->width==old->width&&image->height==old->height&&image->pixels.size()==old->pixels.size()&&!std::memcmp(image->pixels.data(),old->pixels.data(),old->pixels.size()*4))return {};auto next=d;next.layers[next.active].image=image;validate(next);return next;}
struct HueRecall : LevelsRecall {HueSettings hue;};
inline std::optional<double> sampledCompositeHue(Document document,double x,double y){
    if(!std::isfinite(x)||!std::isfinite(y)||x<0||y<0||x>=document.width||y>=document.height)return {};double dx=std::floor(x),dy=std::floor(y);document.width=document.height=1;
    for(auto& layer:document.layers){layer.x-=dx;layer.y-=dy;if(layer.maskPlacement){layer.maskPlacement->x-=dx;layer.maskPlacement->y-=dy;}}auto pixel=composite(document).at(0,0);if(!pixel.a)return {};
    double r=std::lround(std::min(pixel.r,pixel.a)*255./pixel.a)/255.,g=std::lround(std::min(pixel.g,pixel.a)*255./pixel.a)/255.,b=std::lround(std::min(pixel.b,pixel.a)*255./pixel.a)/255.;double high=std::max({r,g,b}),low=std::min({r,g,b});if(high<=0||(high-low)/high<=.02)return {};return hueHSL(r,g,b)[0];
}
inline bool sampleHueBand(HueSettings& s,double hue,int mode){if(s.range==0||s.colorize||!std::isfinite(hue)||mode<0||mode>2)return false;auto before=s.bands[size_t(s.range)];auto& band=s.bands[size_t(s.range)];if(mode==0)band=band.centered(hue);else if(mode==1)band.include(hue);else band.exclude(hue);return !(before==band);}
struct HueTarget {int range=1;double hue=0,saturation=0;};
inline HueTarget beginHueTarget(HueSettings& s,double hue){int selected=1;double best=-1;for(int r=1;r<7;++r){double w=s.weight(r,hue);if(w>best){best=w;selected=r;}}s.range=selected;auto a=s.adjustments[size_t(selected)];return {selected,a.hue,a.saturation};}
inline void dragHueTarget(HueSettings& s,const HueTarget& drag,double delta,bool hue){auto& a=s.adjustments[size_t(drag.range)];if(hue)a.hue=std::clamp(drag.hue+delta/2,-180.,180.);else a.saturation=std::clamp(drag.saturation+delta/2,-100.,100.);}
}
