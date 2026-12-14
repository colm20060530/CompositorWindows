#pragma once
#include "pixel_selection.h"
#include <atomic>
namespace comp {
// MaskTracing.swift / LayerMask.swift (Wonder Assembly LLC, MIT).
// Threshold SOURCE pixels first, then transform their exact pixel footprints.
// Inverse 4x4 coverage sampling replaces Apple's transformed CGPath rasterizer.
struct SelectionMapping {
    double ax,ay,bx,by,tx,ty;
    SelectionMapping(const Placement& p,int w,int h){
        double a=p.rotation*3.14159265358979323846/180,c=std::cos(a),s=std::sin(a);
        ax=c*w/p.width;ay=s*w/p.width;bx=-s*h/p.height;by=c*h/p.height;
        tx=w*.5-ax*(p.x+p.width*.5)-ay*(p.y+p.height*.5);
        ty=h*.5-bx*(p.x+p.width*.5)-by*(p.y+p.height*.5);
        if(p.flipX){ax=-ax;ay=-ay;tx=w-tx;}if(p.flipY){bx=-bx;by=-by;ty=h-ty;}
    }
};
inline void selectionOperationCanceled(const std::atomic<bool>* cancel){if(cancel&&cancel->load())throw std::runtime_error("Image operation canceled.");}
inline PixelSelectionPtr tracedLayerSelection(const Document& document,int index,bool mask,bool antialiased=true,const std::atomic<bool>* cancel=nullptr){
    if(index<0||index>=int(document.layers.size()))return {};
    const auto& layer=document.layers[index];if(mask?!layer.mask:(layer.isGroup||!layer.image))return {};
    int w=mask?layer.mask->width:layer.image->width,h=mask?layer.mask->height:layer.image->height;
    checkSize(w,h);checkSize(document.width,document.height);
    if((mask?layer.mask->pixels.size():layer.image->pixels.size())!=size_t(w)*h)throw std::runtime_error("Invalid selection source.");
    Layer placement=mask?maskTransform(layer):layer;validatePlacement(placement);
    auto source=[&](int x,int y){return x>=0&&y>=0&&x<w&&y<h&&(mask?layer.mask->at(x,y)<128:layer.image->at(x,y).a>=128);};
    int left=w,top=h,right=0,bottom=0;size_t edges=0;
    for(int y=0;y<h;++y){selectionOperationCanceled(cancel);for(int x=0;x<w;++x)if(source(x,y)){
        left=std::min(left,x);top=std::min(top,y);right=std::max(right,x+1);bottom=std::max(bottom,y+1);
        edges+=!source(x,y-1)+!source(x+1,y)+!source(x,y+1)+!source(x-1,y);
        if(edges>8000000)throw std::runtime_error("That selection is too detailed to outline. Try a different Tolerance, or turn on Contiguous.");
    }}
    // Empty source is a beep/no-op upstream; off-canvas source is a real empty selection.
    if(left>=right||top>=bottom)return {};
    double dl=1e100,dt=1e100,dr=-1e100,db=-1e100;
    for(auto q:{std::make_pair(left,top),{right,top},{right,bottom},{left,bottom}}){auto p=sourceDocumentPoint(placement,q.first,q.second,w,h);dl=std::min(dl,p.first);dt=std::min(dt,p.second);dr=std::max(dr,p.first);db=std::max(db,p.second);}
    int l=std::clamp(int(std::floor(dl)),0,document.width),t=std::clamp(int(std::floor(dt)),0,document.height),r=std::clamp(int(std::ceil(dr)),0,document.width),b=std::clamp(int(std::ceil(db)),0,document.height);
    auto output=std::make_shared<SelectionMask>();SelectionMapping mapping(placement,w,h);
    auto inside=[&](double x,double y){double sx=mapping.ax*x+mapping.ay*y+mapping.tx+1e-9,sy=mapping.bx*x+mapping.by*y+mapping.ty+1e-9;
        // A legal very thin, rotated layer can map a canvas point to >INT_MAX.
        // Reject outside in floating point BEFORE conversion to pixel indices.
        return sx>=0&&sy>=0&&sx<w&&sy<h&&source(int(std::floor(sx)),int(std::floor(sy)));};
    if(l<r&&t<b)for(int ty=t/64;ty<=(b-1)/64;++ty)for(int tx=l/64;tx<=(r-1)/64;++tx){
        selectionOperationCanceled(cancel);auto tile=std::make_shared<std::array<uint16_t,4096>>();
        for(int y=std::max(t,ty*64);y<std::min(b,(ty+1)*64);++y)for(int x=std::max(l,tx*64);x<std::min(r,(tx+1)*64);++x){uint16_t bits=0;
            if(!antialiased)bits=inside(x+.5,y+.5)?0xffff:0;
            else for(int sy=0;sy<4;++sy)for(int sx=0;sx<4;++sx)if(inside(x+(sx+.5)/4,y+(sy+.5)/4))bits|=uint16_t(1<<(sy*4+sx));
            (*tile)[size_t(y-ty*64)*64+x-tx*64]=bits;
        }storeSelectionTile(*output,tx,ty,std::move(tile));
    }
    auto result=std::make_shared<PixelSelection>();result->mask=std::move(output);return result;
}
inline bool addSelectionMask(Document& document,bool revealing,const std::atomic<bool>* cancel=nullptr){
    if(document.active<0||document.active>=int(document.layers.size())||document.layers[document.active].mask)return false;
    validate(document);selectionOperationCanceled(cancel);Document next=document;auto& layer=next.layers[next.active];
    if(!document.pixelSelection)addMask(layer,revealing);
    else {
        int w=layer.image?layer.image->width:int(std::lround(layer.width)),h=layer.image?layer.image->height:int(std::lround(layer.height));checkSize(w,h);
        uint64_t total=uint64_t(w)*h;for(const auto& item:document.layers){if(item.image)total+=item.image->pixels.size();if(item.mask)total+=item.mask->pixels.size();}
        if(total>MaxSourcePixels)throw std::runtime_error("Source images exceed this computer's document pixel budget.");
        auto output=std::make_shared<GrayImage>(w,h,uint8_t(revealing?0:255));
        // Resample the selection onto the layer's OWN source grid. Preserve
        // subpixel boundaries, holes and canvas clipping under layer transforms.
        double a=layer.rotation*3.14159265358979323846/180,c=std::cos(a),s=std::sin(a);
        double ax=(layer.flipX?-1:1)*layer.width*c/w,ay=(layer.flipX?-1:1)*layer.width*s/w;
        double bx=(layer.flipY?-1:1)*-layer.height*s/h,by=(layer.flipY?-1:1)*layer.height*c/h;
        auto origin=sourceDocumentPoint(layer,0,0,w,h);const auto& selection=*document.pixelSelection;
        if(!selection.empty())for(int y=0;y<h;++y){selectionOperationCanceled(cancel);for(int x=0;x<w;++x){double hits=0;
            for(int sy=0;sy<4;++sy)for(int sx=0;sx<4;++sx){double xx=x+(sx+.5)/4,yy=y+(sy+.5)/4,dx=origin.first+ax*xx+bx*yy,dy=origin.second+ay*xx+by*yy;
                if(dx>=0&&dy>=0&&dx<document.width&&dy<document.height)hits+=selection.feather>0?selection.coverage(dx,dy):double(selection.contains(dx,dy));}
            uint8_t value=uint8_t(std::lround(hits*255/16));output->at(x,y)=revealing?value:uint8_t(255-value);
        }}
        layer.mask=std::move(output);layer.maskEnabled=true;layer.maskLinked=true;layer.maskPlacement.reset();next.pixelSelection.reset();
    }
    selectionOperationCanceled(cancel);validate(next);document=std::move(next);return true;
}
}
