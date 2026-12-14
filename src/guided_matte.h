#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <stdexcept>
#include <vector>

// Port of GuidedMatte.swift (Wonder Assembly LLC, MIT). Gray samples are 0..1.
namespace comp {
inline std::vector<float> guidedBox(const std::vector<float>& source,int w,int h,int radius,const std::atomic<bool>* cancel=nullptr){
    if(w<=0||h<=0||radius<0||radius>40||source.size()!=size_t(w)*h)throw std::runtime_error("Invalid guided matte input.");
    const float span=float(radius*2+1);std::vector<float> horizontal(source.size()),result(source.size());
    for(int y=0;y<h;++y){if(cancel&&cancel->load())throw std::runtime_error("Image operation canceled.");size_t row=size_t(y)*w;double sum=0;
        for(int x=-radius;x<=radius;++x)sum+=source[row+std::clamp(x,0,w-1)];
        for(int x=0;x<w;++x){horizontal[row+x]=float(sum/span);sum-=source[row+std::clamp(x-radius,0,w-1)];sum+=source[row+std::clamp(x+radius+1,0,w-1)];}}
    for(int x=0;x<w;++x){if(cancel&&cancel->load())throw std::runtime_error("Image operation canceled.");double sum=0;
        for(int y=-radius;y<=radius;++y)sum+=horizontal[size_t(std::clamp(y,0,h-1))*w+x];
        for(int y=0;y<h;++y){result[size_t(y)*w+x]=float(sum/span);sum-=horizontal[size_t(std::clamp(y-radius,0,h-1))*w+x];sum+=horizontal[size_t(std::clamp(y+radius+1,0,h-1))*w+x];}}
    return result;
}
inline std::vector<float> guidedMatte(const std::vector<float>& mask,const std::vector<float>& guide,int w,int h,int radius,const std::atomic<bool>* cancel=nullptr){
    auto meanGuide=guidedBox(guide,w,h,radius,cancel),meanMask=guidedBox(mask,w,h,radius,cancel);size_t count=mask.size();
    std::vector<float> squares(count),products(count);for(size_t i=0;i<count;++i){squares[i]=guide[i]*guide[i];products[i]=guide[i]*mask[i];}
    auto meanSquares=guidedBox(squares,w,h,radius,cancel),meanProducts=guidedBox(products,w,h,radius,cancel);
    std::vector<float> slope(count),offset(count);for(size_t i=0;i<count;++i){float variance=meanSquares[i]-meanGuide[i]*meanGuide[i];float covariance=meanProducts[i]-meanGuide[i]*meanMask[i];slope[i]=covariance/(variance+1e-4f);offset[i]=meanMask[i]-slope[i]*meanGuide[i];}
    auto meanSlope=guidedBox(slope,w,h,radius,cancel),meanOffset=guidedBox(offset,w,h,radius,cancel);
    std::vector<float> result(count);for(size_t i=0;i<count;++i)result[i]=std::clamp(meanSlope[i]*guide[i]+meanOffset[i],0.f,1.f);return result;
}
}
