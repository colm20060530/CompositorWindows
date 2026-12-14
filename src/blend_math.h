#pragma once
#include "core.h"
#include <array>
// Platform replacement, not an upstream pixel-kernel port. W3C Compositing Level 1,
// sections 10.2 and 10.3: https://www.w3.org/TR/compositing-1/#blending
// Encoded sRGB, matching upstream SeparableBlend.swift's working-space intent.
namespace comp::blendmath {
using RGB=std::array<double,3>;
inline double lum(RGB c){return .30*c[0]+.59*c[1]+.11*c[2];}
inline double sat(RGB c){return *std::max_element(c.begin(),c.end())-*std::min_element(c.begin(),c.end());}
inline RGB setLum(RGB c,double l){
    double delta=l-lum(c);for(auto& v:c)v+=delta;
    double n=*std::min_element(c.begin(),c.end()),x=*std::max_element(c.begin(),c.end());
    if(n<0)for(auto& v:c)v=l+(v-l)*l/(l-n);
    if(x>1)for(auto& v:c)v=l+(v-l)*(1-l)/(x-l);
    return c;
}
inline RGB setSat(RGB c,double s){
    std::array<int,3> i={0,1,2};std::sort(i.begin(),i.end(),[&](int a,int b){return c[a]<c[b];});
    double lo=c[i[0]],hi=c[i[2]];
    if(hi>lo){c[i[1]]=(c[i[1]]-lo)*s/(hi-lo);c[i[2]]=s;}
    else c[i[1]]=c[i[2]]=0;
    c[i[0]]=0;return c;
}
inline RGB components(RGB b,RGB s,Blend mode){
    switch(mode){
    case Blend::Hue:return setLum(setSat(s,sat(b)),lum(b));
    case Blend::Saturation:return setLum(setSat(b,sat(s)),lum(b));
    case Blend::Color:return setLum(s,lum(b));
    case Blend::Luminosity:return setLum(b,lum(s));
    default:return s;
    }
}
}
