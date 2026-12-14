#pragma once
#include "levels_ops.h"
#include "pixel_move.h"
extern "C" {
#include "../vendor/ContentFill.h"
}
namespace comp {
// MIT ContentFill.swift, Filters.FilterEdit.grow and SmartEditTests.swift.
inline bool canContentFill(const Document& d,bool mask=false,bool multiple=false){return canApplyLevels(d,mask,multiple)&&d.pixelSelection&&!d.pixelSelection->empty();}
inline constexpr const char* ContentFillNoSource="Not enough unselected, opaque image pixels to synthesize a fill. Use a smaller selection with some surrounding image.";
inline std::optional<Document> contentFillDocument(const Document& d,const std::atomic<bool>* cancel=nullptr){
    if(!canContentFill(d))throw std::runtime_error("Select an area on one visible image layer for Content-Aware Fill.");
    validate(d);levelsCancelled(cancel);const auto& original=d.layers[d.active];auto selected=d.pixelSelection->coverageBounds();
    auto box=pixelmove::intersection({selected.left,selected.top,selected.right,selected.bottom},{0,0,d.width,d.height});if(box.empty())return {};
    auto grid=pixelmove::unite({0,0,original.image->width,original.image->height},pixelmove::gridBounds(original,box.left,box.top,box.right,box.bottom));
    int w=grid.right-grid.left,h=grid.bottom-grid.top;checkSize(w,h);auto placement=pixelmove::placement(original,grid);
    uint64_t budget=uint64_t(w)*h;for(int i=0;i<int(d.layers.size());++i){auto& l=d.layers[i];if(i!=d.active&&l.image)budget+=l.image->pixels.size();if(l.mask)budget+=l.mask->pixels.size();}if(budget>MaxSourcePixels)throw std::runtime_error("Content-Aware Fill exceeds the image budget.");
    auto base=std::make_shared<Image>(w,h);for(int y=0;y<original.image->height;++y){levelsCancelled(cancel);std::copy_n(&original.image->at(0,y),original.image->width,&base->at(-grid.left,y-grid.top));}
    Layer working=original;static_cast<Placement&>(working)=placement;working.image=base;
    bool grew=grid.left||grid.top||grid.right!=original.image->width||grid.bottom!=original.image->height;
    if(grew&&original.mask&&!original.maskPlacement&&(original.mask->width>1||original.mask->height>1))working.maskPlacement=static_cast<const Placement&>(original);
    std::vector<uint8_t> coverage(size_t(w)*h);bool missing=false;
    for(int y=0;y<h;++y){levelsCancelled(cancel);for(int x=0;x<w;++x){auto value=levelsCoverage(working,d.pixelSelection,d.width,d.height,x,y);coverage[size_t(y)*w+x]=value;missing|=value!=0;}}
    if(!missing)return {};auto filled=std::make_shared<Image>(*base);levelsCancelled(cancel);
    // The source kernel only sums channel distances and copies complete pixels;
    // BGRA is exactly equivalent to RGBA under that permutation, including alpha.
    int result=content_fill(reinterpret_cast<uint8_t*>(filled->pixels.data()),size_t(w)*4,coverage.data(),size_t(w),w,h);
    levelsCancelled(cancel);if(result==0)throw std::runtime_error(ContentFillNoSource);if(result!=1)throw std::runtime_error("Cannot allocate Content-Aware Fill working buffers.");
    bool changed=false;for(int y=0;y<h;++y){levelsCancelled(cancel);for(int x=0;x<w;++x){auto old=base->at(x,y);auto& pixel=filled->at(x,y);double a=coverage[size_t(y)*w+x]/255.;for(int c=0;c<4;++c)(&pixel.b)[c]=uint8_t(std::lround((&old.b)[c]+((&pixel.b)[c]-(&old.b)[c])*a));changed|=std::memcmp(&old,&pixel,4)!=0;}}
    if(!changed)return {};working.image=filled;working.shape.reset();auto next=d;next.layers[next.active]=std::move(working);validate(next);return next;
}
}
