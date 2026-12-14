#pragma once
#include "floating_transform.h"
#include "interactive_preview.h"
#include "layer_effects.h"
#include "camera_raw_rows.h"
namespace comp {
// Worker-owned, stable source-grid preview. Only floating pixels are resampled
// per frame; immutable hole/mask reductions and unchanged canvas pixels persist.
class FloatingTransformPreview {
    std::shared_ptr<const FloatingTransform> source_;
    std::shared_ptr<const Image> hole_;std::shared_ptr<GrayImage> mask_;
    PixelRect lastBounds_{},previous_{};int step_=0;bool wasOriginal_=true;
    static bool equal(PixelRect a,PixelRect b){return a.left==b.left&&a.top==b.top&&a.right==b.right&&a.bottom==b.bottom;}
    static PixelRect gridBox(const FloatingTransform& f,const Placement& p){
        const auto& source=f.original.layers[f.original.active];resizepixels::Map map(source);double l=1e30,t=1e30,r=-1e30,b=-1e30;
        for(double x:{0.,1.})for(double y:{0.,1.}){auto at=sourceDocumentPoint(p,x,y,1,1);double u,v;map.unit(at.first,at.second,u,v);u*=source.image->width;v*=source.image->height;l=std::min(l,u);r=std::max(r,u);t=std::min(t,v);b=std::max(b,v);}
        return {int(std::floor(pixelmove::snap(l))),int(std::floor(pixelmove::snap(t))),int(std::ceil(pixelmove::snap(r))),int(std::ceil(pixelmove::snap(b)))};
    }
public:
    uint64_t baseBuilds=0,sampledPixels=0;std::optional<PixelRect> changed;
    void reset(){source_.reset();hole_.reset();mask_.reset();step_=0;wasOriginal_=true;previous_={};changed.reset();}
    Document render(std::shared_ptr<const FloatingTransform> f,const Placement& draft,bool dragging=false,const Image* warped=nullptr,const std::atomic<bool>* cancel=nullptr){
        changed.reset();sampledPixels=0;if(source_!=f){reset();source_=f;}
        imageOperationCancelled(cancel);const auto& lifted=warped?*warped:*f->lifted;
        if(!warped&&samePlacement(f->placement,draft)){wasOriginal_=true;return f->original;}
        const auto& source=f->original.layers[f->original.active];auto bounds=floatingpixels::extent(*f,draft);int step=1; // Drag and release use the same original source grid.
        bool rebuilt=step_!=step||!hole_;
        if(rebuilt){
            step_=step;hole_=step==1?f->holed:std::make_shared<Image>(reducedPreviewFrame(*f->holed,1./step));mask_.reset();++baseBuilds;
            if(source.mask&&!source.maskPlacement){mask_=std::make_shared<GrayImage>(hole_->width,hole_->height,uint8_t(255));for(int y=0;y<mask_->height;++y)for(int x=0;x<mask_->width;++x){double xx=(x+.5)*step,yy=(y+.5)*step;if(xx<source.image->width&&yy<source.image->height)mask_->at(x,y)=resizepixels::byte(resizepixels::sampleChannel(xx*source.mask->width/source.image->width,yy*source.mask->height/source.image->height,source.mask->width,source.mask->height,LayerSampling::Smooth,[&](int a,int b){return double(source.mask->at(a,b));}));}}
        }
        // Snap the PROXY envelope to the same integer reduction lattice on all
        // frames. Resizing its bounds must not resample unchanged source pixels.
        bounds={int(std::floor(double(bounds.left)/step))*step,int(std::floor(double(bounds.top)/step))*step,int(std::ceil(double(bounds.right)/step))*step,int(std::ceil(double(bounds.bottom)/step))*step};
        int w=(bounds.right-bounds.left)/step,h=(bounds.bottom-bounds.top)/step;
        auto image=std::make_shared<Image>(w,h);int left=bounds.left/step,top=bounds.top/step;
        auto copyBase=[&](auto& target,const auto& base){for(int y=0;y<target.height;++y){int yy=y+top;if(yy<0||yy>=base.height)continue;int a=std::max(0,-left),b=std::min(target.width,base.width-left);if(a<b)std::copy_n(&base.pixels[size_t(yy)*base.width+left+a],b-a,&target.pixels[size_t(y)*target.width+a]);}};
        copyBase(*image,*hole_);
        auto region=gridBox(*f,draft);PixelRect affected{std::max(0,int(std::floor(double(region.left-bounds.left)/step))),std::max(0,int(std::floor(double(region.top-bounds.top)/step))),std::min(w,int(std::ceil(double(region.right-bounds.left)/step))),std::min(h,int(std::ceil(double(region.bottom-bounds.top)/step)))};
        resizepixels::Map map(draft);auto toFloat=FloatingAffine::from([&](double x,double y){auto p=sourceDocumentPoint(source,x,y,source.image->width,source.image->height);double u,v;map.unit(p.first,p.second,u,v);return std::pair<double,double>{u*lifted.width,v*lifted.height};});
        (void)dragging;auto mode=draft.sampling;
        sampledPixels=uint64_t(std::max(0,affected.right-affected.left))*std::max(0,affected.bottom-affected.top);
        cameraRawRows(std::max(0,affected.right-affected.left),std::max(0,affected.bottom-affected.top),0,[&](int first,int last){for(int y=affected.top+first;y<affected.top+last;++y){imageOperationCancelled(cancel);for(int x=affected.left;x<affected.right;++x){auto at=toFloat.point(bounds.left+(x+.5)*step,bounds.top+(y+.5)*step);auto s=floatingpixels::sample(lifted,at.first,at.second,mode);if(!s.a)continue;auto& p=image->at(x,y);for(int k=0;k<4;++k)(&p.b)[k]=uint8_t(std::min(255,int((&s.b)[k])+(int((&p.b)[k])*(255-s.a)+127)/255));}}});
        Document next=f->original;auto& target=next.layers[next.active];static_cast<Placement&>(target)=pixelmove::placement(source,bounds);target.image=std::move(image);target.shape.reset();
        if(warped&&step>1&&source.effects){auto effects=std::make_shared<LayerEffects>(*source.effects);for(auto& effect:effects->items)if(effect){effect->size/=step;effect->distance/=step;effect->blur/=step;}target.effects=std::move(effects);}
        if(source.mask&&!source.maskPlacement&&(step!=1||!equal(bounds,{0,0,source.image->width,source.image->height}))){auto grown=std::make_shared<GrayImage>(w,h,uint8_t(255));copyBase(*grown,*mask_);target.mask=std::move(grown);}
        if(!rebuilt&&!wasOriginal_&&equal(bounds,lastBounds_)&&!source.effects){
            auto dirty=pixelmove::unite(pixelmove::unite(region,previous_),gridBox(*f,f->placement));int support=8*step;
            dirty={dirty.left-support,dirty.top-support,dirty.right+support,dirty.bottom+support};changed=canvasRegion(source,dirty,next.width,next.height);
        }
        lastBounds_=bounds;previous_=region;wasOriginal_=false;validate(next);return next;
    }
};
}
