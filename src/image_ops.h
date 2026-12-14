#pragma once
#include "canvas_ops.h"
#include "layer_groups.h"
#include <atomic>
namespace comp {
// MIT Compositor IO/ImageResizer.swift, Document/ImageTrim.swift and
// UI/ImageSizeSheet.swift. Apple raster APIs are replaced by CPU sampling.
using ResizeSampling=LayerSampling;
struct ImageSizeOptions {int width,height;double resolution;ResizeSampling sampling=ResizeSampling::High;};
struct ImageSizeDraft {
    int originalWidth,originalHeight;double width,height,resolution,lastResolution;
    bool locked=true,resample=true;CanvasUnit unit=CanvasUnit::Pixels;
    ImageSizeDraft(int w,int h,double ppi):originalWidth(w),originalHeight(h),width(w),height(h),resolution(ppi),lastResolution(ppi){}
    double displayed(bool x)const {double p=x?width:height;switch(unit){case CanvasUnit::Percent:return p/(x?originalWidth:originalHeight)*100;case CanvasUnit::Inches:return p/resolution;case CanvasUnit::Centimeters:return p/resolution*2.54;default:return p;}}
    void setResolution(double value){
        if(std::isfinite(value)&&value>=1&&value<=9600){if(resample&&(unit==CanvasUnit::Inches||unit==CanvasUnit::Centimeters)){width*=value/lastResolution;height*=value/lastResolution;}lastResolution=value;}resolution=value;
    }
    void setDimension(double value,bool x){
        if(!std::isfinite(value)||value<=0)throw std::runtime_error("Enter a positive finite dimension.");
        if((unit==CanvasUnit::Inches||unit==CanvasUnit::Centimeters)&&(!std::isfinite(resolution)||resolution<=0))throw std::runtime_error("Invalid image size or resolution.");
        if(!resample){setResolution((x?width:height)/value*(unit==CanvasUnit::Centimeters?2.54:1));return;}
        double pixels=value;switch(unit){case CanvasUnit::Percent:pixels=value/100*(x?originalWidth:originalHeight);break;case CanvasUnit::Inches:pixels=value*resolution;break;case CanvasUnit::Centimeters:pixels=value/2.54*resolution;break;default:break;}
        double other=locked?pixels*(x?height/width:width/height):(x?height:width);if(!std::isfinite(pixels)||pixels<=0||!std::isfinite(other)||other<=0)throw std::runtime_error("Enter a positive finite dimension.");
        if(x){height=other;width=pixels;}else{width=other;height=pixels;}
    }
    void setResample(bool enabled){resample=enabled;if(!enabled){width=originalWidth;height=originalHeight;locked=true;if(unit==CanvasUnit::Pixels||unit==CanvasUnit::Percent)unit=CanvasUnit::Inches;}}
    bool valid()const {CanvasSizeDraft d(originalWidth,originalHeight,resolution);d.width=width;d.height=height;return std::isfinite(resolution)&&resolution>=1&&resolution<=9600&&d.valid();}
};
inline void imageOperationCancelled(const std::atomic<bool>* cancelled){if(cancelled&&cancelled->load())throw std::runtime_error("Image operation canceled.");}
namespace resizepixels {
constexpr double pi=3.14159265358979323846;
inline double lanczos(double x){x=std::abs(x);if(x<1e-12)return 1;if(x>=3)return 0;return std::sin(pi*x)*std::sin(pi*x/3)/(pi*pi*x*x/3);}
inline uint8_t byte(double n){if(!std::isfinite(n))return uint8_t(std::clamp(std::lround(n),0L,255L));if(n<=0)return 0;if(n>=255)return 255;int whole=int(n);return uint8_t(whole+(n-whole>=.5));}
inline Pixel pixel(const double* c){Pixel p;p.a=byte(c[3]);for(int i=0;i<3;++i)(&p.b)[i]=std::min(p.a,byte(c[i]));return p;}
// DownsampleCache.swift's bounded chain of exact 2x halvings, with a
// CPU Lanczos-3 substitute for Accelerate/vImage. Odd color edges are transparent.
inline const std::array<double,13>& halfWeights(){static const auto weights=[] {std::array<double,13> out{};for(int j=0;j<13;++j)out[size_t(j)]=lanczos((j-6.5)/2);return out;}();return weights;}
inline Image halve(const Image& source,const std::atomic<bool>* cancel){
    Image horizontal((source.width+1)/2,source.height),out(horizontal.width,(source.height+1)/2);
    for(int y=0;y<source.height;++y){imageOperationCancelled(cancel);for(int x=0;x<horizontal.width;++x){double c[4]={},sum=0,center=x*2+.5;int first=int(std::floor(center-6));for(int i=first;i<=first+12;++i){double weight=halfWeights()[size_t(i-first)];sum+=weight;if(i>=0&&i<source.width){auto p=source.at(i,y);for(int k=0;k<4;++k)c[k]+=(&p.b)[k]*weight;}}for(auto& channel:c)channel/=sum;horizontal.at(x,y)=pixel(c);}}
    for(int y=0;y<out.height;++y){imageOperationCancelled(cancel);for(int x=0;x<out.width;++x){double c[4]={},sum=0,center=y*2+.5;int first=int(std::floor(center-6));for(int i=first;i<=first+12;++i){double weight=halfWeights()[size_t(i-first)];sum+=weight;if(i>=0&&i<source.height){auto p=horizontal.at(x,i);for(int k=0;k<4;++k)c[k]+=(&p.b)[k]*weight;}}for(auto& channel:c)channel/=sum;out.at(x,y)=pixel(c);}}return out;
}
inline double cubic(double x){x=std::abs(x);if(x<1)return 1.5*x*x*x-2.5*x*x+1;if(x<2)return -.5*x*x*x+2.5*x*x-4*x+2;return 0;}
template<class Fetch>inline double sampleChannel(double x,double y,int w,int h,ResizeSampling mode,Fetch fetch){
    if(mode==ResizeSampling::Nearest)return fetch(std::clamp(int(x),0,w-1),std::clamp(int(y),0,h-1));
    x-=.5;y-=.5;int ix=int(std::floor(x)),iy=int(std::floor(y));double fx=x-ix,fy=y-iy;
    if(mode==ResizeSampling::Smooth)return fetch(std::clamp(ix,0,w-1),std::clamp(iy,0,h-1))*(1-fx)*(1-fy)+fetch(std::clamp(ix+1,0,w-1),std::clamp(iy,0,h-1))*fx*(1-fy)+fetch(std::clamp(ix,0,w-1),std::clamp(iy+1,0,h-1))*(1-fx)*fy+fetch(std::clamp(ix+1,0,w-1),std::clamp(iy+1,0,h-1))*fx*fy;
    double value=0;for(int j=-1;j<=2;++j)for(int i=-1;i<=2;++i)value+=fetch(std::clamp(ix+i,0,w-1),std::clamp(iy+j,0,h-1))*cubic(i-fx)*cubic(j-fy);return value;
}
struct Map {
    double x,y,width,height,c,s;bool flipX,flipY;
    Map(const Placement& p):x(p.x+p.width/2),y(p.y+p.height/2),width(p.width),height(p.height),c(std::cos(p.rotation*pi/180)),s(std::sin(p.rotation*pi/180)),flipX(p.flipX),flipY(p.flipY){}
    bool unit(double px,double py,double& u,double& v)const {double dx=px-x,dy=py-y;u=(c*dx+s*dy)/width+.5;v=(-s*dx+c*dy)/height+.5;if(flipX)u=1-u;if(flipY)v=1-v;return u>=0&&u<1&&v>=0&&v<1;}
};
inline Placement bounds(const Placement& p,double sx,double sy){
    Map map(p);double left=1e30,top=1e30,right=-1e30,bottom=-1e30;
    for(double u:{-.5,.5})for(double v:{-.5,.5}){double x=(map.x+u*p.width*map.c-v*p.height*map.s)*sx,y=(map.y+u*p.width*map.s+v*p.height*map.c)*sy;left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);}
    // Avoid numeric cos(90deg) noise introducing a spurious pixel border.
    auto snap=[](double n){auto rounded=std::round(n);return std::abs(n-rounded)<1e-9?rounded:n;};
    left=std::floor(snap(left));top=std::floor(snap(top));right=std::ceil(snap(right));bottom=std::ceil(snap(bottom));Placement out{left,top,right-left,bottom-top};validatePlacement(out);return out;
}
}
inline bool resizeImage(Document& doc,const ImageSizeOptions& options,const std::atomic<bool>* cancel=nullptr){
    imageOperationCancelled(cancel);validate(doc);checkSize(options.width,options.height);
    if(!std::isfinite(options.resolution)||options.resolution<1||options.resolution>9600||int(options.sampling)<0||int(options.sampling)>2)throw std::runtime_error("Invalid image size or resolution.");
    if(options.width==doc.width&&options.height==doc.height){if(options.resolution==doc.resolution)return false;doc.resolution=options.resolution;doc.pixelSelection.reset();return true;}
    double sx=double(options.width)/doc.width,sy=double(options.height)/doc.height;
    Document next=doc;next.pixelSelection.reset();next.width=options.width;next.height=options.height;next.resolution=options.resolution;
    for(auto& g:next.guides)g.position*=g.axis==GuideAxis::Vertical?sx:sy;
    Layer oldBox,newBox;oldBox.width=doc.width;oldBox.height=doc.height;newBox.width=options.width;newBox.height=options.height;
    uint64_t budget=0;
    // Validate every destination and total retained/resampled pixels before allocating.
    for(size_t i=0;i<doc.layers.size();++i){const auto& old=doc.layers[i];auto& l=next.layers[i];auto p=resizepixels::bounds(old,sx,sy);p.sampling=LayerSampling(options.sampling);static_cast<Placement&>(l)=p;
        if(old.maskPlacement){Layer placed;static_cast<Placement&>(placed)=*old.maskPlacement;l.maskPlacement=static_cast<Placement>(followingTransform(placed,oldBox,newBox));validatePlacement(*l.maskPlacement);}
        bool newMask=old.mask&&!old.maskPlacement&&(old.mask->width!=1||old.mask->height!=1);
        if(old.image||newMask)checkSize(int(p.width),int(p.height));uint64_t count=uint64_t(p.width)*uint64_t(p.height);
        if(old.image)budget+=count;if(old.mask)budget+=newMask?count:old.mask->pixels.size();if(budget>MaxSourcePixels)throw std::runtime_error("Resized layers exceed the document image budget.");
    }
    for(size_t i=0;i<doc.layers.size();++i){imageOperationCancelled(cancel);const auto& old=doc.layers[i];auto& l=next.layers[i];resizepixels::Map map(old);
        if(old.image){const Image* source=old.image.get();std::optional<Image> reduced;int level=0;double factor=old.width*sx/source->width;
            int wanted=options.sampling==ResizeSampling::Nearest||factor>=.5?0:std::min(6,int(std::floor(std::log2(1/factor))));
            while(level<wanted&&(source->width>1||source->height>1)){auto half=resizepixels::halve(*source,cancel);reduced=std::move(half);source=&*reduced;++level;}
            auto mode=options.sampling;if(mode!=ResizeSampling::Nearest&&factor*double(1<<level)<=1)mode=ResizeSampling::Smooth;
            auto image=std::make_shared<Image>(int(l.width),int(l.height));
            for(int y=0;y<image->height;++y){imageOperationCancelled(cancel);for(int x=0;x<image->width;++x){double u,v;if(!map.unit((l.x+x+.5)/sx,(l.y+y+.5)/sy,u,v))continue;double px=u*old.image->width/(1<<level),py=v*old.image->height/(1<<level),c[4];for(int k=0;k<4;++k)c[k]=resizepixels::sampleChannel(px,py,source->width,source->height,mode,[&](int a,int b){return double((&source->at(a,b).b)[k]);});image->at(x,y)=resizepixels::pixel(c);}}l.image=std::move(image);
        }
        if(old.mask&&!old.maskPlacement&&(old.mask->width!=1||old.mask->height!=1)){auto mask=std::make_shared<GrayImage>(int(l.width),int(l.height),uint8_t(0));
            for(int y=0;y<mask->height;++y){imageOperationCancelled(cancel);for(int x=0;x<mask->width;++x){double u,v;if(!map.unit((l.x+x+.5)/sx,(l.y+y+.5)/sy,u,v))continue;mask->at(x,y)=resizepixels::byte(resizepixels::sampleChannel(u*old.mask->width,v*old.mask->height,old.mask->width,old.mask->height,options.sampling,[&](int a,int b){return double(old.mask->at(a,b));}));}}l.mask=std::move(mask);
        }
    }
    imageOperationCancelled(cancel);validate(next);doc=std::move(next);return true;
}
enum class TrimBasedOn {Transparent,TopLeft,BottomRight};
struct TrimOptions {TrimBasedOn basedOn=TrimBasedOn::Transparent;bool top=true,bottom=true,left=true,right=true;uint8_t tolerance=0;bool any()const{return top||bottom||left||right;}};
inline std::optional<PixelRect> calculateTrimRect(const Image& image,const TrimOptions& options,const std::atomic<bool>* cancel=nullptr){
    if(!options.any()||image.width<1||image.height<1)return {};
    if(int(options.basedOn)<0||int(options.basedOn)>2)throw std::runtime_error("Invalid trim basis.");
    Pixel target=options.basedOn==TrimBasedOn::BottomRight?image.at(image.width-1,image.height-1):image.at(0,0);
    PixelRect content{image.width,image.height,0,0};for(int y=0;y<image.height;++y){imageOperationCancelled(cancel);for(int x=0;x<image.width;++x){const auto& p=image.at(x,y);bool matches=p.a==0;
        if(options.basedOn!=TrimBasedOn::Transparent){matches=true;for(int k=0;k<4;++k)matches&=std::abs(int((&p.b)[k])-int((&target.b)[k]))<=options.tolerance;}
        if(!matches){content.left=std::min(content.left,x);content.top=std::min(content.top,y);content.right=std::max(content.right,x+1);content.bottom=y+1;}}}
    if(content.empty())return {};return PixelRect{options.left?content.left:0,options.top?content.top:0,options.right?content.right:image.width,options.bottom?content.bottom:image.height};
}
inline bool trimImage(Document& doc,const TrimOptions& options,const std::atomic<bool>* cancel=nullptr){
    imageOperationCancelled(cancel);validate(doc);auto rect=calculateTrimRect(composite(doc),options,cancel);if(!rect)return false;
    imageOperationCancelled(cancel);CanvasSizeOptions canvas{rect->right-rect->left,rect->bottom-rect->top};canvas.contentOffset=CanvasOffset{double(-rect->left),double(-rect->top)};return resizeCanvas(doc,canvas);
}
}
