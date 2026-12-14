#pragma once
#include "transform_handles.h"
#include "layer_effects.h"
#include "floating_preview.h"
namespace comp {
// Immutable source/effects cache for one transform session. Warp parameters and
// output resolution stay per request; no draft raster becomes the next source.
class DistortPreview {
    FloatingTransformPreview floating_;
    uint64_t token_=0,revision_=0;std::string document_;double zoom_=0;std::map<int,Layer> effects_;
public:
    uint64_t effectsBuilds=0;
    void reset(){floating_.reset();token_=revision_=0;document_.clear();zoom_=0;effects_.clear();}
    Document render(const LayerHandleEdit& edit,double zoom,bool dragging,const std::atomic<bool>* cancel){
        if(token_!=edit.token||document_!=edit.before.id||revision_!=edit.before.revision||zoom_!=zoom){reset();token_=edit.token;document_=edit.before.id;revision_=edit.before.revision;zoom_=zoom;}int limit=0; // Full source quality while held as well as after release.
        if(edit.floating){edit.validateCorners();if(!edit.distorted())return edit.floating->original;auto warped=distort::warp(std::const_pointer_cast<Image>(edit.floating->lifted),edit.draft,*edit.corners,limit,cancel);return floating_.render(edit.floating,warped.placement,dragging,warped.image.get(),cancel);}
        if(edit.kind==HandleTargetKind::Mask)return edit.raster(limit,cancel);
        edit.validateCorners();if(!edit.distorted())return edit.before;auto next=edit.before;
        for(int index:edit.members){imageOperationCancelled(cancel);const auto& source=edit.before.layers[index];auto target=edit.distortTarget(index);
            if(!source.effects||!source.effects->visible()){next.layers[index]=distort::layer(source,target.first,target.second,limit,cancel);continue;}
            auto found=effects_.find(index);if(found==effects_.end()){auto posed=source;setLayerPlacement(posed,target.first);auto baked=dragLayerEffects(posed,edit.before.revision);found=effects_.emplace(index,std::move(baked)).first;++effectsBuilds;}
            const auto& baked=found->second;auto carried=distort::carried(baked,target.first,target.second);auto raster=distort::warp(baked.image,baked,carried,limit,cancel);
            auto shown=baked;shown.image=std::move(raster.image);static_cast<Placement&>(shown)=raster.placement;shown.shape.reset();next.layers[index]=std::move(shown);
        }validate(next);return next;
    }
};
}
