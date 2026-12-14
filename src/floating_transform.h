#pragma once
#include "pixel_move.h"
#include "selection_copy_ops.h"
namespace comp {
// MIT Compositor Document/FloatingSelection.swift: lift in document coordinates,
// merge into the original source grid, grow the grid/mask, map the selection.
// CoreGraphics affine drawing is replaced by bounded premultiplied CPU sampling.
struct FloatingAffine {
    double a=1,b=0,c=0,d=1,tx=0,ty=0;
    std::pair<double,double> point(double x,double y)const{return {a*x+c*y+tx,b*x+d*y+ty};}
    template<class F> static FloatingAffine from(F f){auto o=f(0.,0.),x=f(1.,0.),y=f(0.,1.);return {x.first-o.first,x.second-o.second,y.first-o.first,y.second-o.second,o.first,o.second};}
};
inline FloatingAffine floatingSelectionMap(const Placement& original,const Placement& draft){
    resizepixels::Map map(original);return FloatingAffine::from([&](double x,double y){double u,v;map.unit(x,y,u,v);return sourceDocumentPoint(draft,u,v,1,1);});
}
struct FloatingTransform {
    Document original,working;Placement placement;std::shared_ptr<const Image> lifted,holed;
    std::string sourceID,temporaryID;
};
inline bool canFloatSelection(const Document& d,bool mask=false,bool multiple=false){return canMovePixels(d,mask,multiple)&&!d.layers[d.active].adjustment;}
inline std::shared_ptr<const FloatingTransform> beginFloatingTransform(const Document& d,const std::wstring& name,const std::atomic<bool>* cancel=nullptr){
    imageOperationCancelled(cancel);validate(d);if(!canFloatSelection(d))return {};
    if(d.layers.size()>=256)throw std::runtime_error("Too many layers.");
    auto next=d;if(!layerViaSelectionCopy(next,false,name,cancel))return {};
    auto f=std::make_shared<FloatingTransform>();f->original=d;f->sourceID=d.layers[d.active].id;
    auto& floating=next.layers[next.active];floating.opacity=d.layers[d.active].opacity;floating.blend=d.layers[d.active].blend;
    floating.maskSourceID.clear();floating.parentID=d.layers[d.active].parentID;
    f->placement=floating;f->lifted=floating.image;f->temporaryID=floating.id;
    const auto& source=d.layers[d.active];auto hole=std::make_shared<Image>(*source.image);
    // SelectionEdits.clearSelectedPixels, always from the immutable original.
    auto toDocument=FloatingAffine::from([&](double x,double y){return sourceDocumentPoint(source,x,y,source.image->width,source.image->height);});
    for(int y=0;y<hole->height;++y){imageOperationCancelled(cancel);for(int x=0;x<hole->width;++x){auto p=toDocument.point(x+.5,y+.5);double keep=1-pixelSelectionCoverage(d.pixelSelection.get(),p.first,p.second,d.width,d.height);if(keep==1)continue;auto& pixel=hole->at(x,y);for(int k=0;k<4;++k)(&pixel.b)[k]=resizepixels::byte((&pixel.b)[k]*keep);}}
    f->holed=hole;auto& edited=next.layers[layerIndex(next,f->sourceID)];edited.image=std::move(hole);edited.shape.reset();
    next.pixelSelection=d.pixelSelection;validate(next);f->working=std::move(next);return f;
}
namespace floatingpixels {
inline Pixel sample(const Image& image,double x,double y,LayerSampling mode){
    if(x<0||y<0||x>=image.width||y>=image.height)return {};
    if(mode==LayerSampling::Nearest||std::abs(x-.5-std::round(x-.5))<1e-8&&std::abs(y-.5-std::round(y-.5))<1e-8)return image.at(int(x),int(y));
    if(mode==LayerSampling::High)return pixelmove::sample(image,x,y,false);
    x-=.5;y-=.5;int ix=int(std::floor(x)),iy=int(std::floor(y));double fx=x-ix,fy=y-iy,c[4]={};
    for(int j=0;j<2;++j)for(int i=0;i<2;++i){int xx=ix+i,yy=iy+j;if(xx<0||yy<0||xx>=image.width||yy>=image.height)continue;double w=(i?fx:1-fx)*(j?fy:1-fy);auto p=image.at(xx,yy);for(int k=0;k<4;++k)c[k]+=(&p.b)[k]*w;}
    return resizepixels::pixel(c);
}
inline PixelRect extent(const FloatingTransform& f,const Placement& draft){
    validatePlacement(draft);const auto& source=f.original.layers[f.original.active];resizepixels::Map map(source);
    double dl=1e30,dt=1e30,dr=-1e30,db=-1e30;
    for(double x:{0.,1.})for(double y:{0.,1.}){auto p=sourceDocumentPoint(draft,x,y,1,1);dl=std::min(dl,p.first);dr=std::max(dr,p.first);dt=std::min(dt,p.second);db=std::max(db,p.second);}
    // CGRect.applying takes an axis-aligned envelope at EACH application.
    double left=0,top=0,right=source.image->width,bottom=source.image->height;
    for(double x:{dl,dr})for(double y:{dt,db}){double u,v;map.unit(x,y,u,v);u*=source.image->width;v*=source.image->height;left=std::min(left,u);right=std::max(right,u);top=std::min(top,v);bottom=std::max(bottom,v);}
    if(!std::isfinite(left)||!std::isfinite(top)||!std::isfinite(right)||!std::isfinite(bottom)||std::max({std::abs(left),std::abs(top),std::abs(right),std::abs(bottom)})>1000000)throw std::runtime_error("Selection transform exceeds the image budget.");
    PixelRect b{int(std::floor(pixelmove::snap(left))),int(std::floor(pixelmove::snap(top))),int(std::ceil(pixelmove::snap(right))),int(std::ceil(pixelmove::snap(bottom)))};
    checkSize(b.right-b.left,b.bottom-b.top);uint64_t budget=uint64_t(b.right-b.left)*(b.bottom-b.top)*(source.mask&&!source.maskPlacement?2:1);
    for(size_t i=0;i<f.original.layers.size();++i){const auto& l=f.original.layers[i];if(int(i)!=f.original.active&&l.image)budget+=l.image->pixels.size();if(l.mask&&(int(i)!=f.original.active||l.maskPlacement))budget+=l.mask->pixels.size();}
    if(budget>MaxSourcePixels)throw std::runtime_error("Selection transform exceeds the image budget.");return b;
}
}
inline PixelSelectionPtr floatingSelection(const FloatingTransform& f,const Placement& draft,const std::atomic<bool>* cancel=nullptr){
    imageOperationCancelled(cancel);auto selection=f.original.pixelSelection;if(samePlacement(f.placement,draft))return selection;
    auto forward=floatingSelectionMap(f.placement,draft),inverse=floatingSelectionMap(draft,f.placement);
    // Exact integer translation avoids a costly raster pass and any AA drift.
    if(std::abs(forward.a-1)<1e-9&&std::abs(forward.d-1)<1e-9&&std::abs(forward.b)<1e-9&&std::abs(forward.c)<1e-9&&std::abs(forward.tx-std::round(forward.tx))<1e-8&&std::abs(forward.ty-std::round(forward.ty))<1e-8)
        return rebuildFeather(movedPixelSelection(selection,int(std::round(forward.tx)),int(std::round(forward.ty)),true),f.original.width,f.original.height,cancel);
    auto original=selection->mask->bounds;double l=1e30,t=1e30,r=-1e30,b=-1e30;
    for(int x:{original.left+selection->offsetX,original.right+selection->offsetX})for(int y:{original.top+selection->offsetY,original.bottom+selection->offsetY}){auto p=forward.point(x,y);l=std::min(l,p.first);r=std::max(r,p.first);t=std::min(t,p.second);b=std::max(b,p.second);}
    if(std::max({std::abs(l),std::abs(t),std::abs(r),std::abs(b)})>1000000||(r-l+2)*(b-t+2)>MaxPixels)throw std::runtime_error("Selection transform exceeds the selection budget.");
    int left=int(std::floor(pixelmove::snap(l))),top=int(std::floor(pixelmove::snap(t))),right=int(std::ceil(pixelmove::snap(r))),bottom=int(std::ceil(pixelmove::snap(b)));
    auto mask=std::make_shared<SelectionMask>();
    for(int ty=SelectionMask::tileCoord(top);ty<=SelectionMask::tileCoord(bottom-1);++ty)for(int tx=SelectionMask::tileCoord(left);tx<=SelectionMask::tileCoord(right-1);++tx){
        imageOperationCancelled(cancel);auto tile=std::make_shared<std::array<uint16_t,4096>>();tile->fill(0);
        for(int y=std::max(top,ty*64);y<std::min(bottom,ty*64+64);++y){imageOperationCancelled(cancel);for(int x=std::max(left,tx*64);x<std::min(right,tx*64+64);++x){uint16_t bits=0;for(int sy=0;sy<4;++sy)for(int sx=0;sx<4;++sx){auto p=inverse.point(x+(sx+.5)/4,y+(sy+.5)/4);if(selection->contains(p.first,p.second))bits|=uint16_t(1u<<(sy*4+sx));}(*tile)[size_t(y-ty*64)*64+x-tx*64]=bits;}}
        storeSelectionTile(*mask,tx,ty,tile);
    }
    auto out=std::make_shared<PixelSelection>();out->mask=std::move(mask);out->feather=selection->feather;
    return rebuildFeather(out,f.original.width,f.original.height,cancel);
}
inline Document mergedFloatingTransform(const FloatingTransform& f,const Placement& draft,bool final=true,const std::atomic<bool>* cancel=nullptr,int previewLimit=1536,const Image* warped=nullptr){
    imageOperationCancelled(cancel);if(!warped&&samePlacement(f.placement,draft))return f.original;
    const auto& lifted=warped?*warped:*f.lifted;
    const auto& source=f.original.layers[f.original.active];auto bounds=floatingpixels::extent(f,draft);int fullW=bounds.right-bounds.left,fullH=bounds.bottom-bounds.top;
    double scale=final?1:std::min(1.,double(previewLimit)/std::max(fullW,fullH));int w=std::max(1,int(std::ceil(fullW*scale))),h=std::max(1,int(std::ceil(fullH*scale)));
    double stepX=double(fullW)/w,stepY=double(fullH)/h;
    resizepixels::Map map(draft);auto toDocument=FloatingAffine::from([&](double x,double y){return sourceDocumentPoint(source,x,y,source.image->width,source.image->height);});
    auto toFloating=FloatingAffine::from([&](double x,double y){auto p=toDocument.point(x,y);double u,v;map.unit(p.first,p.second,u,v);return std::pair<double,double>{u*lifted.width,v*lifted.height};});
    auto pixels=std::make_shared<Image>(w,h);
    for(int y=0;y<h;++y){imageOperationCancelled(cancel);double yy=bounds.top+(y+.5)*stepY;for(int x=0;x<w;++x){double xx=bounds.left+(x+.5)*stepX;auto p=floatingpixels::sample(*f.holed,xx,yy,final?LayerSampling::Nearest:LayerSampling::Smooth);auto at=toFloating.point(xx,yy);auto s=floatingpixels::sample(lifted,at.first,at.second,draft.sampling);
        for(int k=0;k<4;++k)(&p.b)[k]=uint8_t(std::min(255,int((&s.b)[k])+(int((&p.b)[k])*(255-s.a)+127)/255));pixels->at(x,y)=p;}}
    auto next=f.original;auto& edited=next.layers[next.active];static_cast<Placement&>(edited)=pixelmove::placement(source,bounds);edited.image=std::move(pixels);edited.shape.reset();
    if(source.mask&&!source.maskPlacement&&(bounds.left||bounds.top||bounds.right!=source.image->width||bounds.bottom!=source.image->height)){
        auto mask=std::make_shared<GrayImage>(w,h,uint8_t(255));
        for(int y=0;y<h;++y){imageOperationCancelled(cancel);for(int x=0;x<w;++x){double xx=bounds.left+(x+.5)*stepX,yy=bounds.top+(y+.5)*stepY;if(xx>=0&&yy>=0&&xx<source.image->width&&yy<source.image->height)mask->at(x,y)=resizepixels::byte(resizepixels::sampleChannel(xx*source.mask->width/source.image->width,yy*source.mask->height/source.image->height,source.mask->width,source.mask->height,LayerSampling::Smooth,[&](int a,int b){return double(source.mask->at(a,b));}));}}edited.mask=std::move(mask);
    }
    if(final&&!warped)next.pixelSelection=floatingSelection(f,draft,cancel);validate(next);return next;
}
}
