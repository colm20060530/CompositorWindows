#pragma once
#include "selection_mask_ops.h"
#include "image_ops.h"
namespace comp {
// SelectionClipboard.swift renderSelectedPixels / addPixelLayer (MIT).
// CGContext draw is replaced with the existing Windows premultiplied sampler.
// Copy raw active-layer pixels, ignoring visibility, opacity and raster masks.
inline bool layerViaSelectionCopy(Document& document,bool mask,const std::wstring& name,const std::atomic<bool>* cancel=nullptr){
    validate(document);selectionOperationCanceled(cancel);
    if(!document.pixelSelection||document.pixelSelection->empty()||document.active<0)return false;
    const auto& source=document.layers[document.active];if(source.isGroup|| (mask?!source.mask:!source.image))return false;
    auto b=document.pixelSelection->coverageBounds();int dx=0,dy=0;
    int left=std::clamp(b.left+dx,0,document.width),top=std::clamp(b.top+dy,0,document.height);
    int right=std::clamp(b.right+dx,0,document.width),bottom=std::clamp(b.bottom+dy,0,document.height);
    // Boolean subtraction can retain conservative bounds: tighten the actual
    // coverage, including holes, before allocating the new source image.
    int l=right,t=bottom,r=left,h=top;
    for(int y=top;y<bottom;++y){selectionOperationCanceled(cancel);for(int x=left;x<right;++x)if(document.pixelSelection->coverage(x+.5,y+.5)>0){l=std::min(l,x);t=std::min(t,y);r=std::max(r,x+1);h=std::max(h,y+1);}}
    if(l>=r||t>=h)return false;checkSize(r-l,h-t);
    uint64_t budget=uint64_t(r-l)*(h-t);for(const auto& item:document.layers){if(item.image)budget+=item.image->pixels.size();if(item.mask)budget+=item.mask->pixels.size();}
    if(budget>MaxSourcePixels)throw std::runtime_error("Source images exceed this computer's document pixel budget.");
    if(document.layers.size()>=10000)throw std::runtime_error("Too many layers.");
    Layer copied;copied.id=newID();copied.name=name;copied.x=l;copied.y=t;copied.width=r-l;copied.height=h-t;copied.image=std::make_shared<Image>(renderLayerPixels(source,{l,t,r,h},mask,document.revision,cancel));
    for(int y=t;y<h;++y){selectionOperationCanceled(cancel);for(int x=l;x<r;++x){
        double coverage=document.pixelSelection->coverage(x+.5,y+.5);auto& pixel=copied.image->at(x-l,y-t);
        for(int k=0;k<4;++k)(&pixel.b)[k]=resizepixels::byte((&pixel.b)[k]*coverage);
    }}
    selectionOperationCanceled(cancel);Document next=document;insertLayer(next,std::move(copied));next.pixelSelection.reset();validate(next);document=std::move(next);return true;
}
}
