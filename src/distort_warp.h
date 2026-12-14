#pragma once
#include "floating_transform.h"
#include "layer_groups.h"
#include "camera_raw_rows.h"
#include <array>
extern "C" {
#include "../vendor/BrushPixels.h"
}
// MIT, translated from Compositor Document/Distort.swift. Apple raster APIs
// are replaced by bounded, cancellable premultiplied CPU sampling.
namespace comp {
struct TransformPoint {
    double x=0,y=0;
    bool operator==(const TransformPoint& p)const{return x==p.x&&y==p.y;}
};
using DistortQuad=std::array<TransformPoint,4>;
namespace distort {
inline Placement following(const Placement& p,const Placement& oldBox,const Placement& newBox){Layer value,a,b;static_cast<Placement&>(value)=p;static_cast<Placement&>(a)=oldBox;static_cast<Placement&>(b)=newBox;return followingTransform(value,a,b);}
inline double area(TransformPoint a,TransformPoint b,TransformPoint c){return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);}
inline bool usable(const DistortQuad& q){for(auto p:q)if(!std::isfinite(p.x)||!std::isfinite(p.y)||std::abs(p.x)>1000000||std::abs(p.y)>1000000)return false;return std::abs(area(q[0],q[1],q[2]))>.01&&std::abs(area(q[0],q[2],q[3]))>.01;}
inline bool convex(const DistortQuad& q){if(!usable(q))return false;double sign=0;for(int i=0;i<4;++i){double a=area(q[i],q[(i+1)%4],q[(i+2)%4]);if(std::abs(a)<=.01||sign&&((a<0)!=(sign<0)))return false;sign=a;}return true;}
struct Homography {
    std::array<double,9> m{{1,0,0,0,1,0,0,0,1}};
    TransformPoint point(TransformPoint p)const{double d=m[6]*p.x+m[7]*p.y+m[8];if(std::abs(d)<1e-12)return {NAN,NAN};return {(m[0]*p.x+m[1]*p.y+m[2])/d,(m[3]*p.x+m[4]*p.y+m[5])/d};}
    Homography inverse()const{
        auto a=m;Homography out;out.m={{a[4]*a[8]-a[5]*a[7],a[2]*a[7]-a[1]*a[8],a[1]*a[5]-a[2]*a[4],a[5]*a[6]-a[3]*a[8],a[0]*a[8]-a[2]*a[6],a[2]*a[3]-a[0]*a[5],a[3]*a[7]-a[4]*a[6],a[1]*a[6]-a[0]*a[7],a[0]*a[4]-a[1]*a[3]}};
        double det=a[0]*out.m[0]+a[1]*out.m[3]+a[2]*out.m[6];if(!std::isfinite(det)||std::abs(det)<1e-12)throw std::runtime_error("Invalid distortion perspective.");for(auto& v:out.m)v/=det;return out;
    }
};
inline Homography homography(const DistortQuad& c){
    double sx=c[0].x-c[1].x+c[2].x-c[3].x,sy=c[0].y-c[1].y+c[2].y-c[3].y,g=0,h=0;
    if(std::abs(sx)>1e-9||std::abs(sy)>1e-9){double dx1=c[1].x-c[2].x,dx2=c[3].x-c[2].x,dy1=c[1].y-c[2].y,dy2=c[3].y-c[2].y,d=dx1*dy2-dx2*dy1;if(std::abs(d)>1e-12){g=(sx*dy2-dx2*sy)/d;h=(dx1*sy-sx*dy1)/d;}}
    return {{{c[1].x-c[0].x+g*c[1].x,c[3].x-c[0].x+h*c[3].x,c[0].x,c[1].y-c[0].y+g*c[1].y,c[3].y-c[0].y+h*c[3].y,c[0].y,g,h,1}}};
}
inline DistortQuad corners(const Placement& p){
    DistortQuad q{{{0,0},{1,0},{1,1},{0,1}}};double a=p.rotation*3.141592653589793/180,c=std::cos(a),s=std::sin(a);
    for(auto& v:q){double x=(v.x-.5)*p.width,y=(v.y-.5)*p.height;v={p.x+p.width/2+x*c-y*s,p.y+p.height/2+x*s+y*c};}return q;
}
inline DistortQuad carried(const Placement& placement,const Placement& original,const DistortQuad& q){
    resizepixels::Map unit(original);auto map=homography(q);auto result=corners(placement);for(auto& p:result){double u,v;unit.unit(p.x,p.y,u,v);if(original.flipX)u=1-u;if(original.flipY)v=1-v;p=map.point({u,v});}return result;
}
inline DistortQuad moved(const DistortQuad& original,int handle,bool body,TransformPoint start,TransformPoint point,bool shift){
    auto q=original;double dx=point.x-start.x,dy=point.y-start.y;if(shift){if(std::abs(dx)>=std::abs(dy))dy=0;else dx=0;}
    for(int i=0;i<4;++i)if(body||i==handle/2||handle%2&&i==(handle/2+1)%4){q[i].x+=dx;q[i].y+=dy;}return q;
}
inline PixelRect bounds(const DistortQuad& q){
    if(!usable(q))throw std::runtime_error("Invalid distortion corners.");double l=q[0].x,t=q[0].y,r=l,b=t;for(auto p:q){l=std::min(l,p.x);r=std::max(r,p.x);t=std::min(t,p.y);b=std::max(b,p.y);}
    PixelRect box{int(std::floor(l)),int(std::floor(t)),int(std::ceil(r)),int(std::ceil(b))};checkSize(box.right-box.left,box.bottom-box.top);return box;
}
struct Raster {std::shared_ptr<Image> image;Placement placement;PixelRect crop;};
inline Pixel sourcePixel(const Image& image,TransformPoint uv,bool nearest){
    if(!std::isfinite(uv.x)||!std::isfinite(uv.y)||uv.x<0||uv.y<0||uv.x>=1||uv.y>=1)return {};
    if(nearest)return image.at(int(uv.x*image.width),int(uv.y*image.height));
    double x=uv.x*image.width-.5,y=uv.y*image.height-.5;int ix=int(std::floor(x)),iy=int(std::floor(y));double fx=x-ix,fy=y-iy;Pixel result{};
    auto a=image.at(std::clamp(ix,0,image.width-1),std::clamp(iy,0,image.height-1)),b=image.at(std::clamp(ix+1,0,image.width-1),std::clamp(iy,0,image.height-1)),c=image.at(std::clamp(ix,0,image.width-1),std::clamp(iy+1,0,image.height-1)),d=image.at(std::clamp(ix+1,0,image.width-1),std::clamp(iy+1,0,image.height-1));
    for(int k=0;k<4;++k){double value=((&a.b)[k]*(1-fx)+(&b.b)[k]*fx)*(1-fy)+((&c.b)[k]*(1-fx)+(&d.b)[k]*fx)*fy;int whole=int(value);(&result.b)[k]=uint8_t(whole+(value-whole>=.5));}return result;
}
inline bool barycentric(TransformPoint p,TransformPoint a,TransformPoint b,TransformPoint c,double& u,double& v){
    double d=area(a,b,c);if(std::abs(d)<1e-12)return false;u=area(a,p,c)/d;v=area(a,b,p)/d;return u>=-1e-10&&v>=-1e-10&&u+v<=1+1e-10;
}
inline bool contains(const DistortQuad& q,TransformPoint p){
    int winding=0;for(int i=0;i<4;++i){auto a=q[i],b=q[(i+1)%4];if(a.y<=p.y){if(b.y>p.y&&area(a,b,p)>0)++winding;}else if(b.y<=p.y&&area(a,b,p)<0)--winding;}return winding!=0;
}
inline Raster warp(const std::shared_ptr<Image>& source,const Placement& original,const DistortQuad& shape,int limit=0,const std::atomic<bool>* cancel=nullptr,bool mask=false,uint8_t background=0){
    imageOperationCancelled(cancel);auto box=bounds(shape);int fullW=box.right-box.left,fullH=box.bottom-box.top;double factor=limit>0?std::min(1.,double(limit)/std::max(fullW,fullH)):1.;
    int w=std::max(1,int(std::ceil(fullW*factor))),h=std::max(1,int(std::ceil(fullH*factor)));Placement placed;placed.x=box.left;placed.y=box.top;placed.width=fullW;placed.height=fullH;placed.sampling=original.sampling;
    DistortQuad target;constexpr int order[2][2]={{0,1},{3,2}};int index=0;for(auto uv:DistortQuad{{{0,0},{1,0},{1,1},{0,1}}}){int x=int(uv.x),y=int(uv.y);target[size_t(index++)]=shape[size_t(order[original.flipY?1-y:y][original.flipX?1-x:x])];}
    auto out=std::make_shared<Image>(w,h);bool perspective=convex(target);Homography inverse;if(perspective)inverse=homography(target).inverse();
    double stepX=double(fullW)/w,stepY=double(fullH)/h;std::array<TransformPoint,4> normals{};for(int i=0;i<4;++i){auto a=target[i],b=target[(i+1)%4];double length=std::hypot(b.x-a.x,b.y-a.y);if(length)normals[i]={(b.y-a.y)/length,(a.x-b.x)/length};}
    const DistortQuad unit{{{0,0},{1,0},{1,1},{0,1}}};
    cameraRawRows(w,h,0,[&](int first,int last){for(int y=first;y<last;++y){imageOperationCancelled(cancel);for(int x=0;x<w;++x){TransformPoint p{box.left+(x+.5)*fullW/w,box.top+(y+.5)*fullH/h};Pixel pixel{};bool covered=false;
        if(perspective){auto uv=inverse.point(p);covered=std::isfinite(uv.x)&&std::isfinite(uv.y)&&uv.x>=0&&uv.x<1&&uv.y>=0&&uv.y<1;if(covered)pixel=sourcePixel(*source,uv,false);
            bool edge=false;for(int i=0;i<4;++i)if(std::abs((p.x-target[i].x)*normals[i].x+(p.y-target[i].y)*normals[i].y)<(stepX+stepY)*.5){edge=true;break;}
            if(edge){bool inside=true;for(double dy:{-.5,.5})for(double dx:{-.5,.5}){auto at=inverse.point({p.x+dx*stepX,p.y+dy*stepY});inside&=std::isfinite(at.x)&&std::isfinite(at.y)&&at.x>=-1e-10&&at.x<=1+1e-10&&at.y>=-1e-10&&at.y<=1+1e-10;}
                if(!inside){unsigned sum[4]{};for(int sy=0;sy<4;++sy)for(int sx=0;sx<4;++sx){auto at=inverse.point({p.x+((sx+.5)/4-.5)*stepX,p.y+((sy+.5)/4-.5)*stepY});auto value=sourcePixel(*source,at,false);for(int k=0;k<4;++k)sum[k]+=(&value.b)[k];}for(int k=0;k<4;++k)(&pixel.b)[k]=uint8_t((sum[k]+8)/16);covered|=pixel.a>0;}
            }
        }
        else for(int half=0;half<2;++half){int b=half?2:1,c=half?3:2;double u,v;if(!barycentric(p,target[0],target[b],target[c],u,v))continue;if(half&&covered&&std::abs(v)<1e-10)continue;TransformPoint uv{unit[0].x*(1-u-v)+unit[b].x*u+unit[c].x*v,unit[0].y*(1-u-v)+unit[b].y*u+unit[c].y*v};auto value=sourcePixel(*source,uv,true);pixel=mask?value:over(pixel,value,1,Blend::Normal);covered=true;}
        if(mask){if(!perspective&&background>0&&!contains(shape,p))pixel={};uint8_t gray=uint8_t(std::min(255,int(pixel.r)+(int(background)*(255-pixel.a)+127)/255));pixel=solid(gray,gray,gray);}out->at(x,y)=pixel;
    }}});return {std::move(out),placed,{0,0,w,h}};
}
inline Raster trimmed(Raster raster,const std::atomic<bool>* cancel=nullptr){
    imageOperationCancelled(cancel);auto& image=*raster.image;size_t edges[4]{};brush_alpha_bounds(reinterpret_cast<const uint8_t*>(image.pixels.data()),size_t(image.width),size_t(image.height),size_t(image.width)*4,edges);
    PixelRect crop{int(edges[0]),int(edges[1]),int(edges[2]),int(edges[3])};if(crop.empty()||crop.left==0&&crop.top==0&&crop.right==image.width&&crop.bottom==image.height)return raster;
    auto out=std::make_shared<Image>(crop.right-crop.left,crop.bottom-crop.top);for(int y=0;y<out->height;++y){imageOperationCancelled(cancel);std::copy_n(image.pixels.begin()+size_t(y+crop.top)*image.width+crop.left,out->width,out->pixels.begin()+size_t(y)*out->width);}
    double sx=raster.placement.width/image.width,sy=raster.placement.height/image.height;raster.placement.x+=crop.left*sx;raster.placement.y+=crop.top*sy;raster.placement.width=out->width*sx;raster.placement.height=out->height*sy;raster.image=std::move(out);raster.crop=crop;return raster;
}
struct MaskRaster {std::shared_ptr<GrayImage> image;Placement placement;};
inline MaskRaster warpMask(const std::shared_ptr<GrayImage>& source,const Placement& original,const DistortQuad& q,uint8_t background,int limit=0,const std::atomic<bool>* cancel=nullptr){
    auto box=bounds(q);Placement placed;placed.x=box.left;placed.y=box.top;placed.width=box.right-box.left;placed.height=box.bottom-box.top;placed.sampling=original.sampling;if(source->width==1&&source->height==1)return {source,placed};
    auto rgba=std::make_shared<Image>(source->width,source->height);for(size_t i=0;i<rgba->pixels.size();++i){if((i&16383)==0)imageOperationCancelled(cancel);auto c=source->pixels[i];rgba->pixels[i]=solid(c,c,c);}
    auto result=warp(rgba,original,q,limit,cancel,true,background);auto gray=std::make_shared<GrayImage>(result.image->width,result.image->height);for(size_t i=0;i<gray->pixels.size();++i){if((i&16383)==0)imageOperationCancelled(cancel);gray->pixels[i]=result.image->pixels[i].r;}return {gray,result.placement};
}
inline Layer layer(const Layer& source,const Placement& transform,const DistortQuad& q,int limit=0,const std::atomic<bool>* cancel=nullptr){
    if(!source.image||source.adjustment||source.isGroup)throw std::runtime_error("Unsupported distortion target.");Layer result=source;auto warped=warp(source.image,transform,q,limit,cancel);if(limit<=0)warped=trimmed(std::move(warped),cancel);
    if(source.mask){
        if(source.maskLinked&&!source.maskPlacement){auto mask=warpMask(source.mask,transform,q,0,limit,cancel);if(mask.image!=source.mask&&limit<=0){auto crop=warped.crop;auto trimmedMask=std::make_shared<GrayImage>(crop.right-crop.left,crop.bottom-crop.top);for(int y=0;y<trimmedMask->height;++y){imageOperationCancelled(cancel);std::copy_n(mask.image->pixels.begin()+size_t(y+crop.top)*mask.image->width+crop.left,trimmedMask->width,trimmedMask->pixels.begin()+size_t(y)*trimmedMask->width);}mask.image=std::move(trimmedMask);}result.mask=std::move(mask.image);result.maskPlacement.reset();}
        else if(source.maskLinked&&source.maskPlacement){auto moved=following(*source.maskPlacement,source,transform);auto mq=carried(moved,transform,q);if(convex(mq)){auto mask=warpMask(source.mask,moved,mq,maskBackground(*source.mask),limit,cancel);result.mask=std::move(mask.image);result.maskPlacement=mask.placement;}else result.maskPlacement=source.maskPlacement;}
        else result.maskPlacement=source.maskPlacement?source.maskPlacement:std::optional<Placement>(source);
    }
    result.image=std::move(warped.image);static_cast<Placement&>(result)=warped.placement;result.shape.reset();return result;
}
}
}
