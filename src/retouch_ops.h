#pragma once
#include "clone_ops.h"
extern "C" {
#include "../vendor/HealPixels.h"
}
namespace comp {
// MIT BrushStroke.heal, BlurTool.swift, SmudgeLiquify.swift and MetalWarp.swift.
enum class HealingMode {ContentAware,CreateTexture,ProximityMatch};
enum class SmearMode {Liquify,Blur,Smudge};
enum class RetouchKind {Healing,Blur,Replace};
struct RetouchSettings {
    RetouchKind kind=RetouchKind::Healing;HealingMode healing=HealingMode::ContentAware;
    double diameter=40,hardness=0,opacity=1,radius=5;uint32_t seed=1;
    bool valid()const{return kind>=RetouchKind::Healing&&kind<=RetouchKind::Replace&&healing>=HealingMode::ContentAware&&healing<=HealingMode::ProximityMatch&&std::isfinite(diameter)&&diameter>=1&&diameter<=2004&&std::isfinite(hardness)&&hardness>=0&&hardness<=1&&std::isfinite(opacity)&&opacity>=.01&&opacity<=1&&std::isfinite(radius)&&radius>=.5&&radius<=50;}
};
inline bool canRetouch(const Document& d,bool mask,RetouchKind kind,bool multiple=false){return canGradient(d,mask,multiple)&&(kind==RetouchKind::Blur||!mask);}
inline std::shared_ptr<const GradientRaster> retouchRaster(const Document& d,bool mask,const std::atomic<bool>* stop){
    if(!mask)return prepareGradient(d,false,stop);
    auto r=std::make_shared<GradientRaster>();r->before=d;r->original=r->layer=d.layers.at(size_t(d.active));r->mask=true;
    // Blur does not grow masks, including folder masks, as makeRasterEdit(growsMask:false).
    makeMaskEditable(r->layer);r->mapping=maskTransform(r->layer);r->width=r->layer.mask->width;r->height=r->layer.mask->height;
    uint64_t budget=uint64_t(r->width)*r->height;for(size_t i=0;i<d.layers.size();++i){if(d.layers[i].image)budget+=d.layers[i].image->pixels.size();if(int(i)!=d.active&&d.layers[i].mask)budget+=d.layers[i].mask->pixels.size();}if(budget>MaxSourcePixels)throw std::runtime_error("Retouch exceeds the image budget.");levelsCancelled(stop);return r;
}
inline CloneSample retouchBlur(const GradientRaster& r,double radius,const std::atomic<bool>* stop){
    int w=r.width,h=r.height;double perPixel=std::sqrt(std::abs(r.mapping.width*r.mapping.height/(double(w)*h)));
    double sigma=std::min(radius/std::max(1e-6,perPixel),std::max(w,h)/2.);int margin=int(std::ceil(3*sigma));
    double pw=w+2.*margin,ph=h+2.*margin,budget=std::min(double(MaxPixels),std::max(16000000.,4.*r.before.width*r.before.height));
    double fit=std::min({1.,std::sqrt(budget/(pw*ph)),MaxSide/pw,MaxSide/ph,1000./sigma});int sw=std::max(1,int(std::ceil(pw*fit))),sh=std::max(1,int(std::ceil(ph*fit)));checkSize(sw,sh);
    auto sharp=std::make_shared<Image>(sw,sh);double background=r.mask?maskBackground(*r.layer.mask):0;CloneSample source;source.source.width=w;source.source.height=h;source.source.image=r.layer.image;source.mapping.emplace(source.source);
    spatialblur::lines(sh,0,stop,[&](int first,int last){for(int y=first;y<last;++y){levelsCancelled(stop);for(int x=0;x<sw;++x){double sx=(x+.5)*pw/sw-margin,sy=(y+.5)*ph/sh-margin;Pixel p{};if(r.mask){auto gray=resizepixels::byte(resizepixels::sampleChannel(sx,sy,w,h,ResizeSampling::Smooth,[&](int a,int b){return double(r.layer.mask->at(a,b));}));if(sx<0||sy<0||sx>=w||sy>=h)gray=uint8_t(background);p={gray,gray,gray,255};}else p=source.at(sx,sy);sharp->at(x,y)=p;}}});
    auto soft=spatialblur::gaussian(*sharp,std::max(.001,sigma*fit),stop);
    if(r.mask)for(auto& p:soft->pixels){auto gray=uint8_t(std::clamp(std::lround(p.r+background*(1-p.a/255.)),0L,255L));p={gray,gray,gray,255};}
    Layer placed=r.mapping;placed.width*=pw/w;placed.height*=ph/h;auto center=sourceDocumentPoint(r.mapping,w/2.,h/2.,w,h);placed.x=center.first-placed.width/2;placed.y=center.second-placed.height/2;placed.image=soft;
    return {placed,{},resizepixels::Map(placed)};
}
inline Pixel retouchMix(Pixel a,Pixel b,double t){for(int c=0;c<4;++c)(&a.b)[c]=uint8_t(std::lround((&a.b)[c]+((&b.b)[c]-(&a.b)[c])*t));return a;}
class RasterRetouch {
    std::shared_ptr<const GradientRaster> raster_;RetouchSettings settings_;Layer marks_;StrokeCoverage coverage_;std::optional<CloneSample> sample_;
    std::optional<BrushPoint> previous_;PixelRect dirty_{};
public:
    Layer working;
    RasterRetouch(const Document& d,bool mask,const RetouchSettings& settings,const std::atomic<bool>* stop=nullptr):raster_(retouchRaster(d,mask,stop)),settings_(settings),marks_(raster_->mapping),coverage_(marks_,1,settings.hardness),working(raster_->layer){
        if(!settings.valid()||!canRetouch(d,mask,settings.kind))throw std::runtime_error("Select one visible pixel layer or a supported enabled mask.");
        marks_.image.reset();marks_.isGroup=false;marks_.mask=std::make_shared<GrayImage>(raster_->width,raster_->height,uint8_t(0));marks_.maskPlacement=static_cast<const Placement&>(raster_->mapping);coverage_.base=marks_;marks_.mask=std::make_shared<GrayImage>(*marks_.mask);coverage_.fixedMaskGrid=true;
        if(mask)working.mask=std::make_shared<GrayImage>(*raster_->layer.mask);else working.image=std::make_shared<Image>(*raster_->layer.image);
        if(settings.kind==RetouchKind::Blur)sample_=retouchBlur(*raster_,settings.radius,stop);
    }
    const GradientRaster& raster()const{return *raster_;}const GrayImage& marks()const{return *marks_.mask;}PixelRect dirty()const{return dirty_;}
    void replacement(CloneSample sample){sample_=std::move(sample);}
    PixelRect append(BrushPoint p,const std::atomic<bool>* stop=nullptr){
        if(!std::isfinite(p.x)||!std::isfinite(p.y)||std::max(std::abs(p.x),std::abs(p.y))>1000000)throw std::runtime_error("Invalid retouch point.");
        auto a=previous_.value_or(p);previous_=p;auto changed=strokeMask(marks_,a.x,a.y,p.x,p.y,settings_.diameter/2,255,&coverage_);if(changed.empty())return changed;dirty_=pixelmove::unite(dirty_,changed);
        for(int y=changed.top;y<changed.bottom;++y){levelsCancelled(stop);for(int x=changed.left;x<changed.right;++x){auto point=sourceDocumentPoint(raster_->mapping,x+.5,y+.5,raster_->width,raster_->height);double amount=marks_.mask->at(x,y)/255.;if(point.first<0||point.second<0||point.first>=raster_->before.width||point.second>=raster_->before.height){marks_.mask->at(x,y)=0;amount=0;}amount*=pixelSelectionCoverage(raster_->before.pixelSelection.get(),point.first,point.second,raster_->before.width,raster_->before.height);
            if(raster_->mask){auto old=raster_->layer.mask->at(x,y);double gray=sample_?sample_->at(point.first,point.second).r:old;working.mask->at(x,y)=uint8_t(std::lround(old+(gray-old)*amount*settings_.opacity));}
            else{auto old=raster_->layer.image->at(x,y);auto paint=settings_.kind==RetouchKind::Healing?Pixel{31,31,31,255}:sample_->at(point.first,point.second);working.image->at(x,y)=settings_.kind==RetouchKind::Replace?retouchMix(old,paint,amount):over(old,paint,amount*(settings_.kind==RetouchKind::Healing?.45:settings_.opacity),Blend::Normal);}
        }}if(raster_->mask)++working.mask->contentVersion;else ++working.image->contentVersion;return changed;
    }
    Layer finish(const std::atomic<bool>* stop=nullptr){
        levelsCancelled(stop);auto& r=*raster_;
        if(settings_.kind==RetouchKind::Healing&&!dirty_.empty()){
            long bounds[4]{};heal_coverage_bounds(marks_.mask->pixels.data(),r.width,r.height,r.width,bounds);if(bounds[2]>bounds[0]&&bounds[3]>bounds[1]){
                double reach=(std::max(bounds[2]-bounds[0],bounds[3]-bounds[1])+32)*3.2;
                int l=int(std::max(0.,std::floor(bounds[0]-reach))),t=int(std::max(0.,std::floor(bounds[1]-reach))),rr=int(std::min(double(r.width),std::ceil(bounds[2]+reach))),bb=int(std::min(double(r.height),std::ceil(bounds[3]+reach)));Image patch(rr-l,bb-t);GrayImage mask(rr-l,bb-t,0);
                for(int y=0;y<patch.height;++y){levelsCancelled(stop);for(int x=0;x<patch.width;++x){auto p=r.layer.image->at(x+l,y+t);std::swap(p.r,p.b);patch.at(x,y)=p;mask.at(x,y)=marks_.mask->at(x+l,y+t);}}
                levelsCancelled(stop);if(spot_heal(reinterpret_cast<uint8_t*>(patch.pixels.data()),mask.pixels.data(),patch.width,patch.height,size_t(patch.width)*4,float(settings_.opacity),int(settings_.healing),settings_.seed))throw std::runtime_error("Retouch exceeds the image budget.");levelsCancelled(stop);
                working.image=std::make_shared<Image>(*r.layer.image);
                for(int y=0;y<patch.height;++y){levelsCancelled(stop);for(int x=0;x<patch.width;++x){auto p=patch.at(x,y);std::swap(p.r,p.b);auto point=sourceDocumentPoint(r.mapping,x+l+.5,y+t+.5,r.width,r.height);double clip=pixelSelectionCoverage(r.before.pixelSelection.get(),point.first,point.second,r.before.width,r.before.height);working.image->at(x+l,y+t)=retouchMix(r.layer.image->at(x+l,y+t),p,clip);}}
            }else working=r.layer;
        }
        bool same=r.mask?working.mask->pixels==r.layer.mask->pixels:!std::memcmp(working.image->pixels.data(),r.layer.image->pixels.data(),working.image->pixels.size()*4);
        if(same)return r.original;return r.mask?working:spatialblur::trimmed(working,r.original,stop);
    }
};

// MetalWarp's displacement-field algorithm on CPU, rather than repeated image
// resampling in the Swift CPU fallback. Sparse 64px offset tiles bound idle memory.
class RetouchWarp {
    struct Offset {float x=0,y=0;};
    std::map<std::pair<int,int>,std::vector<Offset>> offsets_;std::vector<Offset> scratch_;std::vector<std::array<float,4>> carried_;
    std::optional<BrushPoint> previous_;SmearMode mode_;double diameter_,hardness_,strength_;std::shared_ptr<Image> original_;
    Offset offset(int x,int y)const{auto i=offsets_.find({x/64,y/64});return i==offsets_.end()?Offset{}:i->second[size_t(y%64)*64+x%64];}
    void store(int x,int y,Offset p){auto& tile=offsets_[{x/64,y/64}];if(tile.empty())tile.resize(64*64);tile[size_t(y%64)*64+x%64]=p;}
    float weight(float u)const{if(u>=1)return 0;if(u<=hardness_)return 1;float t=(1-u)/(1-float(hardness_));return t*t*(3-2*t);}
    Pixel sampleOriginal(float x,float y)const{int w=image->width,h=image->height;x=std::clamp(x,0.f,float(w-1));y=std::clamp(y,0.f,float(h-1));int ix=int(x),iy=int(y),jx=std::min(ix+1,w-1),jy=std::min(iy+1,h-1);float fx=x-ix,fy=y-iy;Pixel out;for(int c=0;c<4;++c){float a=(&original_->at(ix,iy).b)[c],b=(&original_->at(jx,iy).b)[c],d=(&original_->at(ix,jy).b)[c],e=(&original_->at(jx,jy).b)[c];(&out.b)[c]=uint8_t(std::clamp(std::lround((a+(b-a)*fx)*(1-fy)+(d+(e-d)*fx)*fy),0L,255L));}return out;}
    void dab(BrushPoint a,BrushPoint b){
        int radius=int(std::ceil(diameter_/2)),cx=int(std::round(b.x)),cy=int(std::round(b.y)),w=image->width,h=image->height,side=2*radius+1;float mx=float((b.x-a.x)*strength_),my=float((b.y-a.y)*strength_);
        int margin=int(std::ceil(std::max(std::abs(mx),std::abs(my))))+2,l=std::max(0,cx-radius-margin),t=std::max(0,cy-radius-margin),r=std::min(w,cx+radius+margin+1),bottom=std::min(h,cy+radius+margin+1),cw=r-l,ch=bottom-t;
        if(cw<=0||ch<=0)return;
        if(mode_==SmearMode::Liquify){scratch_.resize(size_t(cw)*ch);for(int y=0;y<ch;++y)for(int x=0;x<cw;++x)scratch_[size_t(y)*cw+x]=offset(x+l,y+t);}
        for(int dy=-radius;dy<=radius;++dy){int y=cy+dy;if(y<0||y>=h)continue;for(int dx=-radius;dx<=radius;++dx){int x=cx+dx;if(x<0||x>=w)continue;float amount=weight(std::sqrt(float(dx*dx+dy*dy))/float(diameter_/2));if(amount<=0)continue;
            if(mode_==SmearMode::Smudge){auto& held=carried_[size_t(dy+radius)*side+dx+radius];auto& p=image->at(x,y);for(int c=0;c<4;++c){float painted=(&p.b)[c]+(held[size_t(c)]-(&p.b)[c])*amount*float(strength_);(&p.b)[c]=uint8_t(std::clamp(std::lround(painted),0L,255L));held[size_t(c)]=painted;}}
            else{float sx=std::clamp(x-l-mx*amount,0.f,float(cw-1)),sy=std::clamp(y-t-my*amount,0.f,float(ch-1));int ix=int(sx),iy=int(sy),jx=std::min(ix+1,cw-1),jy=std::min(iy+1,ch-1);float fx=sx-ix,fy=sy-iy;auto aa=scratch_[size_t(iy)*cw+ix],ab=scratch_[size_t(iy)*cw+jx],ba=scratch_[size_t(jy)*cw+ix],bb=scratch_[size_t(jy)*cw+jx];Offset moved{(aa.x+(ab.x-aa.x)*fx)*(1-fy)+(ba.x+(bb.x-ba.x)*fx)*fy-mx*amount,(aa.y+(ab.y-aa.y)*fx)*(1-fy)+(ba.y+(bb.y-ba.y)*fx)*fy-my*amount};store(x,y,moved);image->at(x,y)=sampleOriginal(x+moved.x,y+moved.y);}
        }}dirty=pixelmove::unite(dirty,{std::max(0,cx-radius),std::max(0,cy-radius),std::min(w,cx+radius+1),std::min(h,cy+radius+1)});
    }
public:
    std::shared_ptr<Image> image;std::vector<BrushPoint> points;PixelRect dirty{};
    Pixel originalPixel(int x,int y)const{return original_->at(x,y);}
    RetouchWarp(const Document& d,SmearMode mode,double diameter,double hardness,double strength,const std::atomic<bool>* stop=nullptr):mode_(mode),diameter_(std::max(2.,diameter)),hardness_(std::clamp(hardness,0.,.98)),strength_(std::clamp(strength,.01,1.)){
        if(!canRetouch(d,false,RetouchKind::Replace)||!d.layers[d.active].image||mode==SmearMode::Blur||!std::isfinite(diameter)||diameter<1||diameter>2000||!std::isfinite(hardness)||!std::isfinite(strength))throw std::runtime_error("Smudge and Liquify need one visible image layer.");
        checkSize(d.width,d.height);image=std::make_shared<Image>(d.width,d.height);CloneSample source{d.layers[d.active],{},resizepixels::Map(d.layers[d.active])};spatialblur::lines(d.height,0,stop,[&](int first,int last){for(int y=first;y<last;++y){levelsCancelled(stop);for(int x=0;x<d.width;++x)image->at(x,y)=source.at(x+.5,y+.5);}});original_=std::make_shared<Image>(*image);
    }
    void append(BrushPoint p,const std::atomic<bool>* stop=nullptr){
        dirty={};
        if(!std::isfinite(p.x)||!std::isfinite(p.y)||std::max(std::abs(p.x),std::abs(p.y))>1000000)throw std::runtime_error("Invalid retouch point.");
        if(!previous_){previous_=p;if(mode_==SmearMode::Smudge){int r=int(std::ceil(diameter_/2)),side=2*r+1,cx=int(std::round(p.x)),cy=int(std::round(p.y));carried_.assign(size_t(side)*side,{});for(int dy=-r;dy<=r;++dy)for(int dx=-r;dx<=r;++dx){int x=cx+dx,y=cy+dy;if(x<0||y<0||x>=image->width||y>=image->height)continue;auto color=image->at(x,y);for(int c=0;c<4;++c)carried_[size_t(dy+r)*side+dx+r][size_t(c)]=(&color.b)[c];}}return;}
        auto from=*previous_;double distance=std::hypot(p.x-from.x,p.y-from.y),spacing=std::max(1.,diameter_*(mode_==SmearMode::Smudge?.005:.025));if(distance<spacing)return;int count=int(std::ceil(distance/spacing));if(count>100000)throw std::runtime_error("Retouch exceeds the image budget.");auto last=from;for(int i=1;i<=count;++i){levelsCancelled(stop);BrushPoint next{from.x+(p.x-from.x)*i/count,from.y+(p.y-from.y)*i/count};dab(last,next);points.push_back(next);last=next;}previous_=p;++image->contentVersion;
    }
    Layer finish(const Document& before,const std::atomic<bool>* stop=nullptr)const{
        if(points.empty())return before.layers[before.active];RetouchSettings settings;settings.kind=RetouchKind::Replace;settings.diameter=diameter_+4;settings.hardness=1;RasterRetouch stroke(before,false,settings,stop);Layer source;source.width=before.width;source.height=before.height;source.image=image;stroke.replacement({source,{},resizepixels::Map(source)});
        std::optional<BrushPoint> kept;for(size_t i=0;i<points.size();++i){auto p=points[i];if(kept&&i+1<points.size()&&std::hypot(p.x-kept->x,p.y-kept->y)<std::max(1.,diameter_*.05))continue;stroke.append(p,stop);kept=p;}return stroke.finish(stop);
    }
};
}
