#pragma once
#include "gradient_ops.h"
#include "appearance_input.h"
namespace comp {
// Translated from MIT Document/CloneStamp.swift and clone publish in
// BrushStroke.swift. Windows bilinear BGRA sampling replaces CG drawing.
struct CloneSettings {bool aligned=true,allLayers=false;};
struct CloneSource {
    std::string document;std::optional<BrushPoint> point,offset;
    void reset(const std::string& id){document=id;point.reset();offset.reset();}
    void set(const std::string& id,BrushPoint p){if(!std::isfinite(p.x)||!std::isfinite(p.y)||std::max(std::abs(p.x),std::abs(p.y))>1000000)throw std::runtime_error("Invalid clone source point.");document=id;point=p;offset.reset();}
    std::optional<BrushPoint> strokeOffset(const std::string& id,BrushPoint p,bool aligned)const{if(document!=id||!point)return {};if(aligned&&offset)return offset;return BrushPoint{std::round(point->x-p.x),std::round(point->y-p.y)};}
    std::optional<BrushPoint> samplePoint(const std::string& id,BrushPoint p,bool aligned,bool painting=false)const{if(document!=id||!point)return {};if(offset&&(aligned||painting))return BrushPoint{p.x+offset->x,p.y+offset->y};return point;}
};
struct CloneSample {
    Layer source;BrushPoint offset;std::optional<resizepixels::Map> mapping;
    Pixel at(double x,double y)const{
        if(!source.image||!mapping)return {};double u,v;mapping->unit(x+offset.x,y+offset.y,u,v);double px=u*source.image->width-.5,py=v*source.image->height-.5;
        if(!std::isfinite(px)||!std::isfinite(py)||px<=-1||py<=-1||px>=source.image->width||py>=source.image->height)return {};
        int ix=int(std::floor(px)),iy=int(std::floor(py));double fx=px-ix,fy=py-iy,c[4]{};
        for(int j=0;j<2;++j)for(int i=0;i<2;++i){int sx=ix+i,sy=iy+j;if(sx<0||sy<0||sx>=source.image->width||sy>=source.image->height)continue;auto p=source.image->at(sx,sy);double weight=(i?fx:1-fx)*(j?fy:1-fy);for(int k=0;k<4;++k)c[k]+=(&p.b)[k]*weight;}return resizepixels::pixel(c);
    }
};
struct ClonePrepared {Layer layer;std::shared_ptr<const CloneSample> sample;BrushPoint offset;};
// EditorCanvas.clonePreview / BrushCursorOverlay: bounded screen-resolution
// source patch, shaped by one dab's coverage. No document-sized allocation.
struct CloneHoverRegion {double x=0,y=0,width=0,height=0;int columns=0,rows=0;};
inline void renderCloneHover(Image& out,const CloneSample& sample,const CloneHoverRegion& area,BrushPoint center,double diameter,const SoftBrushTip& tip,double opacity,const PixelSelection* selection,int canvasWidth,int canvasHeight){
    if(area.columns<1||area.rows<1||area.columns>1024||area.rows>1024||!(diameter>0)||!(area.width>0)||!(area.height>0))throw std::runtime_error("Invalid clone preview dimensions.");
    if(out.width!=area.columns||out.height!=area.rows)out=Image(area.columns,area.rows);
    double radius=diameter/2;opacity=std::clamp(opacity,0.,1.);
    for(int y=0;y<out.height;++y)for(int x=0;x<out.width;++x){
        double wx=area.x+(x+.5)*area.width/out.width,wy=area.y+(y+.5)*area.height/out.height;
        double nx=(wx-center.x)/radius,ny=(wy-center.y)/radius,squared=nx*nx+ny*ny;
        double coverage=tip.hardness<1?1-std::exp(-tip.at(squared)):std::clamp((1-std::sqrt(squared))*radius+.5,0.,1.);
        coverage=std::lround(coverage*255)/255.*opacity;
        if(wx<0||wy<0||wx>=canvasWidth||wy>=canvasHeight)coverage=0;
        else if(selection)coverage*=pixelSelectionCoverage(selection,wx,wy,canvasWidth,canvasHeight);
        Pixel p=coverage>0?sample.at(wx,wy):Pixel{};for(int c=0;c<4;++c)(&p.b)[c]=uint8_t(std::lround((&p.b)[c]*coverage));out.at(x,y)=p;
    }
}
inline bool canClone(const Document& d,bool mask=false,bool multiple=false){return canGradient(d,false,multiple)&&!mask;}
inline std::shared_ptr<const ClonePrepared> prepareClone(const Document& d,const CloneSettings& settings,const CloneSource& source,BrushPoint start,const std::atomic<bool>* cancel=nullptr){
    validate(d);if(!canClone(d))throw std::runtime_error("Select one visible pixel layer for Clone Stamp.");auto offset=source.strokeOffset(d.id,start,settings.aligned);if(!offset)throw std::runtime_error("Alt-click where Clone Stamp should copy from first.");if(!settings.allLayers&&!d.layers[d.active].image)throw std::runtime_error("This layer has no pixels to clone. Choose All Layers or select an image layer.");
    levelsCancelled(cancel);auto r=std::make_shared<ClonePrepared>();r->offset=*offset;auto sample=std::make_shared<CloneSample>();sample->offset=*offset;
    if(settings.allLayers){sample->source.width=d.width;sample->source.height=d.height;levelsCancelled(cancel);sample->source.image=std::make_shared<Image>(composite(d));levelsCancelled(cancel);}else sample->source=d.layers[d.active];
    sample->mapping.emplace(sample->source);r->sample=std::move(sample);r->layer=prepareGradient(d,false,cancel)->layer;return r;
}
inline void applyCloneSample(StrokeCoverage& coverage,const std::shared_ptr<const ClonePrepared>& prepared){auto sample=prepared->sample;coverage.sample=[sample](double x,double y){return sample->at(x,y);};}
}
