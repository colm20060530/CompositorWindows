#pragma once
#include "gradient_ops.h"
#include "appearance_input.h"
#include <type_traits>
namespace comp {
// MIT BrushStroke.swift init(growsMask:), committedBounds/transform(for:).
// Use the same source grid, inverse canvas bounds and edge-derived background
// as gradient preparation. Windows stores a bounded contiguous Gray8 surface;
// it crops unused growth on commit rather than retaining the whole canvas.
struct MaskPaintGrid {Layer layer;PixelRect originalBounds;bool equivalentUniformPatch=false;};
// Begin on the original mask grid, rather than allocating the inverse image of
// the entire canvas. The image-style stroke coverage remains immutable; only
// the bounded working mask is detached and expanded as the pointer reaches it.
inline MaskPaintGrid prepareLazyMaskPainting(const Document& d,std::optional<SelectionBox> firstArea={}){
    validate(d);if(!canGradient(d,true))throw std::runtime_error("Select an enabled mask to paint.");
    Layer layer=d.layers[d.active];auto place=maskTransform(layer);bool solidPlaced=layer.maskPlacement&&layer.mask->width<=2&&layer.mask->height<=2;
    int w=solidPlaced?std::max(1,int(std::lround(place.width))):layer.maskPlacement?layer.mask->width:layer.image?layer.image->width:std::max(1,int(std::lround(place.width)));
    int h=solidPlaced?std::max(1,int(std::lround(place.height))):layer.maskPlacement?layer.mask->height:layer.image?layer.image->height:std::max(1,int(std::lround(place.height)));checkSize(w,h);
    uint64_t other=0;for(size_t i=0;i<d.layers.size();++i){const auto& l=d.layers[i];if(l.image)other+=l.image->pixels.size();if(l.mask&&int(i)!=d.active)other+=l.mask->pixels.size();}
    // A new all-white/all-black mask is represented by one pixel. A local
    // opaque-gray patch is equivalent over an ordinary image layer: outside
    // the patch the explicit placement supplies the same uniform background.
    // A group mask can clip children outside its bounds, so it keeps the full
    // existing preparation path instead of changing its semantics.
    if(firstArea&&layer.image&&!layer.isGroup&&!layer.adjustment&&layer.mask->width==1&&layer.mask->height==1&&(layer.mask->at(0,0)==0||layer.mask->at(0,0)==255)){
        auto area=gradientAreaBounds(place,w,h,firstArea->left,firstArea->top,firstArea->right,firstArea->bottom);
        // Reserve a bounded dense canvas up front, so rapid first strokes do
        // not repeatedly allocate and resample progressively larger masks.
        if(w/place.width>2&&uint64_t(w)*h>=4000000){try{auto full=gradientBounds(place,w,h,d.width,d.height);int64_t fw=int64_t(full.right)-full.left,fh=int64_t(full.bottom)-full.top;if(fw>0&&fh>0&&fw*fh<=10000000&&uint64_t(fw*fh)+other<=MaxSourcePixels)area=full;}catch(const std::runtime_error&){}}
        auto down=[](int n){int64_t v=int64_t(n)-2;return int(v>=0?(v/256)*256:-(((-v)+255)/256)*256);};
        auto up=[](int n){int64_t v=int64_t(n)+2;return int(v>=0?((v+255)/256)*256:-((-v)/256)*256);};
        PixelRect bounds{down(area.left),down(area.top),up(area.right),up(area.bottom)};int64_t pw=int64_t(bounds.right)-bounds.left,ph=int64_t(bounds.bottom)-bounds.top;
        if(pw<=0||ph<=0||pw>MaxSide||ph>MaxSide||uint64_t(pw)*ph>MaxPixels||uint64_t(pw)*ph+other>MaxSourcePixels)throw std::runtime_error("Brush expansion exceeds the image budget.");
        auto mapping=gradientPlacement(place,w,h,bounds);layer.mask=std::make_shared<GrayImage>(int(pw),int(ph),layer.mask->at(0,0));setMaskPlacement(layer,mapping);
        return {layer,{0,0,int(pw),int(ph)},true};
    }
    uint64_t budget=uint64_t(w)*h+other;if(budget>MaxSourcePixels)throw std::runtime_error("Brush expansion exceeds the image budget.");
    makeMaskEditable(layer);
    return {layer,{0,0,layer.mask->width,layer.mask->height}};
}
inline bool growMaskPainting(const Document& doc,Layer& working,StrokeCoverage& coverage,PixelRect& painted,PixelRect need,const std::atomic<bool>* cancel=nullptr){
    levelsCancelled(cancel);if(!working.mask)throw std::runtime_error("Select an enabled mask to paint.");int w=working.mask->width,h=working.mask->height;
    if(need.empty()||(need.left>=0&&need.top>=0&&need.right<=w&&need.bottom<=h))return false;
    uint64_t other=0;for(size_t i=0;i<doc.layers.size();++i){const auto& l=doc.layers[i];if(l.image)other+=l.image->pixels.size();if(l.mask&&int(i)!=doc.active)other+=l.mask->pixels.size();}
    auto bounds=[&](int quantum,bool pad){auto lower=[&](int n){return n>=0?0:-int((int64_t(-n)+quantum-1)/quantum)*quantum;};auto upper=[&](int n,int old){if(n<=old)return old;return pad?int((int64_t(n)+quantum-1)/quantum*quantum):n;};return PixelRect{lower(need.left),lower(need.top),upper(need.right,w),upper(need.bottom,h)};};
    auto fits=[&](PixelRect r){int64_t a=int64_t(r.right)-r.left,b=int64_t(r.bottom)-r.top;return a>0&&b>0&&a<=MaxSide&&b<=MaxSide&&uint64_t(a)*b<=MaxPixels&&uint64_t(a)*b+other<=MaxSourcePixels;};
    auto place=maskTransform(working);int quantum=std::max(w/place.width,h/place.height)>=4?1024:256;auto extent=bounds(quantum,true);
    if(!fits(extent))extent=bounds(256,true);if(!fits(extent))extent=bounds(256,false);if(!fits(extent))throw std::runtime_error("Brush expansion exceeds the image budget.");
    int dx=-extent.left,dy=-extent.top,newW=extent.right-extent.left,newH=extent.bottom-extent.top;auto image=std::make_shared<GrayImage>(newW,newH,coverage.maskOutside);
    for(int y=0;y<h;++y){levelsCancelled(cancel);std::copy_n(&working.mask->at(0,y),w,&image->at(dx,y+dy));}
    auto moved=gradientPlacement(place,w,h,extent);
    // Tail snapshots share coverage tile keys. Newly exposed tail cells have
    // the stroke's original outside value, not an arbitrary zero.
    coverage.translateDirty(dx,dy);
    for(auto& entry:coverage.tail){auto& saved=entry.second;saved.x+=dx;saved.y+=dy;saved.dirty.left+=dx;saved.dirty.right+=dx;saved.dirty.top+=dy;saved.dirty.bottom+=dy;int sw=std::min(256,newW-saved.x),sh=std::min(256,newH-saved.y);
        if(sw!=saved.w||sh!=saved.h){std::vector<uint8_t> expanded(size_t(sw)*sh,coverage.maskOutside);for(int y=0;y<saved.h;++y)std::copy_n(saved.gray.data()+size_t(y)*saved.w,saved.w,expanded.data()+size_t(y)*sw);saved.gray=std::move(expanded);saved.w=sw;saved.h=sh;}}
    auto shift=[&](auto& tiles){using Map=std::decay_t<decltype(tiles)>;Map shifted;for(auto& entry:tiles)shifted.emplace(std::make_pair(entry.first.first+dx/256,entry.first.second+dy/256),std::move(entry.second));tiles=std::move(shifted);};
    shift(coverage.tiles);shift(coverage.densityTiles);shift(coverage.selectionTiles);shift(coverage.tail);
    painted={painted.left+dx,painted.top+dy,painted.right+dx,painted.bottom+dy};coverage.baseOffsetX+=dx;coverage.baseOffsetY+=dy;working.mask=std::move(image);setMaskPlacement(working,moved);return true;
}
inline MaskPaintGrid prepareMaskPainting(const Document& d){
    auto raster=prepareGradient(d,true);const auto& old=raster->original;
    auto original=maskTransform(old);resizepixels::Map inverse(raster->mapping);
    double minX=1e30,minY=1e30,maxX=-1e30,maxY=-1e30;
    for(double x:{0.,1.})for(double y:{0.,1.}){
        auto point=sourceDocumentPoint(original,x,y,1,1);double u,v;inverse.unit(point.first,point.second,u,v);
        minX=std::min(minX,u*raster->width);minY=std::min(minY,v*raster->height);
        maxX=std::max(maxX,u*raster->width);maxY=std::max(maxY,v*raster->height);
    }
    return {raster->layer,{int(std::lround(minX)),int(std::lround(minY)),int(std::lround(maxX)),int(std::lround(maxY))}};
}
inline Layer finishMaskPainting(Layer layer,PixelRect bounds){
    if(!layer.mask)throw std::runtime_error("Select a layer with a mask.");
    int w=layer.mask->width,h=layer.mask->height;
    if(bounds.empty()||bounds.left<0||bounds.top<0||bounds.right>w||bounds.bottom>h)throw std::runtime_error("Invalid mask painting bounds.");
    if(bounds.left==0&&bounds.top==0&&bounds.right==w&&bounds.bottom==h)return layer;
    auto pixels=std::make_shared<GrayImage>(bounds.right-bounds.left,bounds.bottom-bounds.top);
    for(int y=0;y<pixels->height;++y)std::copy_n(&layer.mask->at(bounds.left,y+bounds.top),pixels->width,&pixels->at(0,y));
    auto mapping=gradientPlacement(maskTransform(layer),w,h,bounds);
    layer.mask=pixels;setMaskPlacement(layer,mapping);return layer;
}
}
