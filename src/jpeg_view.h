#pragma once
#include <array>
#include <optional>
#include <algorithm>
#include <cmath>
namespace comp {
// UI/JPEGExportSheet.swift JPEGPreview: image pixels per physical screen pixel.
struct JPEGView {
    int width=1,height=1;double zoom=0,x=0,y=0;
    double shown(double w,double h)const{return zoom>0?zoom:std::min(w/width,h/height);}
    std::optional<double> step(int direction,double w,double h)const{static const std::array<double,6> steps{{.25,.5,1,2,4,8}};double current=shown(w,h);if(direction>0){for(double s:steps)if(s>current*1.001)return s;}else for(auto i=steps.rbegin();i!=steps.rend();++i)if(*i<current*.999)return *i;return {};}
    void clamp(double w,double h){x=std::clamp(x,0.,std::max(0.,width*shown(w,h)-w));y=std::clamp(y,0.,std::max(0.,height*shown(w,h)-h));if(zoom==0)x=y=0;}
    void set(double next,double w,double h){double old=shown(w,h),fx=zoom>0?(x+std::min(w,width*old)/2)/(width*old):.5,fy=zoom>0?(y+std::min(h,height*old)/2)/(height*old):.5;zoom=next;if(next==0){x=y=0;return;}x=fx*width*next-w/2;y=fy*height*next-h/2;clamp(w,h);}
};
}
