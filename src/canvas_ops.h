#pragma once
#include "core.h"
namespace comp {
// MIT Compositor: CanvasSize.swift, CanvasResizer.swift, CanvasRotation.swift,
// LayerFlip.swift. These edit placements, never resample the source pixels.
enum class CanvasUnit {Pixels,Percent,Inches,Centimeters};
struct CanvasSizeDraft {
    int originalWidth,originalHeight;double resolution,width,height;
    bool relative=false,locked=false;CanvasUnit unit=CanvasUnit::Pixels;
    CanvasSizeDraft(int w,int h,double ppi):originalWidth(w),originalHeight(h),resolution(ppi),width(w),height(h){}
    double displayed(bool widthAxis)const {
        double original=widthAxis?originalWidth:originalHeight;
        double pixels=(widthAxis?width:height)-(relative?original:0);
        switch(unit){case CanvasUnit::Pixels:return pixels;case CanvasUnit::Percent:return pixels/original*100;case CanvasUnit::Inches:return pixels/resolution;case CanvasUnit::Centimeters:return pixels/resolution*2.54;}
        return pixels;
    }
    void set(double value,bool widthAxis){
        double original=widthAxis?originalWidth:originalHeight,pixels=value;
        switch(unit){case CanvasUnit::Percent:pixels=value/100*original;break;case CanvasUnit::Inches:pixels=value*resolution;break;case CanvasUnit::Centimeters:pixels=value/2.54*resolution;break;default:break;}
        double final=pixels+(relative?original:0);
        if(widthAxis){width=final;if(locked)height=final*originalHeight/originalWidth;}
        else {height=final;if(locked)width=final*originalWidth/originalHeight;}
    }
    bool valid()const {
        double w=std::round(width),h=std::round(height);
        return std::isfinite(w)&&std::isfinite(h)&&w>=1&&h>=1&&w<=MaxSide&&h<=MaxSide&&w*h<=double(MaxPixels);
    }
};
struct CanvasOffset {double x=0,y=0;};
struct CanvasSizeOptions {
    int width,height,anchor=4;std::optional<Pixel> fill;std::optional<CanvasOffset> contentOffset;
    CanvasOffset offset(int oldWidth,int oldHeight)const {
        if(contentOffset)return *contentOffset;
        return {std::floor(double(width-oldWidth)*(anchor%3)/2),std::floor(double(height-oldHeight)*(anchor/3)/2)};
    }
};
inline bool resizeCanvas(Document& document,const CanvasSizeOptions& options){
    validate(document);checkSize(options.width,options.height);
    if(options.anchor<0||options.anchor>8)throw std::runtime_error("Choose one of the nine canvas anchors.");
    auto offset=options.offset(document.width,document.height);
    if(!std::isfinite(offset.x)||!std::isfinite(offset.y)||std::abs(offset.x)>1000000||std::abs(offset.y)>1000000)
        throw std::runtime_error("Invalid canvas content offset.");
    if(options.fill&&options.fill->a!=255)throw std::runtime_error("Canvas extension color must be opaque.");
    if(options.width==document.width&&options.height==document.height&&offset.x==0&&offset.y==0)return false;
    Document next=document;next.pixelSelection.reset();next.width=options.width;next.height=options.height;
    for(auto& g:next.guides)g.position+=g.axis==GuideAxis::Vertical?offset.x:offset.y;
    for(auto& layer:next.layers){layer.x+=offset.x;layer.y+=offset.y;if(layer.maskPlacement){layer.maskPlacement->x+=offset.x;layer.maskPlacement->y+=offset.y;}}
    validate(next); // Reject invalid translated placements before allocating a fill.
    if(options.fill&&(options.width>document.width||options.height>document.height)){
        uint64_t used=0;for(const auto& l:next.layers){if(l.image)used+=l.image->pixels.size();if(l.mask)used+=l.mask->pixels.size();}
        if(next.layers.size()>=256||uint64_t(options.width)*options.height>MaxSourcePixels-used)
            throw std::runtime_error("Canvas extension exceeds the document image budget.");
        Layer extension;extension.id=newID();extension.name=L"Canvas Extension";extension.width=options.width;extension.height=options.height;
        extension.image=std::make_shared<Image>(options.width,options.height);
        for(int y=0;y<options.height;++y)for(int x=0;x<options.width;++x){
            // A pixel-center equivalent to clearing the old canvas rectangle.
            bool inside=x+.5>=offset.x&&x+.5<offset.x+document.width&&y+.5>=offset.y&&y+.5<offset.y+document.height;
            if(!inside)extension.image->at(x,y)=*options.fill;
        }
        // Both manifests store bottom first; the native layer list reverses it.
        next.layers.insert(next.layers.begin(),std::move(extension));
        if(next.active>=0)++next.active; // Keep active identity after insertion.
    }
    validate(next);document=std::move(next);return true;
}
inline Placement quarterTurned(Placement p,bool clockwise,int canvasWidth,int canvasHeight){
    double cx=p.x+p.width/2,cy=p.y+p.height/2;
    double x=clockwise?canvasHeight-cy:cy,y=clockwise?cx:canvasWidth-cx;
    p.x=x-p.width/2;p.y=y-p.height/2;p.rotation=std::fmod(p.rotation+(clockwise?90:-90),360.);return p;
}
inline Placement canvasMirrored(Placement p,bool horizontally,int canvasWidth,int canvasHeight){
    if(horizontally){p.x=canvasWidth-p.x-p.width;p.flipX=!p.flipX;}
    else {p.y=canvasHeight-p.y-p.height;p.flipY=!p.flipY;}
    p.rotation=-p.rotation;return p;
}
inline void rotateCanvas(Document& document,bool clockwise){
    validate(document);Document next=document;next.pixelSelection.reset();
    for(auto& g:next.guides){auto old=g.axis;g.axis=old==GuideAxis::Vertical?GuideAxis::Horizontal:GuideAxis::Vertical;if(old==GuideAxis::Vertical&&!clockwise)g.position=document.width-g.position;else if(old==GuideAxis::Horizontal&&clockwise)g.position=document.height-g.position;}
    for(auto& l:next.layers){static_cast<Placement&>(l)=quarterTurned(l,clockwise,document.width,document.height);if(l.maskPlacement)l.maskPlacement=quarterTurned(*l.maskPlacement,clockwise,document.width,document.height);}
    std::swap(next.width,next.height);validate(next);document=std::move(next);
}
inline void flipCanvas(Document& document,bool horizontally){
    validate(document);Document next=document;next.pixelSelection.reset();
    for(auto& g:next.guides)if((g.axis==GuideAxis::Vertical)==horizontally)g.position=(horizontally?document.width:document.height)-g.position;
    for(auto& l:next.layers){static_cast<Placement&>(l)=canvasMirrored(l,horizontally,document.width,document.height);if(l.maskPlacement)l.maskPlacement=canvasMirrored(*l.maskPlacement,horizontally,document.width,document.height);}
    validate(next);document=std::move(next);
}
}
