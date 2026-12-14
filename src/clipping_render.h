// CPU translation of LiveMaskRenderer.swift and LiveMaskBaker (MIT).
// Included after sample/MaskSampler in core.cpp, inside namespace comp.
struct ClipPixelRenderer {
    struct Entry {
        const Layer* layer=nullptr;double cosine=1,sine=0,opacity=1;int source=-1;bool aligned=false;
        std::optional<ImageSampler> image;std::optional<MaskSampler> mask;std::vector<MaskSampler> folders;
        std::optional<AdjustmentKernel> adjustment;
        Pixel own{};uint64_t ownStamp=0,coverageStamp=0;uint8_t alpha=0;
    };
    std::vector<Entry> entries;std::vector<int> visible;std::vector<std::vector<int>> stacks;std::vector<bool> stacked;
    int originX=0,originY=0;uint64_t stamp=0;double x=0,y=0;bool pixelCenter=false;CompositeCache* cache=nullptr;int active=-1;
    explicit ClipPixelRenderer(const Document& d,CompositeCache* sourceCache=nullptr):entries(d.layers.size()),stacks(d.layers.size()),stacked(d.layers.size(),false),active(d.active){
        validateClipping(d);
        for(const auto& row:layerEntries(d)){int i=row.index;const auto& l=d.layers[i];auto& e=entries[i];e.layer=&l;e.opacity=row.opacity;e.source=layerIndex(d,l.maskSourceID);double a=l.rotation*3.141592653589793/180;e.cosine=std::cos(a);e.sine=std::sin(a);
            if(l.image)e.image.emplace(l,d.revision);if(l.mask&&l.maskEnabled)e.mask.emplace(l,d.revision);
            if(l.adjustment)e.adjustment.emplace(*l.adjustment);
            e.aligned=l.image&&l.rotation==0&&!l.flipX&&!l.flipY&&l.width==l.image->width&&l.height==l.image->height&&l.x==std::floor(l.x)&&l.y==std::floor(l.y);
            for(int p=layerIndex(d,l.parentID);p>=0;p=layerIndex(d,d.layers[p].parentID))if(d.layers[p].mask&&d.layers[p].maskEnabled)e.folders.emplace_back(d.layers[p],d.revision);
            if(row.visible&&!l.isGroup)visible.push_back(i);
        }
        // Only adjacent visible siblings sharing an unclipped base form a stack.
        for(size_t j=0;j<visible.size();++j){int base=visible[j];if(entries[base].source>=0||entries[base].adjustment)continue;
            for(size_t k=j+1;k<visible.size();++k){int child=visible[k];if(entries[child].source!=base||entries[child].layer->parentID!=entries[base].layer->parentID)break;stacks[base].push_back(child);stacked[child]=true;}}
        // Same bounded raw source cache as ordinary masks. Coverage is never cached.
        if(sourceCache&&active>=0&&entries[active].layer->image&&!entries[active].aligned){
            const auto& l=*entries[active].layer;
            if(!sourceCache->raster){auto raster=std::make_unique<Image>(d.width,d.height);
                for(int yy=0;yy<d.height;++yy)for(int xx=0;xx<d.width;++xx){point(xx+.5,yy+.5,true);raster->at(xx,yy)=raw(active);}
                sourceCache->revision=d.revision;sourceCache->width=d.width;sourceCache->height=d.height;sourceCache->layerID=l.id;sourceCache->placement=l;sourceCache->source=l.image;sourceCache->bounds={0,0,d.width,d.height};sourceCache->raster=std::move(raster);
            }cache=sourceCache;
        }
    }
    void point(double xx,double yy,bool center=false){x=xx+originX;y=yy+originY;pixelCenter=center;++stamp;}
    static Pixel attenuate(Pixel p,double a){if(a!=1)for(int c=0;c<4;++c)(&p.b)[c]=roundedByte((&p.b)[c]*a);return p;}
    Pixel raw(int i){const auto& e=entries[i];const auto& l=*e.layer;if(!l.image)return {};
        if(cache&&i==active&&pixelCenter)return cache->raster->at(int(x),int(y));
        if(e.aligned&&pixelCenter){int sx=int(x-l.x),sy=int(y-l.y);if(x<l.x||y<l.y||sx>=l.image->width||sy>=l.image->height)return {};return l.image->at(sx,sy);}
        double dx=x-l.x-l.width/2,dy=y-l.y-l.height/2,u=(e.cosine*dx+e.sine*dy)/l.width+.5,v=(-e.sine*dx+e.cosine*dy)/l.height+.5;if(l.flipX)u=1-u;if(l.flipY)v=1-v;
        if(!e.image->contains(u,v))return {};
        return e.image->at(u,v);
    }
    Pixel own(int i){auto& e=entries[i];if(e.ownStamp==stamp)return e.own;e.ownStamp=stamp;e.own={};if(e.opacity==0)return {};
        auto p=raw(i);if(e.mask)p=attenuate(p,e.mask->coverage(x,y));e.own=p;return e.own;
    }
    uint8_t coverage(int i){auto& e=entries[i];if(e.coverageStamp==stamp)return e.alpha;e.coverageStamp=stamp;auto a=own(i).a;if(e.source>=0)a=roundedByte(a*(coverage(e.source)/255.));return e.alpha=roundedByte(a*e.opacity);}
    static Pixel blendOver(Pixel dst,Pixel src,double opacity,Blend mode){
        if(mode!=Blend::Normal||opacity!=1)return over(dst,src,opacity,mode);
        if(src.a==255)return src;if(!src.a)return dst;unsigned r=255-src.a;
        for(int c=0;c<4;++c)(&dst.b)[c]=uint8_t((&src.b)[c]+((&dst.b)[c]*r+127)/255);return dst;
    }
    Pixel adjusted(int i,Pixel p,bool folders=true){
        auto& e=entries[i];if(!p.a||!e.adjustment||e.adjustment->identity||e.opacity==0)return p;
        double weight=e.opacity*(e.mask?e.mask->coverage(x,y):1);if(folders)for(const auto& folder:e.folders)weight*=folder.coverage(x,y);
        if(weight<=0)return p;auto changed=e.adjustment->apply(p,x-.5,y-.5);
        if(e.layer->blend!=Blend::Normal){auto base=p,top=changed;unsigned alpha=p.a;
            for(int c=0;c<3;++c){(&base.b)[c]=uint8_t(std::min(255u,(unsigned((&p.b)[c])*255+alpha/2)/alpha));(&top.b)[c]=uint8_t(std::min(255u,(unsigned((&changed.b)[c])*255+alpha/2)/alpha));}base.a=top.a=255;
            changed=over(base,top,1,e.layer->blend);for(int c=0;c<3;++c)(&changed.b)[c]=uint8_t((unsigned((&changed.b)[c])*alpha+127)/255);changed.a=uint8_t(alpha);
        }
        if(weight==1)return changed;
        for(int c=0;c<3;++c)(&p.b)[c]=roundedByte((&p.b)[c]+((&changed.b)[c]-(&p.b)[c])*weight);return p;
    }
    Pixel compositePixel(){Pixel result{};
        for(int i:visible){if(stacked[i])continue;auto& e=entries[i];
            if(e.adjustment){if(e.source<0)result=adjusted(i,result);continue;}
            // Unrelated layers retain the ordinary compositor's mask multiplication
            // and rounding even when another part of the document uses clipping.
            if(stacks[i].empty()&&e.source<0){double a=e.mask?e.mask->coverage(x,y):1;for(const auto& folder:e.folders)a*=folder.coverage(x,y);result=blendOver(result,attenuate(raw(i),a),e.opacity,e.layer->blend);continue;}
            auto p=own(i);
            if(!stacks[i].empty()){
                // BrushPixels.c: unpremultiply_opaque -> paint children -> restore_alpha.
                p=attenuate(p,e.opacity);unsigned a=p.a;if(!a)continue;
                if(a!=255){for(int c=0;c<3;++c)(&p.b)[c]=uint8_t(std::min(255u,(unsigned((&p.b)[c])*255+a/2)/a));p.a=255;}
                for(int child:stacks[i])p=entries[child].adjustment?adjusted(child,p,false):blendOver(p,own(child),entries[child].opacity,entries[child].layer->blend);
                if(a!=255)for(int c=0;c<3;++c)(&p.b)[c]=uint8_t(((&p.b)[c]*a+127)/255);p.a=uint8_t(a);
            }else if(e.source>=0)p=attenuate(p,coverage(e.source)/255.);
            double mask=1;for(const auto& folder:e.folders)mask*=folder.coverage(x,y);p=attenuate(p,mask);result=blendOver(result,p,stacks[i].empty()?e.opacity:1,e.layer->blend);
        }return result;
    }
};
#include "adjustment_surface.h"
static void compositeClipped(const Document& d,Image& out,PixelRect r,CompositeCache* cache){
    if(hasSpatialAdjustment(d)){compositeAdjustmentSurface(d,out,r);return;}
    // Prepare samplers/cache once. Each band has independent dependency stamps,
    // while immutable source images and lookup tables are shared read-only.
    ClipPixelRenderer prepared(d,cache);
    auto rows=[&](int first,int last){auto renderer=prepared;for(int y=first;y<last;++y)for(int x=r.left;x<r.right;++x){renderer.point(x+.5,y+.5,true);out.at(x,y)=renderer.compositePixel();}};
    unsigned available=std::thread::hardware_concurrency();int count=uint64_t(r.right-r.left)*(r.bottom-r.top)>=262144?std::clamp(int(available>2?available-2:1),1,8):1;count=std::min(count,std::max(1,(r.bottom-r.top)/32));
    std::vector<std::future<void>> work;for(int i=1;i<count;++i)work.emplace_back(std::async(std::launch::async,rows,r.top+(r.bottom-r.top)*i/count,r.top+(r.bottom-r.top)*(i+1)/count));rows(r.top,r.top+(r.bottom-r.top)/count);for(auto& task:work)task.get();
}
std::shared_ptr<Image> bakeClipping(const Document& d,int target,const std::atomic<bool>* cancel){
    if(cancel&&cancel->load())throw std::runtime_error("Operation canceled.");validate(d);if(target<0||target>=int(d.layers.size())||d.layers[target].isGroup)throw std::runtime_error("Select a pixel layer to bake clipping.");
    const auto& l=d.layers[target];if(!l.image)return nullptr;int source=layerIndex(d,l.maskSourceID);auto image=std::make_shared<Image>(*l.image);if(source<0)return image;
    auto coverageDocument=d;for(auto& item:coverageDocument.layers)if(item.effects&&item.effects->visible())item=effectrender::prepared(item,d.revision);
    ClipPixelRenderer renderer(coverageDocument);double a=l.rotation*3.141592653589793/180,c=std::cos(a),s=std::sin(a);
    for(int y=0;y<image->height;++y){if(cancel&&cancel->load())throw std::runtime_error("Operation canceled.");for(int x=0;x<image->width;++x){double u=(x+.5)/image->width,v=(y+.5)/image->height;if(l.flipX)u=1-u;if(l.flipY)v=1-v;double dx=(u-.5)*l.width,dy=(v-.5)*l.height;renderer.point(l.x+l.width/2+c*dx-s*dy,l.y+l.height/2+s*dx+c*dy);image->at(x,y)=ClipPixelRenderer::attenuate(image->at(x,y),renderer.coverage(source)/255.);}}
    return image;
}
