#pragma once
#include "core.h"
#include "layer_groups.h"
#include "pixel_move.h"
#include "camera_raw_rows.h"
namespace comp {
inline bool validInteractiveScale(double scale){int exponent=0;return std::isfinite(scale)&&scale>=1./4096&&scale<=1&&std::frexp(scale,&exponent)==.5;}
inline double interactiveScale(double zoom){return zoom>=1?1:std::ldexp(1.,std::clamp(int(std::ceil(std::log2(std::max(zoom,1./4096)))),-12,0));}
inline void scalePreviewPlacement(Placement& p,double scale){p.x*=scale;p.y*=scale;p.width*=scale;p.height*=scale;}
inline Image reducedPreviewFrame(const Image& image,double scale){if(!validInteractiveScale(scale))throw std::runtime_error("Invalid canvas preview scale.");int w=std::max(1,int(std::ceil(image.width*scale))),h=std::max(1,int(std::ceil(image.height*scale)));if(scale==1)return image;int step=int(std::lround(1/scale));Image out(w,h);for(int y=0;y<h;++y)for(int x=0;x<w;++x){unsigned sum[4]={},count=0;for(int yy=y*step;yy<std::min((y+1)*step,image.height);++yy)for(int xx=x*step;xx<std::min((x+1)*step,image.width);++xx){auto p=image.at(xx,yy);for(int k=0;k<4;++k)sum[k]+=(&p.b)[k];++count;}for(int k=0;k<4;++k)(&out.at(x,y).b)[k]=uint8_t((sum[k]+count/2)/count);}return out;}

inline Pixel dragSourceOver(Pixel dst,Pixel src){if(!src.a)return dst;if(src.a==255)return src;unsigned remain=255-src.a;Pixel out;out.a=uint8_t(src.a+(dst.a*remain+127)/255);for(int c=0;c<3;++c)(&out.b)[c]=uint8_t(std::min(unsigned(out.a),unsigned((&src.b)[c]))+((&dst.b)[c]*remain+127)/255);return out;}
// Reuse the unchanged background for a topmost, normally blended draft. Layers
// above it, clipping and nonnormal target blends stay on the complete compositor.
class InteractiveLayerPreview {
    std::string document_,target_;uint64_t revision_=0;bool inserted_=false;
    std::shared_ptr<Image> background_;std::unique_ptr<Image> work_,surface_;PixelRect previous_{};double scale_=1;
public:
    uint64_t backgroundBuilds=0;
    PixelRect dirty{};
    void reset(){document_.clear();background_.reset();work_.reset();surface_.reset();previous_={};}
    std::shared_ptr<Image> render(const Document& original,Layer target,bool inserted,double scale=1,std::optional<PixelRect> changed={}){
        if(!validInteractiveScale(scale))throw std::runtime_error("Invalid canvas preview scale.");
        if(!target.image||target.blend!=Blend::Normal||!target.maskSourceID.empty()||uint64_t(original.width)*original.height>8000000)return {};
        auto scene=original;if(inserted){insertLayer(scene,target);target=scene.layers[scene.active];}else scene.layers.at(size_t(layerIndex(scene,target.id)))=target;
        auto entries=layerEntries(scene);bool reached=false;for(auto row:entries){if(scene.layers[row.index].id==target.id){reached=true;continue;}if(reached&&row.visible&&row.opacity>0&&!scene.layers[row.index].isGroup)return {};}
        if(!reached)return {};int width=std::max(1,int(std::ceil(original.width*scale))),height=std::max(1,int(std::ceil(original.height*scale)));std::string key=inserted?original.active>=0?original.layers[original.active].id:std::string{}:target.id;
        bool rebuilt=!background_||document_!=original.id||revision_!=original.revision||target_!=key||inserted_!=inserted||scale_!=scale;
        if(rebuilt){
            auto base=original;if(!inserted){auto& hidden=base.layers.at(size_t(layerIndex(base,target.id)));hidden.visible=false;hidden.effects.reset();}
            background_=std::make_shared<Image>(reducedPreviewFrame(composite(base),scale));work_=std::make_unique<Image>(*background_);surface_=std::make_unique<Image>(width,height);document_=original.id;revision_=original.revision;target_=key;inserted_=inserted;scale_=scale;previous_={};++backgroundBuilds;
        }
        Document own;own.id=original.id;own.width=width;own.height=height;own.revision=original.revision;
        std::vector<Layer> ancestors;for(int p=layerIndex(original,target.parentID);p>=0;p=layerIndex(original,original.layers[p].parentID))ancestors.push_back(original.layers[p]);
        for(auto i=ancestors.rbegin();i!=ancestors.rend();++i)own.layers.push_back(*i);own.layers.push_back(target);for(auto& l:own.layers){scalePreviewPlacement(l,scale);if(l.maskPlacement)scalePreviewPlacement(*l.maskPlacement,scale);}target=own.layers.back();own.active=int(own.layers.size())-1;
        auto bounds=canvasRegion(target,{0,0,target.image->width,target.image->height},own.width,own.height);auto region=pixelmove::unite(previous_,bounds);
        if(!rebuilt&&changed){auto b=*changed;region={std::clamp(int(std::floor(b.left*scale)),0,width),std::clamp(int(std::floor(b.top*scale)),0,height),std::clamp(int(std::ceil(b.right*scale)),0,width),std::clamp(int(std::ceil(b.bottom*scale)),0,height)};}
        if(!region.empty()){compositeRegion(own,*surface_,region);cameraRawRows(region.right-region.left,region.bottom-region.top,0,[&](int first,int last){for(int y=region.top+first;y<region.top+last;++y)for(int x=region.left;x<region.right;++x)work_->at(x,y)=dragSourceOver(background_->at(x,y),surface_->at(x,y));});}
        this->dirty=rebuilt?PixelRect{0,0,own.width,own.height}:region;
        previous_=bounds;return std::make_shared<Image>(*work_);
    }
};
}
