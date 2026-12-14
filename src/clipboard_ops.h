#pragma once
#include "selection_copy_ops.h"
#include "selection_edits.h"
#include "layer_groups.h"
namespace comp {
struct ClipboardPixels {std::shared_ptr<const Image> image;int x=0,y=0;};
struct ClipboardCache {uint64_t sequence=0;std::optional<ClipboardPixels> pixels;std::string document;std::set<std::string> roots;};
inline bool canCopyPixels(const Document& d,bool mask){
    if(d.active<0||d.active>=int(d.layers.size())||(d.pixelSelection&&d.pixelSelection->empty()))return false;
    const auto& l=d.layers[d.active];return mask?bool(l.mask):!l.isGroup&&bool(l.image);
}
inline std::optional<SelectionBox> selectionCopyRegion(const Document& d){
    if(d.pixelSelection&&d.pixelSelection->empty())return {};auto b=d.pixelSelection?d.pixelSelection->coverageBounds():SelectionBox{0,0,d.width,d.height};
    b={std::clamp(b.left,0,d.width),std::clamp(b.top,0,d.height),std::clamp(b.right,0,d.width),std::clamp(b.bottom,0,d.height)};if(b.empty())return {};return b;
}
inline std::optional<ClipboardPixels> renderClipboardPixels(const Document& d,bool mask,bool merged,const std::atomic<bool>* cancel=nullptr){
    validate(d);selectionOperationCanceled(cancel);mask=mask&&!merged;if(!merged&&!canCopyPixels(d,mask))return {};if(merged&&std::none_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return bool(l.image);}))return {};auto box=selectionCopyRegion(d);if(!box)return {};
    const auto b=*box;auto output=std::make_shared<Image>(b.right-b.left,b.bottom-b.top);std::optional<Image> compositeImage;
    if(merged)compositeImage=composite(d);else *output=renderLayerPixels(d.layers[d.active],{b.left,b.top,b.right,b.bottom},mask,d.revision,cancel);selectionOperationCanceled(cancel);
    for(int y=b.top;y<b.bottom;++y){selectionOperationCanceled(cancel);for(int x=b.left;x<b.right;++x){Pixel pixel{};
        if(merged)pixel=compositeImage->at(x,y);
        else pixel=output->at(x-b.left,y-b.top);
        double coverage=pixelSelectionCoverage(d.pixelSelection.get(),x+.5,y+.5,d.width,d.height);for(int k=0;k<4;++k)(&pixel.b)[k]=resizepixels::byte((&pixel.b)[k]*coverage);output->at(x-b.left,y-b.top)=pixel;
    }}selectionOperationCanceled(cancel);return ClipboardPixels{output,b.left,b.top};
}
inline bool pasteClipboardPixels(Document& d,const ClipboardPixels& clip,bool originalPosition,const std::wstring& name){
    validate(d);if(!clip.image)return false;checkSize(clip.image->width,clip.image->height);Document next=d;Layer layer;layer.id=newID();layer.name=name;layer.width=clip.image->width;layer.height=clip.image->height;
    layer.x=originalPosition?clip.x:std::floor((d.width-layer.width)/2);layer.y=originalPosition?clip.y:std::floor((d.height-layer.height)/2);
    layer.image=std::make_shared<Image>(*clip.image);insertLayer(next,std::move(layer));next.pixelSelection.reset();validate(next);d=std::move(next);return true;
}
inline LayerSelection pasteClipboardLayers(Document& d,const ClipboardCache& cache,const std::wstring& suffix){
    if(cache.document!=d.id)return {};std::set<std::string> ids;for(const auto& id:cache.roots)if(layerIndex(d,id)>=0)ids.insert(id);if(ids.empty())return {};
    return duplicateSelectedLayers(d,ids,suffix);
}
}
