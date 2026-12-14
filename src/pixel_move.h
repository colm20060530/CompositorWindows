#pragma once
#include "image_ops.h"
#include "pixel_selection.h"
namespace comp {
// MIT upstream SelectionEdits.PixelMove / BrushStroke.liftSelection,
// liftedTarget, moveLifted and BrushCommit. Immutable source-grid snapshots;
// CoreGraphics high interpolation is replaced with premultiplied bicubic CPU sampling.
struct PixelMove {
    Document before; bool duplicate=false;
    std::shared_ptr<const Image> lifted,holed;
    PixelRect lift,extent; // coordinates in the original source grid (may be negative)
};
inline bool canMovePixels(const Document& d,bool mask=false,bool multiple=false){
    if(mask||multiple||!d.pixelSelection||d.pixelSelection->empty()||d.active<0||d.active>=int(d.layers.size()))return false;
    const auto& l=d.layers[d.active];if(l.isGroup||!l.image)return false;
    for(const auto& entry:layerEntries(d))if(entry.index==d.active)return entry.visible;
    return false;
}
namespace pixelmove {
inline double snap(double n){double r=std::round(n);return std::abs(n-r)<1e-8?r:n;}
inline PixelRect intersection(PixelRect a,PixelRect b){return {std::max(a.left,b.left),std::max(a.top,b.top),std::min(a.right,b.right),std::min(a.bottom,b.bottom)};}
inline PixelRect unite(PixelRect a,PixelRect b){if(a.empty())return b;if(b.empty())return a;return {std::min(a.left,b.left),std::min(a.top,b.top),std::max(a.right,b.right),std::max(a.bottom,b.bottom)};}
inline PixelRect gridBounds(const Layer& l,double left,double top,double right,double bottom){
    resizepixels::Map map(l);double x0=1e30,y0=1e30,x1=-1e30,y1=-1e30;
    for(double x:{left,right})for(double y:{top,bottom}){double u,v;map.unit(x,y,u,v);u*=l.image->width;v*=l.image->height;x0=std::min(x0,u);x1=std::max(x1,u);y0=std::min(y0,v);y1=std::max(y1,v);}
    if(!std::isfinite(x0)||!std::isfinite(y0)||!std::isfinite(x1)||!std::isfinite(y1)||std::max({std::abs(x0),std::abs(y0),std::abs(x1),std::abs(y1)})>100000000)throw std::runtime_error("Pixel move exceeds the image budget.");
    return {int(std::floor(snap(x0))),int(std::floor(snap(y0))),int(std::ceil(snap(x1))),int(std::ceil(snap(y1)))};
}
inline Pixel sample(const Image& image,double x,double y,bool whole){
    if(whole){int ix=int(std::floor(x)),iy=int(std::floor(y));return ix>=0&&iy>=0&&ix<image.width&&iy<image.height?image.at(ix,iy):Pixel{};}
    // Transparent outside the lifted raster: clamping would smear its edge.
    x-=.5;y-=.5;int ix=int(std::floor(x)),iy=int(std::floor(y));double fx=x-ix,fy=y-iy,c[4]={};
    double wx[4],wy[4];for(int i=-1;i<=2;++i){wx[i+1]=resizepixels::cubic(i-fx);wy[i+1]=resizepixels::cubic(i-fy);}
    for(int j=-1;j<=2;++j)for(int i=-1;i<=2;++i){int xx=ix+i,yy=iy+j;if(xx<0||yy<0||xx>=image.width||yy>=image.height)continue;double w=wx[i+1]*wy[j+1];auto p=image.at(xx,yy);for(int k=0;k<4;++k)c[k]+=(&p.b)[k]*w;}
    // Keep a uniform straight color uniform when cubic alpha overshoots at an
    // opaque edge; clipping alpha alone would produce a bright colored fringe.
    if(c[3]>255){double scale=255/c[3];for(auto& channel:c)channel*=scale;}
    return resizepixels::pixel(c);
}
inline Placement placement(const Layer& l,PixelRect b){auto center=sourceDocumentPoint(l,(b.left+b.right)/2.,(b.top+b.bottom)/2.,l.image->width,l.image->height);Placement p=l;p.width=(b.right-b.left)*l.width/l.image->width;p.height=(b.bottom-b.top)*l.height/l.image->height;p.x=center.first-p.width/2;p.y=center.second-p.height/2;validatePlacement(p);return p;}
}
inline std::shared_ptr<const PixelMove> beginPixelMove(const Document& d,bool duplicate=false,bool mask=false,bool multiple=false,const std::atomic<bool>* cancel=nullptr){
    validate(d);imageOperationCancelled(cancel);if(!canMovePixels(d,mask,multiple))return {};
    const auto& l=d.layers[d.active];PixelRect source{0,0,l.image->width,l.image->height};auto b=d.pixelSelection->coverageBounds();
    // SelectionClip is clipped to the document, including feather tails.
    b={std::max(0,b.left),std::max(0,b.top),std::min(d.width,b.right),std::min(d.height,b.bottom)};if(b.empty())return {};
    auto region=pixelmove::intersection(source,pixelmove::gridBounds(l,b.left,b.top,b.right,b.bottom));if(region.empty())return {};
    auto move=std::make_shared<PixelMove>();move->before=d;move->duplicate=duplicate;move->lift=region;move->extent=pixelmove::unite(source,pixelmove::gridBounds(l,0,0,d.width,d.height));
    auto lifted=std::make_shared<Image>(region.right-region.left,region.bottom-region.top);auto holed=duplicate?std::shared_ptr<Image>{}:std::make_shared<Image>(*l.image);
    for(int y=region.top;y<region.bottom;++y){imageOperationCancelled(cancel);for(int x=region.left;x<region.right;++x){auto p=sourceDocumentPoint(l,x+.5,y+.5,l.image->width,l.image->height);double a=pixelSelectionCoverage(d.pixelSelection.get(),p.first,p.second,d.width,d.height);auto original=l.image->at(x,y);Pixel selected{},rest{};for(int k=0;k<4;++k){(&selected.b)[k]=resizepixels::byte((&original.b)[k]*a);(&rest.b)[k]=resizepixels::byte((&original.b)[k]*(1-a));}lifted->at(x-region.left,y-region.top)=selected;if(holed)holed->at(x,y)=rest;}}
    move->lifted=std::move(lifted);move->holed=std::move(holed);return move;
}
inline Document movedPixels(const PixelMove& move,double dx,double dy,bool final=false,const std::atomic<bool>* cancel=nullptr){
    imageOperationCancelled(cancel);if(!std::isfinite(dx)||!std::isfinite(dy)||std::abs(dx)>1000000||std::abs(dy)>1000000)throw std::runtime_error("Invalid pixel move offset.");
    dx=std::round(dx);dy=std::round(dy);Document next=move.before;if(dx==0&&dy==0)return next;
    next.pixelSelection=movedPixelSelection(next.pixelSelection,int(dx),int(dy),true);
    const auto& l=move.before.layers[move.before.active];resizepixels::Map map(l);
    double sx=pixelmove::snap((map.c*dx+map.s*dy)/l.width*l.image->width*(l.flipX?-1:1));
    double sy=pixelmove::snap((-map.s*dx+map.c*dy)/l.height*l.image->height*(l.flipY?-1:1));
    double tx=move.lift.left+sx,ty=move.lift.top+sy;bool whole=sx==std::round(sx)&&sy==std::round(sy);
    if(std::max(std::abs(tx),std::abs(ty))>100000000)throw std::runtime_error("Pixel move exceeds the image budget.");
    PixelRect target{int(std::floor(tx)),int(std::floor(ty)),int(std::ceil(tx+move.lifted->width)),int(std::ceil(ty+move.lifted->height))};
    target=pixelmove::intersection(target,move.extent);PixelRect source{0,0,l.image->width,l.image->height},bounds=pixelmove::unite(source,target);
    int w=bounds.right-bounds.left,h=bounds.bottom-bounds.top;checkSize(w,h);uint64_t budget=uint64_t(w)*h*(l.mask&&!l.maskPlacement?2:1);
    for(size_t i=0;i<next.layers.size();++i){auto& a=next.layers[i];if(int(i)!=next.active&&a.image)budget+=a.image->pixels.size();if(a.mask&&(int(i)!=next.active||a.maskPlacement))budget+=a.mask->pixels.size();}
    if(budget>MaxSourcePixels)throw std::runtime_error("Pixel move exceeds the image budget.");
    auto pixels=std::make_shared<Image>(w,h);const auto& base=move.duplicate?*l.image:*move.holed;PixelRect alpha{};
    for(int y=bounds.top;y<bounds.bottom;++y){imageOperationCancelled(cancel);for(int x=bounds.left;x<bounds.right;++x){Pixel p=x>=0&&y>=0&&x<base.width&&y<base.height?base.at(x,y):Pixel{};
        if(x>=target.left&&x<target.right&&y>=target.top&&y<target.bottom){auto s=pixelmove::sample(*move.lifted,x+.5-tx,y+.5-ty,whole);for(int k=0;k<4;++k)(&p.b)[k]=uint8_t(std::min(255,int((&s.b)[k])+(int((&p.b)[k])*(255-s.a)+127)/255));}
        pixels->at(x-bounds.left,y-bounds.top)=p;if(p.a)alpha=pixelmove::unite(alpha,{x,y,x+1,y+1});}}
    // Crop using the same bounds in preview and commit, so edge sampling agrees.
    if(!alpha.empty()&&(alpha.left!=bounds.left||alpha.top!=bounds.top||alpha.right!=bounds.right||alpha.bottom!=bounds.bottom)){
        auto tight=std::make_shared<Image>(alpha.right-alpha.left,alpha.bottom-alpha.top);for(int y=alpha.top;y<alpha.bottom;++y){imageOperationCancelled(cancel);std::copy_n(&pixels->at(alpha.left-bounds.left,y-bounds.top),tight->width,&tight->at(0,y-alpha.top));}pixels=std::move(tight);bounds=alpha;
    }
    auto& edited=next.layers[next.active];static_cast<Placement&>(edited)=pixelmove::placement(l,bounds);edited.image=std::move(pixels);
    // An independently placed mask stays as-is. A mask on the layer grid must
    // be repadded/cropped so its DOCUMENT placement stays fixed as the raster grows.
    if(l.mask&&!l.maskPlacement&&(bounds.left||bounds.top||bounds.right!=l.image->width||bounds.bottom!=l.image->height)){
        auto mask=std::make_shared<GrayImage>(edited.image->width,edited.image->height,maskBackground(*l.mask));
        for(int y=0;y<mask->height;++y){imageOperationCancelled(cancel);for(int x=0;x<mask->width;++x){int xx=x+bounds.left,yy=y+bounds.top;if(xx>=0&&yy>=0&&xx<l.image->width&&yy<l.image->height)mask->at(x,y)=resizepixels::byte(resizepixels::sampleChannel((xx+.5)*l.mask->width/l.image->width,(yy+.5)*l.mask->height/l.image->height,l.mask->width,l.mask->height,ResizeSampling::Smooth,[&](int a,int b){return double(l.mask->at(a,b));}));}}edited.mask=std::move(mask);
    }
    if(final)next.pixelSelection=rebuildFeather(next.pixelSelection,next.width,next.height,cancel);validate(next);return next;
}
}
