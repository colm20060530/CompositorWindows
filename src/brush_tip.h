#pragma once
#include "core.h"
namespace comp {
// MIT upstream BrushStroke.swift falloff/spacingFraction and
// MetalBrushCoverage.swift tipDensity/segmentDensity. Normalized by radius.
inline double brushHardness(double h){return std::isfinite(h)?std::clamp(h,0.,1.):1.;}
inline double brushFalloff(double u){u=std::clamp(u,0.,1.);return std::max(0.,(std::exp(-2.5*u*u)-std::exp(-2.5))/(1-std::exp(-2.5)));}
inline double brushTipDensity(double squared,double hardness){
    if(squared>=1)return 0;if(hardness>=1)return -std::log(.001);double t=std::clamp((std::sqrt(std::max(0.,squared))-hardness)/(1-hardness),0.,1.);
    return -std::log(std::max(1-brushFalloff(t),.001));
}
struct SoftBrushTip {
    double hardness=1;std::vector<float> density;
    explicit SoftBrushTip(double h=1):hardness(brushHardness(h)){
        // A Windows CPU lookup avoids exp/log in each quadrature sample.
        // Very thin soft rims use the exact formula rather than interpolation.
        if(hardness<.95){density.resize(16385);for(size_t i=0;i<density.size();++i)density[i]=float(brushTipDensity(double(i)/16384,hardness));}
    }
    double at(double squared)const{
        if(squared>=1)return 0;if(density.empty())return hardness<1?brushTipDensity(squared,hardness):0;
        double v=std::max(0.,squared)*16384;int i=int(v);double t=v-i;return density[i]*(1-t)+density[i+1]*t;
    }
};
struct SoftBrushSegment {
    const SoftBrushTip& tip;double length,ux,uy,spacing;
    SoftBrushSegment(const SoftBrushTip& t,double dx,double dy,double radius):tip(t),length(std::hypot(dx,dy)),ux(length?dx/length:0),uy(length?dy/length:0),spacing(std::max(.25,2*radius*.025)/radius){}
    double at(double px,double py)const{
        if(length<1e-6)return tip.at(px*px+py*py);
        double projection=px*ux+py*uy,perp=px*uy-py*ux,squared=perp*perp;
        if(squared>=1)return 0;double reach=std::sqrt(1-squared),lo=std::max(0.,projection-reach),hi=std::min(length,projection+reach);
        if(hi<=lo)return 0;double mid=(lo+hi)*.5,half=(hi-lo)*.5,integral=0;
        constexpr double nodes[]={.1834346425,.5255324099,.7966664774,.9602898565};
        constexpr double weights[]={.3626837834,.3137066459,.2223810345,.1012285363};
        for(int i=0;i<4;++i){double a=mid-half*nodes[i]-projection,b=mid+half*nodes[i]-projection;integral+=weights[i]*(tip.at(squared+a*a)+tip.at(squared+b*b));}
        return integral*half/spacing;
    }
};
// EditorSession+Brush.swift: a fifth of diameter, at least one pixel;
// hardness goes to the next 25% boundary, not simply +/-25%.
inline int stepBrushDiameter(int current,bool increase){
    return std::clamp(increase?std::max(current+1,int(std::lround(current*1.2))):std::min(current-1,int(std::lround(current/1.2))),1,2000);
}
inline double stepBrushHardness(double current,bool increase){
    double quarter=brushHardness(current)*4;return std::clamp(increase?std::floor(quarter+.001)+1:std::ceil(quarter-.001)-1,0.,4.)/4;
}
}
