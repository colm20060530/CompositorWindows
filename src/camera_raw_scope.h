#pragma once
#include "core.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <stdexcept>

namespace comp {
// CameraRawScope.make, upstream Compositor/Document/CameraRaw.swift (MIT).
// BGRA channels here are premultiplied, so hue uses channel ratios and each
// sample contributes its alpha. Gray/transparent pixels do not carry hue.
struct CameraRawVectorscope {
    static constexpr int side=64;
    std::array<double,side*side> bins{};
};
inline CameraRawVectorscope cameraRawVectorscope(const Image& image,const std::atomic<bool>* cancel=nullptr){
    CameraRawVectorscope out;
    constexpr double tau=6.283185307179586476925286766559;
    for(int y=0;y<image.height;++y){
        if(cancel&&cancel->load())throw std::runtime_error("Image operation canceled.");
        for(int x=0;x<image.width;++x){const auto& p=image.at(x,y);if(!p.a)continue;
            double r=std::min(int(p.r),int(p.a)),g=std::min(int(p.g),int(p.a)),b=std::min(int(p.b),int(p.a));
            double hi=std::max({r,g,b}),lo=std::min({r,g,b}),chroma=hi-lo;if(chroma<=1e-4*p.a||hi<=1e-4*p.a)continue;
            double hue=hi==r?(g-b)/chroma:hi==g?2+(b-r)/chroma:4+(r-g)/chroma;hue/=6;if(hue<0)hue+=1;
            double saturation=chroma/hi,angle=hue*tau;
            int col=std::clamp(int((.5+std::cos(angle)*saturation*.48)*CameraRawVectorscope::side),0,CameraRawVectorscope::side-1);
            int row=std::clamp(int((.5+std::sin(angle)*saturation*.48)*CameraRawVectorscope::side),0,CameraRawVectorscope::side-1);
            out.bins[size_t(row)*CameraRawVectorscope::side+col]+=p.a/255.;
        }
    }
    return out;
}
}
