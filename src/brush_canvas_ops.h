#pragma once
#include "gradient_ops.h"
#include "appearance_input.h"
#include <type_traits>
namespace comp {
// MIT Compositor BrushStroke.init / committedBounds: preserve the original
// source grid and place new paint in the same transformed document space.
struct ImagePaintGrid {Layer layer;PixelRect originalBounds;bool expanded=false;};
// Grow only when a stroke reaches beyond the current raster. Left/top growth
// is aligned to coverage tiles so all prior coverage and provisional tail data
// keep the same document position. Newly exposed pixels are transparent.
inline bool growImagePainting(const Document& doc,Layer& working,StrokeCoverage& coverage,PixelRect& painted,PixelRect need,const std::atomic<bool>* cancel=nullptr){
    levelsCancelled(cancel);if(!working.image)throw std::runtime_error("Select a pixel layer to paint or adjust.");
    int w=working.image->width,h=working.image->height;if(need.empty()||(need.left>=0&&need.top>=0&&need.right<=w&&need.bottom<=h))return false;
    uint64_t other=0;for(size_t i=0;i<doc.layers.size();++i){auto& layer=doc.layers[i];if(layer.image&&int(i)!=doc.active)other+=layer.image->pixels.size();if(layer.mask)other+=layer.mask->pixels.size();}
    auto bounds=[&](int quantum,bool padRight){auto lower=[&](int n){return n>=0?0:-int((int64_t(-n)+quantum-1)/quantum)*quantum;};auto upper=[&](int n,int old){if(n<=old)return old;return padRight?int((int64_t(n)+quantum-1)/quantum*quantum):n;};return PixelRect{lower(need.left),lower(need.top),upper(need.right,w),upper(need.bottom,h)};};
    auto fits=[&](PixelRect r){int64_t a=int64_t(r.right)-r.left,b=int64_t(r.bottom)-r.top;return a>0&&b>0&&a<=MaxSide&&b<=MaxSide&&uint64_t(a)*b<=MaxPixels&&uint64_t(a)*b+other<=MaxSourcePixels;};
    // Dense source pixels cross a 256-pixel boundary after very little pointer
    // movement. Reserve up to 1024 pixels there; reduce to 256 or exact right/
    // bottom bounds when the extra padding would exceed an existing budget.
    int quantum=std::max(w/working.width,h/working.height)>=4?1024:256;PixelRect extent=bounds(quantum,true);
    if(!fits(extent))extent=bounds(256,true);if(!fits(extent))extent=bounds(256,false);if(!fits(extent))throw std::runtime_error("Brush expansion exceeds the image budget.");
    int64_t nw=int64_t(extent.right)-extent.left,nh=int64_t(extent.bottom)-extent.top;
    const int dx=-extent.left,dy=-extent.top,newW=int(nw),newH=int(nh);auto image=std::make_shared<Image>(newW,newH);
    for(int y=0;y<h;++y){levelsCancelled(cancel);std::copy_n(&working.image->at(0,y),w,&image->at(dx,y+dy));}
    auto moved=gradientPlacement(working,w,h,extent);
    if(working.mask&&!working.maskPlacement)moved.maskPlacement=static_cast<const Placement&>(working);
    moved.image=std::move(image);
    auto shift=[&](auto& tiles){using Map=std::decay_t<decltype(tiles)>;Map shifted;for(auto& entry:tiles)shifted.emplace(std::make_pair(entry.first.first+dx/256,entry.first.second+dy/256),std::move(entry.second));tiles=std::move(shifted);};
    // Tail snapshots at an old right/bottom edge acquire transparent cells
    // if the enlarged image exposes the remainder of the same tile.
    coverage.translateDirty(dx,dy);
    for(auto& entry:coverage.tail){auto& saved=entry.second;saved.x+=dx;saved.y+=dy;saved.dirty.left+=dx;saved.dirty.right+=dx;saved.dirty.top+=dy;saved.dirty.bottom+=dy;int sw=std::min(256,newW-saved.x),sh=std::min(256,newH-saved.y);
        if(sw!=saved.w||sh!=saved.h){std::vector<Pixel> expanded(size_t(sw)*sh);for(int y=0;y<saved.h;++y)std::copy_n(saved.image.data()+size_t(y)*saved.w,saved.w,expanded.data()+size_t(y)*sw);saved.image=std::move(expanded);saved.w=sw;saved.h=sh;}}
    shift(coverage.tiles);shift(coverage.densityTiles);shift(coverage.selectionTiles);shift(coverage.tail);
    painted={painted.left+dx,painted.top+dy,painted.right+dx,painted.bottom+dy};coverage.baseOffsetX+=dx;coverage.baseOffsetY+=dy;working=std::move(moved);return true;
}
inline ImagePaintGrid prepareImagePainting(const Document& d,const std::atomic<bool>* cancel=nullptr){
    levelsCancelled(cancel);if(!canGradient(d,false))throw std::runtime_error("Select a visible pixel layer to paint.");
    const auto& old=d.layers[d.active];int w=old.image?old.image->width:std::max(1,int(std::lround(old.width))),h=old.image?old.image->height:std::max(1,int(std::lround(old.height)));checkSize(w,h);
    auto canvas=gradientBounds(old,w,h,d.width,d.height);
    if(canvas.left>=0&&canvas.top>=0&&canvas.right<=w&&canvas.bottom<=h)return {old,{0,0,w,h},false};
    auto raster=prepareGradient(d,false,cancel);resizepixels::Map inverse(raster->mapping);
    double minX=1e30,minY=1e30,maxX=-1e30,maxY=-1e30;
    for(double x:{0.,1.})for(double y:{0.,1.}){auto point=sourceDocumentPoint(old,x,y,1,1);double u,v;inverse.unit(point.first,point.second,u,v);minX=std::min(minX,u*raster->width);minY=std::min(minY,v*raster->height);maxX=std::max(maxX,u*raster->width);maxY=std::max(maxY,v*raster->height);}
    return {raster->layer,{int(std::lround(minX)),int(std::lround(minY)),int(std::lround(maxX)),int(std::lround(maxY))},true};
}
inline Layer finishImagePainting(Layer layer,PixelRect bounds,const Layer& original,const std::atomic<bool>* cancel=nullptr){
    if(!layer.image)throw std::runtime_error("Select a pixel layer to paint or adjust.");
    int w=layer.image->width,h=layer.image->height;
    if(bounds.empty()||bounds.left<0||bounds.top<0||bounds.right>w||bounds.bottom>h)throw std::runtime_error("Invalid image painting bounds.");
    if(bounds.left==0&&bounds.top==0&&bounds.right==w&&bounds.bottom==h)return layer;
    auto pixels=std::make_shared<Image>(bounds.right-bounds.left,bounds.bottom-bounds.top);
    for(int y=0;y<pixels->height;++y){levelsCancelled(cancel);std::copy_n(&layer.image->at(bounds.left,y+bounds.top),pixels->width,&pixels->at(0,y));}
    auto mapping=gradientPlacement(layer,w,h,bounds);static_cast<Placement&>(layer)=mapping;layer.image=std::move(pixels);
    if(original.mask&&!original.maskPlacement&&samePlacement(layer,original))layer.maskPlacement.reset();
    return layer;
}
}
