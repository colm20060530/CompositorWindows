#pragma once
#include "distort_warp.h"
namespace comp {
// FloatingSelection.swift mergeFloatingTransform / DistortWarp.mapPath (MIT).
// The source mask and effects belong to the destination, never to the lifted warp.
inline TransformPoint floatingDistortPoint(const FloatingTransform& f,const Placement& draft,const DistortQuad& q,TransformPoint p){
    resizepixels::Map original(f.placement);double u,v;original.unit(p.x,p.y,u,v);if(draft.flipX)u=1-u;if(draft.flipY)v=1-v;return distort::homography(q).point({u,v});
}
inline PixelSelectionPtr floatingDistortSelection(const FloatingTransform& f,const Placement& draft,const DistortQuad& q,const std::atomic<bool>* cancel=nullptr){
    imageOperationCancelled(cancel);if(!distort::convex(q))return {};auto selected=f.original.pixelSelection;if(!selected||selected->empty())return selected;
    auto inverse=distort::homography(q).inverse();auto b=selected->mask->bounds;double left=1e30,top=1e30,right=-1e30,bottom=-1e30;
    // A path outside the clipped lifted image can cross the perspective horizon.
    // Reject an unbounded result before allocation instead of silently truncating it.
    resizepixels::Map original(f.placement);auto map=distort::homography(q);double denominator=0;
    for(int x:{b.left+selected->offsetX,b.right+selected->offsetX})for(int y:{b.top+selected->offsetY,b.bottom+selected->offsetY}){double u,v;original.unit(x,y,u,v);if(draft.flipX)u=1-u;if(draft.flipY)v=1-v;double den=map.m[6]*u+map.m[7]*v+map.m[8];if(std::abs(den)<1e-9||denominator&&std::signbit(den)!=std::signbit(denominator))throw std::runtime_error("Selection distortion crosses the perspective horizon.");denominator=den;auto p=map.point({u,v});left=std::min(left,p.x);right=std::max(right,p.x);top=std::min(top,p.y);bottom=std::max(bottom,p.y);}
    if(!std::isfinite(left)||!std::isfinite(right)||!std::isfinite(top)||!std::isfinite(bottom)||std::max({std::abs(left),std::abs(top),std::abs(right),std::abs(bottom)})>1000000)throw std::runtime_error("Selection transform exceeds the selection budget.");
    PixelRect bounds{int(std::floor(left)),int(std::floor(top)),int(std::ceil(right)),int(std::ceil(bottom))};checkSize(bounds.right-bounds.left,bounds.bottom-bounds.top);auto mask=std::make_shared<SelectionMask>();
    for(int ty=SelectionMask::tileCoord(bounds.top);ty<=SelectionMask::tileCoord(bounds.bottom-1);++ty)for(int tx=SelectionMask::tileCoord(bounds.left);tx<=SelectionMask::tileCoord(bounds.right-1);++tx){imageOperationCancelled(cancel);auto tile=std::make_shared<std::array<uint16_t,4096>>();tile->fill(0);
        for(int y=std::max(bounds.top,ty*64);y<std::min(bounds.bottom,ty*64+64);++y){imageOperationCancelled(cancel);for(int x=std::max(bounds.left,tx*64);x<std::min(bounds.right,tx*64+64);++x){uint16_t bits=0;for(int sy=0;sy<4;++sy)for(int sx=0;sx<4;++sx){auto uv=inverse.point({x+(sx+.5)/4,y+(sy+.5)/4});if(draft.flipX)uv.x=1-uv.x;if(draft.flipY)uv.y=1-uv.y;auto p=sourceDocumentPoint(f.placement,uv.x,uv.y,1,1);if(std::isfinite(p.first)&&std::isfinite(p.second)&&selected->contains(p.first,p.second))bits|=uint16_t(1u<<(sy*4+sx));}(*tile)[size_t(y-ty*64)*64+x-tx*64]=bits;}}storeSelectionTile(*mask,tx,ty,tile);
    }
    auto out=std::make_shared<PixelSelection>();out->mask=std::move(mask);out->feather=selected->feather;return rebuildFeather(out,f.original.width,f.original.height,cancel);
}
inline Placement floatingDistortPlacement(const DistortQuad& q){auto b=distort::bounds(q);Placement p;p.x=b.left;p.y=b.top;p.width=b.right-b.left;p.height=b.bottom-b.top;return p;}
inline void validateFloatingDistort(const FloatingTransform& f,const DistortQuad& q){floatingpixels::extent(f,floatingDistortPlacement(q));}
inline Document mergedFloatingDistort(const FloatingTransform& f,const Placement& draft,const DistortQuad& q,const std::atomic<bool>* cancel=nullptr){
    imageOperationCancelled(cancel);validateFloatingDistort(f,q);auto raster=distort::trimmed(distort::warp(std::const_pointer_cast<Image>(f.lifted),draft,q,0,cancel),cancel);
    auto next=mergedFloatingTransform(f,raster.placement,true,cancel,1536,raster.image.get());next.pixelSelection=floatingDistortSelection(f,draft,q,cancel);validate(next);return next;
}
}
