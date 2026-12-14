#pragma once
#include "guided_matte.h"
#include "subject_ops.h"
#include "camera_raw_rows.h"
namespace comp {
struct SubjectRefineSettings {bool advanced=false;int refine=12,contrast=25,shift=0;};
inline std::shared_ptr<GrayImage> refineSubjectMask(const GrayImage& source,const Image& guide,SubjectRefineSettings s,const std::atomic<bool>* cancel=nullptr){
    if(source.width!=guide.width||source.height!=guide.height||source.pixels.size()!=guide.pixels.size())throw std::runtime_error("Invalid subject mask.");
    s.refine=std::clamp(s.refine,0,40);s.contrast=std::clamp(s.contrast,0,100);s.shift=std::clamp(s.shift,-10,10);
    auto out=std::make_shared<GrayImage>(source);if(!s.advanced)return out;int w=source.width,h=source.height;size_t count=source.pixels.size();
    std::vector<float> values(count),gray(count);for(int y=0;y<h;++y){imageOperationCancelled(cancel);for(int x=0;x<w;++x){auto i=size_t(y)*w+x;auto p=guide.pixels[i];values[i]=source.pixels[i]/255.f;gray[i]=(p.r*.2126f+p.g*.7152f+p.b*.0722f)/255.f;}}
    if(s.refine)values=guidedMatte(values,gray,w,h,s.refine,cancel);
    if(s.shift){double sigma=std::abs(s.shift)/2.;int radius=int(std::ceil(4*sigma));std::vector<double> kernel(size_t(radius*2+1));double sum=0;for(int i=-radius;i<=radius;++i){double v=std::exp(-i*i/(2*sigma*sigma));kernel[size_t(i+radius)]=v;sum+=v;}for(auto& v:kernel)v/=sum;
        std::vector<float> tmp(count),blur(count);for(int y=0;y<h;++y){imageOperationCancelled(cancel);for(int x=0;x<w;++x){double v=0;for(int i=-radius;i<=radius;++i)v+=kernel[size_t(i+radius)]*values[size_t(y)*w+std::clamp(x+i,0,w-1)];tmp[size_t(y)*w+x]=float(v);}}
        for(int y=0;y<h;++y){imageOperationCancelled(cancel);for(int x=0;x<w;++x){double v=0;for(int i=-radius;i<=radius;++i)v+=kernel[size_t(i+radius)]*tmp[size_t(std::clamp(y+i,0,h-1))*w+x];blur[size_t(y)*w+x]=float(v);}}
        double level=s.shift<0?.75:.25;for(size_t i=0;i<count;++i)values[i]=float(std::clamp((blur[i]-level)*1000.,0.,1.));}
    double slope=1/std::max(.02,1-s.contrast/100.*.98);for(int y=0;y<h;++y){imageOperationCancelled(cancel);for(int x=0;x<w;++x){size_t i=size_t(y)*w+x;out->pixels[i]=uint8_t(std::lround(std::clamp((values[i]-.5)*slope+.5,0.,1.)*255));}}return out;
}
// Interactive approximation is bounded to 768 pixels on the long edge. The
// original full-resolution pixels are retained for the final calculation.
inline std::shared_ptr<GrayImage> refineSubjectPreview(const GrayImage& source,const Image& guide,SubjectRefineSettings settings,const std::atomic<bool>* cancel=nullptr){
    if(!settings.advanced||std::max(source.width,source.height)<=768)return refineSubjectMask(source,guide,settings,cancel);
    double scale=768.0/std::max(source.width,source.height);int w=std::max(1,int(std::lround(source.width*scale))),h=std::max(1,int(std::lround(source.height*scale)));
    GrayImage reduced(w,h,uint8_t(0));Image sample(w,h);
    for(int y=0;y<h;++y){imageOperationCancelled(cancel);for(int x=0;x<w;++x){int sx=std::min(source.width-1,int((x+.5)/scale)),sy=std::min(source.height-1,int((y+.5)/scale));reduced.at(x,y)=source.at(sx,sy);sample.at(x,y)=guide.at(sx,sy);}}
    settings.refine=settings.refine?std::max(1,int(std::lround(settings.refine*scale))):0;settings.shift=int(std::lround(settings.shift*scale));
    auto coarse=refineSubjectMask(reduced,sample,settings,cancel);auto result=std::make_shared<GrayImage>(source.width,source.height,uint8_t(0));
    cameraRawRows(source.width,source.height,4,[&](int first,int last){for(int y=first;y<last;++y){imageOperationCancelled(cancel);for(int x=0;x<source.width;++x){double value=resizepixels::sampleChannel((x+.5)*w/source.width,(y+.5)*h/source.height,w,h,ResizeSampling::Smooth,[&](int xx,int yy){return double(coarse->at(xx,yy));});result->at(x,y)=uint8_t(std::clamp(std::lround(value),0L,255L));}}});
    return result;
}
}
