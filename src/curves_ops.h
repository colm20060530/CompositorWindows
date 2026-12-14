#pragma once
#include "levels_ops.h"
namespace comp {
// MIT Compositor/Document/Curves.swift and UI/CurvesControls.swift.
struct CurvePoint {double x=0,y=0;bool operator==(const CurvePoint& p)const{return x==p.x&&y==p.y;}};
struct CurvesSettings {
    LevelsChannel channel=LevelsChannel::RGB;
    std::array<std::vector<CurvePoint>,4> channels{{{{0,0},{255,255}},{{0,0},{255,255}},{{0,0},{255,255}},{{0,0},{255,255}}}};
    bool valid()const{for(auto& p:channels){if(p.size()<2||p.size()>32||p.front().x!=0||p.back().x!=255)return false;for(size_t i=0;i<p.size();++i)if(!std::isfinite(p[i].x)||!std::isfinite(p[i].y)||p[i].x<0||p[i].x>255||p[i].y<0||p[i].y>255||i&&p[i-1].x>=p[i].x)return false;}return int(channel)>=0&&int(channel)<4;}
    bool identity()const{if(!valid())return false;for(auto& p:channels)for(auto point:p)if(point.x!=point.y)return false;return true;}
    double value(double x,int channelIndex)const{
        auto& p=channels.at(size_t(channelIndex));auto found=std::upper_bound(p.begin(),p.end(),x,[](double v,const CurvePoint& point){return v<point.x;});size_t i=found==p.begin()?0:std::min(p.size()-2,size_t(found-p.begin()-1));
        auto secant=[&](size_t j){return (p[j+1].y-p[j].y)/(p[j+1].x-p[j].x);};
        auto slope=[&](size_t j){if(!j)return secant(0);if(j==p.size()-1)return secant(j-1);double a=secant(j-1),b=secant(j);return a*b<=0?0.:2/(1/a+1/b);};
        double h=p[i+1].x-p[i].x,t=std::clamp((x-p[i].x)/h,0.,1.);return std::clamp((2*t*t*t-3*t*t+1)*p[i].y+(t*t*t-2*t*t+t)*h*slope(i)+(-2*t*t*t+3*t*t)*p[i+1].y+(t*t*t-t*t)*h*slope(i+1),0.,255.);
    }
    double apply(double value,int channelIndex)const{return this->value(this->value(value,channelIndex),0);}
};
inline int beginCurvePoint(CurvesSettings& s,double x,double y){
    if(!s.valid()||!std::isfinite(x)||!std::isfinite(y))return -1;x=std::clamp(x,0.,255.);y=std::clamp(y,0.,255.);auto& p=s.channels[size_t(s.channel)];int nearest=-1;double best=14;
    for(int i=0;i<int(p.size());++i){double distance=std::hypot(p[i].x-x,p[i].y-y);if(distance<best){nearest=i;best=distance;}}if(nearest>=0)return nearest;
    if(p.size()>=32||x<=1||x>=254||std::any_of(p.begin(),p.end(),[&](const CurvePoint& q){return std::abs(q.x-x)<=1;}))return -1;
    auto position=std::lower_bound(p.begin(),p.end(),x,[](const CurvePoint& point,double v){return point.x<v;});int index=int(position-p.begin());p.insert(position,{x,y});return index;
}
inline bool moveCurvePoint(CurvesSettings& s,int index,double x,double y){
    if(!std::isfinite(x)||!std::isfinite(y))return false;auto& p=s.channels[size_t(s.channel)];if(index<0||index>=int(p.size()))return false;auto point=p[size_t(index)];point.y=std::clamp(y,0.,255.);if(index>0&&index<int(p.size())-1)point.x=std::min(p[size_t(index)+1].x-1,std::max(p[size_t(index)-1].x+1,x));if(point==p[size_t(index)])return false;p[size_t(index)]=point;return true;
}
inline bool removeCurvePoint(CurvesSettings& s,int index){auto& p=s.channels[size_t(s.channel)];if(index<=0||index>=int(p.size())-1)return false;p.erase(p.begin()+index);return true;}
inline std::shared_ptr<Image> curvesImage(const Layer& source,const CurvesSettings& settings,const PixelSelectionPtr& selection,int w,int h,const std::atomic<bool>* cancel=nullptr){
    if(!settings.valid())throw std::runtime_error("Invalid curve points.");if(!source.image)throw std::runtime_error("Select one visible image layer to adjust colors.");levelsCancelled(cancel);if(settings.identity()||selection&&selection->empty())return source.image;
    std::array<float,768> tables{};for(int c=0;c<3;++c)for(int x=0;x<256;++x)tables[c*256+x]=float(settings.apply(x,3-c)/255.);auto out=std::make_shared<Image>(*source.image);
    for(int y=0;y<out->height;++y){levelsCancelled(cancel);levels_apply(reinterpret_cast<uint8_t*>(&out->at(0,y)),size_t(out->width),tables.data());if(selection)for(int x=0;x<out->width;++x){double a=levelsCoverage(source,selection,w,h,x,y)/255.;auto old=source.image->at(x,y);auto& p=out->at(x,y);for(int c=0;c<4;++c)(&p.b)[c]=uint8_t(std::lround((&old.b)[c]+((&p.b)[c]-(&old.b)[c])*a));}}return out;
}
inline std::optional<Document> revisedCurves(const Document& d,const std::shared_ptr<Image>& base,const CurvesSettings& settings,const std::atomic<bool>* cancel=nullptr){
    if(!canApplyLevels(d,false,false)||!base)return {};auto source=d.layers[d.active];source.image=base;auto image=curvesImage(source,settings,d.pixelSelection,d.width,d.height,cancel);auto old=d.layers[d.active].image;
    if(image==old||image->width==old->width&&image->height==old->height&&image->pixels.size()==old->pixels.size()&&!std::memcmp(image->pixels.data(),old->pixels.data(),old->pixels.size()*sizeof(Pixel)))return {};auto next=d;next.layers[next.active].image=image;validate(next);return next;
}
struct CurvesRecall : LevelsRecall {CurvesSettings curves;};
}
