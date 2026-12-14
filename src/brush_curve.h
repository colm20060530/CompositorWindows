#pragma once
#include "brush_input.h"
#include <vector>
#include <algorithm>
namespace comp {
// Centripetal Catmull-Rom, based on BrushStroke.swift (MIT). Flatness is
// measured in document pixels and subdivision is bounded for pathological input.
struct BrushSegment { BrushPoint a,b; };
inline std::vector<BrushSegment> brushCurve(BrushPoint before,BrushPoint start,BrushPoint end,BrushPoint after){
    auto knot=[](double t,BrushPoint a,BrushPoint b){return t+std::max(.0001,std::sqrt(std::hypot(b.x-a.x,b.y-a.y)));};
    auto mix=[](BrushPoint a,BrushPoint b,double ta,double tb,double t){double wa=(tb-t)/(tb-ta),wb=(t-ta)/(tb-ta);return BrushPoint{a.x*wa+b.x*wb,a.y*wa+b.y*wb};};
    double t0=0,t1=knot(t0,before,start),t2=knot(t1,start,end),t3=knot(t2,end,after);
    auto point=[&](double u){if(u<=0)return start;if(u>=1)return end;double t=t1+(t2-t1)*u;
        auto a=mix(before,start,t0,t1,t),b=mix(start,end,t1,t2,t),c=mix(end,after,t2,t3,t);
        return mix(mix(a,b,t0,t2,t),mix(b,c,t1,t3,t),t1,t2,t);};
    std::vector<BrushSegment> out;
    auto subdivide=[&](auto&& self,BrushPoint a,BrushPoint b,double lo,double hi,int depth)->void{
        double dx=b.x-a.x,dy=b.y-a.y,len=dx*dx+dy*dy;
        auto error=[&](BrushPoint p){double t=len?std::clamp(((p.x-a.x)*dx+(p.y-a.y)*dy)/len,0.,1.):0.;return std::hypot(p.x-a.x-t*dx,p.y-a.y-t*dy);};
        double mid=(lo+hi)/2;auto m=point(mid);double e=std::max({error(m),error(point((lo+mid)/2)),error(point((mid+hi)/2))});
        if(e<=.2||depth>=10){out.push_back({a,b});return;}self(self,a,m,lo,mid,depth+1);self(self,m,b,mid,hi,depth+1);
    };
    subdivide(subdivide,start,end,0,1,0);return out;
}
struct BrushCurveState {
    std::vector<BrushPoint> samples;
    void reset(){samples.clear();}
    bool append(BrushPoint p){if(!std::isfinite(p.x)||!std::isfinite(p.y)||std::abs(p.x)>1e7||std::abs(p.y)>1e7)return false;
        if(!samples.empty()&&samples.back().x==p.x&&samples.back().y==p.y)return false;
        samples.push_back(p);if(samples.size()>4)samples.erase(samples.begin());return true;}
    std::vector<BrushSegment> settled()const{size_t n=samples.size();return n<3?std::vector<BrushSegment>{}:brushCurve(samples[n>=4?n-4:0],samples[n-3],samples[n-2],samples[n-1]);}
    std::vector<BrushSegment> final()const{size_t n=samples.size();return n<2?std::vector<BrushSegment>{}:brushCurve(samples[n>=3?n-3:0],samples[n-2],samples[n-1],samples[n-1]);}
};
}
