#pragma once
#include "core.h"

namespace comp {
// Windows raster adaptation of MIT Compositor UI/CanvasThumbnail.swift.
// Both pictures use document coordinates and clip at the canvas boundary.
namespace canvasthumb {
struct Frame { double left,top,width,height; };
inline Frame frame(int canvasWidth,int canvasHeight,int width,int height){
    const double scale=std::min(double(width)/canvasWidth,double(height)/canvasHeight);
    const double w=canvasWidth*scale,h=canvasHeight*scale;
    return {(width-w)/2,(height-h)/2,w,h};
}
inline bool unit(const Placement& p,double x,double y,double& u,double& v){
    const double angle=p.rotation*3.141592653589793/180,c=std::cos(angle),s=std::sin(angle);
    const double dx=x-p.x-p.width/2,dy=y-p.y-p.height/2;
    u=(c*dx+s*dy)/p.width+.5;v=(-s*dx+c*dy)/p.height+.5;
    if(p.flipX)u=1-u;if(p.flipY)v=1-v;
    return u>=0&&u<1&&v>=0&&v<1;
}
inline Image layer(const Layer& layer,int canvasWidth,int canvasHeight,int width=56,int height=44){
    Image result(width,height);const auto f=frame(canvasWidth,canvasHeight,width,height);
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){
        unsigned b=0,g=0,r=0;
        for(int sy=0;sy<2;++sy)for(int sx=0;sx<2;++sx){
            double px=x+(sx+.5)/2,py=y+(sy+.5)/2;Pixel out=solid(50,50,50);
            if(px>=f.left&&px<f.left+f.width&&py>=f.top&&py<f.top+f.height){
                auto checker=((int((px-f.left)/5)+int((py-f.top)/5))%2)?82:56;
                out=solid(uint8_t(checker),uint8_t(checker),uint8_t(checker));
                double u,v;if(layer.image&&unit(layer,(px-f.left)*canvasWidth/f.width,(py-f.top)*canvasHeight/f.height,u,v))
                    out=over(out,layer.image->at(std::min(layer.image->width-1,int(u*layer.image->width)),std::min(layer.image->height-1,int(v*layer.image->height))),1,Blend::Normal);
            }
            b+=out.b;g+=out.g;r+=out.r;
        }
        result.at(x,y)=solid(uint8_t((r+2)/4),uint8_t((g+2)/4),uint8_t((b+2)/4));
    }
    return result;
}
inline Image mask(const Layer& layer,int canvasWidth,int canvasHeight,int width=32,int height=40){
    Image result(width,height);const auto f=frame(canvasWidth,canvasHeight,width,height);
    const auto placement=maskTransform(layer);const int background=layer.mask?maskBackground(*layer.mask):255;
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){
        unsigned sum=0;
        for(int sy=0;sy<2;++sy)for(int sx=0;sx<2;++sx){
            double px=x+(sx+.5)/2,py=y+(sy+.5)/2;int value=50;
            if(px>=f.left&&px<f.left+f.width&&py>=f.top&&py<f.top+f.height){
                value=background;double u,v;
                if(layer.mask&&unit(placement,(px-f.left)*canvasWidth/f.width,(py-f.top)*canvasHeight/f.height,u,v))
                    value=layer.mask->at(std::min(layer.mask->width-1,int(u*layer.mask->width)),std::min(layer.mask->height-1,int(v*layer.mask->height)));
            }
            sum+=value;
        }
        auto v=uint8_t((sum+2)/4);result.at(x,y)=solid(v,v,v);
    }
    return result;
}
}
}
