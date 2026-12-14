#pragma once
#include "canvas_ops.h"
// Translated from Compositor Document/Crop.swift and the upright resize branch
// of Document/LayerTransform.swift. Copyright 2026 Wonder Assembly LLC, MIT.
namespace comp {
struct CropPoint {double x=0,y=0;};
struct CropRect {
    double x=0,y=0,width=1,height=1;
    double right()const{return x+width;} double bottom()const{return y+height;}
    bool contains(CropPoint p)const{return p.x>=x&&p.x<=right()&&p.y>=y&&p.y<=bottom();}
    bool operator==(const CropRect& r)const{return x==r.x&&y==r.y&&width==r.width&&height==r.height;}
};
inline constexpr CropPoint CropHandles[]={{0,0},{.5,0},{1,0},{1,.5},{1,1},{.5,1},{0,1},{0,.5}};
inline CropRect snapCrop(CropRect r){
    if(r.width<0){r.x+=r.width;r.width=-r.width;}if(r.height<0){r.y+=r.height;r.height=-r.height;}
    double x=std::round(r.x),y=std::round(r.y);return {x,y,std::max(1.,std::round(r.right())-x),std::max(1.,std::round(r.bottom())-y)};
}
inline bool validCrop(CropRect r){return std::isfinite(r.x)&&std::isfinite(r.y)&&std::isfinite(r.width)&&std::isfinite(r.height)&&
    std::abs(r.x)<=1000000&&std::abs(r.y)<=1000000&&r.width>=1&&r.height>=1&&r.width<=MaxSide&&r.height<=MaxSide&&r.width*r.height<=double(MaxPixels);}
inline std::optional<double> cropRatio(int choice,int width,int height){
    switch(choice){case 1:return double(width)/height;case 2:return 1.;case 3:return 4./3;case 4:return 3./4;case 5:return 16./9;case 6:return 9./16;default:return {};}
}
struct CropDrag {
    CropPoint start;CropRect original;int mode=-2; // -2 create, -1 move, 0..7 resize
    CropRect updated(CropPoint point,std::optional<double> ratio={},bool symmetric=false)const {
        double dx=point.x-start.x,dy=point.y-start.y;
        if(mode==-1)return snapCrop({original.x+dx,original.y+dy,original.width,original.height});
        if(mode==-2){
            if(ratio){if(std::abs(dx)>std::abs(dy)* *ratio)dy=(dy<0?-1:1)*std::abs(dx)/ *ratio;else dx=(dx<0?-1:1)*std::abs(dy)* *ratio;}
            if(symmetric)return snapCrop({start.x-std::abs(dx),start.y-std::abs(dy),2*std::abs(dx),2*std::abs(dy)});
            return snapCrop({std::min(start.x,start.x+dx),std::min(start.y,start.y+dy),std::abs(dx),std::abs(dy)});
        }
        if(mode<0||mode>7)return original;
        auto h=CropHandles[mode];CropPoint a{symmetric?.5:1-h.x,symmetric?.5:1-h.y};
        double ax=original.x+a.x*original.width,ay=original.y+a.y*original.height,span=symmetric?2:1;
        double lx=(original.x+h.x*original.width+dx-ax)*span,ly=(original.y+h.y*original.height+dy-ay)*span,sx=h.x*2-1,sy=h.y*2-1;
        double rw=sx==0?original.width:lx*sx,rh=sy==0?original.height:ly*sy,w=std::max(1.,std::abs(rw)),ht=std::max(1.,std::abs(rh));
        if(ratio){double f=sx==0?ht/original.height:sy==0?w/original.width:std::max(1/std::min(original.width,original.height),
            (lx*sx*original.width+ly*sy*original.height)/(original.width*original.width+original.height*original.height));w=original.width*f;ht=original.height*f;}
        return snapCrop({ax+(.5-a.x)*w*(rw<0?-1:1)-w/2,ay+(.5-a.y)*ht*(rh<0?-1:1)-ht/2,w,ht});
    }
};
struct CropSnap {
    std::vector<double> xs,ys;double tolerance=0;
    std::optional<double> nearest(double value,const std::vector<double>& targets)const{
        std::optional<double> best;for(double t:targets)if(std::abs(t-value)<=tolerance&&(!best||std::abs(*best-value)>std::abs(t-value)))best=t;return best;
    }
    CropRect apply(CropRect r,const CropDrag& d,CropPoint p,std::optional<double> ratio={},bool symmetric=false)const {
        if(tolerance<=0)return r;
        if(d.mode==-1){auto shift=[&](double lo,double hi,const std::vector<double>& ts){std::optional<double> best;for(double e:{lo,hi})if(auto n=nearest(e,ts))if(!best||std::abs(*n-e)<std::abs(*best))best=*n-e;return best.value_or(0);};return {r.x+shift(r.x,r.right(),xs),r.y+shift(r.y,r.bottom(),ys),r.width,r.height};}
        if(ratio)return r;bool horizontal=d.mode==-2||(d.mode>=0&&CropHandles[d.mode].x!=.5),vertical=d.mode==-2||(d.mode>=0&&CropHandles[d.mode].y!=.5);
        if(horizontal){if(std::abs(p.x-r.x)<=std::abs(p.x-r.right())){if(auto n=nearest(r.x,xs))if(*n<r.right()){r.width=r.right()-*n;r.x=*n;}}else if(auto n=nearest(r.right(),xs))if(*n>r.x)r.width=*n-r.x;}
        if(vertical){if(std::abs(p.y-r.y)<=std::abs(p.y-r.bottom())){if(auto n=nearest(r.y,ys))if(*n<r.bottom()){r.height=r.bottom()-*n;r.y=*n;}}else if(auto n=nearest(r.bottom(),ys))if(*n>r.y)r.height=*n-r.y;}
        if(symmetric){double cx=d.mode==-2?d.start.x:d.original.x+d.original.width/2,cy=d.mode==-2?d.start.y:d.original.y+d.original.height/2;
            if(horizontal){double half=p.x>=cx?r.right()-cx:cx-r.x;if(half>=.5){r.x=cx-half;r.width=half*2;}}
            if(vertical){double half=p.y>=cy?r.bottom()-cy:cy-r.y;if(half>=.5){r.y=cy-half;r.height=half*2;}}}
        return r;
    }
};
inline bool cropCanvas(Document& doc,CropRect rect){
    if(!validCrop(rect))throw std::runtime_error("Invalid crop bounds.");rect=snapCrop(rect);
    if(!validCrop(rect))throw std::runtime_error("Invalid crop bounds.");
    return resizeCanvas(doc,{int(rect.width),int(rect.height),4,{},CanvasOffset{-rect.x,-rect.y}});
}
}
