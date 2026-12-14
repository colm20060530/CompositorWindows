#pragma once
#include "image_ops.h"
#include "camera_raw_rows.h"
#include <array>

// Windows approximation of ObjectSelection.swift's Core Image edge-preserving
// upsample. A luminance-guided bilateral interpolation aligns coarse model
// probabilities to local image edges; it is not Apple's proprietary filter.
namespace comp {
inline uint8_t objectGuideLuma(const Pixel& p){
    return uint8_t(std::clamp(int(std::lround(.2126*p.r+.7152*p.g+.0722*p.b+255-p.a)),0,255));
}
inline std::shared_ptr<GrayImage> objectEdgeUpsample(const Image& image,const float* coarse,const uint8_t* guide,int stride,int width,int height,const std::atomic<bool>* cancel=nullptr){
    checkSize(image.width,image.height);if(image.pixels.size()!=size_t(image.width)*image.height||!coarse||!guide||width<1||height<1||width>stride||height>640||stride>640)throw std::runtime_error("Invalid object mask.");
    imageOperationCancelled(cancel);auto out=std::make_shared<GrayImage>(image.width,image.height,uint8_t(0));
    static const auto range=[] {std::array<float,256> table{};for(int i=0;i<256;++i){double d=i/(255.*.15);table[i]=float(std::exp(-.5*d*d));}return table;}();
    cameraRawRows(image.width,image.height,4,[&](int first,int last){for(int y=first;y<last;++y){imageOperationCancelled(cancel);double sy=(y+.5)*height/image.height-.5;int iy=int(std::floor(sy));float fy=float(sy-iy);int y0=std::clamp(iy,0,height-1),y1=std::clamp(iy+1,0,height-1);
        for(int x=0;x<image.width;++x){auto p=image.at(x,y);if(p.a<128)continue;double sx=(x+.5)*width/image.width-.5;int ix=int(std::floor(sx));float fx=float(sx-ix);int x0=std::clamp(ix,0,width-1),x1=std::clamp(ix+1,0,width-1);size_t idx[]={size_t(y0)*stride+x0,size_t(y0)*stride+x1,size_t(y1)*stride+x0,size_t(y1)*stride+x1};float v[4];bool allIn=true,allOut=true;for(int i=0;i<4;++i){v[i]=std::isfinite(coarse[idx[i]])?std::clamp(coarse[idx[i]],0.f,1.f):0.f;allIn&=v[i]>.5f;allOut&=v[i]<=.5f;}if(allIn){out->at(x,y)=255;continue;}if(allOut)continue;
            float weights[]={(1-fx)*(1-fy),fx*(1-fy),(1-fx)*fy,fx*fy};int lum=objectGuideLuma(p);float sum=0,value=0;for(int i=0;i<4;++i){float w=weights[i]*range[std::abs(lum-int(guide[idx[i]]))];sum+=w;value+=w*v[i];}if(sum>1e-12f&&value/sum>.5f)out->at(x,y)=255;
        }} });return out;
}
}
