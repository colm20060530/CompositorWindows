#include "core.h"
#include "downsample.h"
#include "shape_ops.h"
#include "text_model.h"
#include "appearance_input.h"
#include "blend_math.h"
#include "camera_raw_rows.h"
#include "layer_groups.h"
#include "pixel_selection.h"
#include "adjustment_ops.h"
#include "layer_effects.h"
#include <windows.h>
#include <objbase.h>
#include <mutex>
#include <unordered_set>
#include <intrin.h>
extern "C" {
#include "../vendor/LevelsPixels.h"
}
namespace comp {
bool hasDownsampleAvx2(){static const bool available=[](){int r[4]{};__cpuid(r,0);if(r[0]<7)return false;__cpuidex(r,1,0);if((r[2]&(1<<27))==0||(r[2]&(1<<28))==0)return false;if((_xgetbv(0)&6)!=6)return false;__cpuidex(r,7,0);return (r[1]&(1<<5))!=0;}();return available;}
const uint64_t MaxSourcePixels=[](){MEMORYSTATUSEX memory{};memory.dwLength=sizeof(memory);return sourcePixelBudgetForMemory(GlobalMemoryStatusEx(&memory)?memory.ullTotalPhys:0);}();
uint64_t documentSourcePixels(const Document& d){
    uint64_t total=0;for(const auto& l:d.layers){if(l.image){checkSize(l.image->width,l.image->height);total+=uint64_t(l.image->width)*l.image->height;}if(l.mask){checkSize(l.mask->width,l.mask->height);total+=uint64_t(l.mask->width)*l.mask->height;}}return total;
}
uint64_t remainingSourcePixels(const Document& d,uint64_t limit){auto used=documentSourcePixels(d);if(used>limit)throw std::runtime_error("Source images exceed this computer's document pixel budget.");return limit-used;}
const char* BlendNames[BlendCount] = {"Normal", "Darken", "Multiply", "Color Burn", "Linear Burn",
    "Lighten", "Screen", "Color Dodge", "Linear Dodge (Add)", "Overlay", "Soft Light", "Hard Light",
    "Vivid Light", "Linear Light", "Pin Light", "Hard Mix", "Difference", "Exclusion", "Subtract", "Divide",
    "Hue", "Saturation", "Color", "Luminosity"};
void checkSize(int w, int h) {
    if (w < 1 || h < 1 || w > MaxSide || h > MaxSide || uint64_t(w)*h > MaxPixels)
        throw std::runtime_error("Image exceeds the preview limit: 30,000 per side / 200 million pixels.");
}
Image::Image(int w, int h): width(w), height(h) { checkSize(w,h); pixels.resize(size_t(w)*h); }
GrayImage::GrayImage(int w,int h,uint8_t value):width(w),height(h){checkSize(w,h);pixels.assign(size_t(w)*h,value);}
std::string newID() {
    GUID g; if (FAILED(CoCreateGuid(&g))) throw std::runtime_error("Cannot create project identifier.");
    wchar_t s[40]; StringFromGUID2(g,s,40);
    std::string r; for (int i=1;i<37;++i) r.push_back(char(s[i])); return r;
}
void validatePlacement(const Placement& p){
    if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.width)||!std::isfinite(p.height)||!std::isfinite(p.rotation)||std::abs(p.x)>1000000||std::abs(p.y)>1000000||p.width<.01||p.height<.01||p.width>1000000||p.height>1000000||std::abs(p.rotation)>360000||int(p.sampling)<0||int(p.sampling)>2)throw std::runtime_error("Invalid layer transform or opacity.");
}
bool samePlacement(const Placement& a,const Placement& b){return a.x==b.x&&a.y==b.y&&a.width==b.width&&a.height==b.height&&a.rotation==b.rotation&&a.flipX==b.flipX&&a.flipY==b.flipY;}
Layer maskTransform(const Layer& l){Layer p;static_cast<Placement&>(p)=l.maskPlacement.value_or(static_cast<const Placement&>(l));return p;}
void setMaskPlacement(Layer& l,const Placement& p){
    validatePlacement(p);if(!l.mask)throw std::runtime_error("Select a layer with a mask.");
    l.maskPlacement=sameTransform(p,l)?std::nullopt:std::optional<Placement>(p);
}
// LayerMask.placement(movingLayer:to:) and LayerTransform.following (MIT).
void setLayerPlacement(Layer& l,const Placement& p){
    validatePlacement(p);if(samePlacement(l,p)&&l.sampling==p.sampling)return;
    auto placement=l.maskPlacement;
    if(l.mask&&!samePlacement(l,p)){
        if(l.mask->width==1&&l.mask->height==1)placement.reset();
        else if(l.maskLinked){if(placement){Layer to;static_cast<Placement&>(to)=p;placement=static_cast<Placement>(followingTransform(maskTransform(l),l,to));}}
        else if(!placement)placement=static_cast<const Placement&>(l);
        if(placement&&sameTransform(*placement,p))placement.reset();
    }
    static_cast<Placement&>(l)=p;l.maskPlacement=placement;
}
void validateGuides(const std::vector<CanvasGuide>& guides){
    if(guides.size()>1000)throw std::runtime_error("A document can contain at most 1000 guides.");
    std::set<std::string> ids;for(const auto& g:guides){bool valid=g.id.size()==36;std::string canonical=g.id;
        for(size_t i=0;i<g.id.size()&&valid;++i){char c=g.id[i];if(i==8||i==13||i==18||i==23)valid=c=='-';else valid=(c>='0'&&c<='9')||(c>='A'&&c<='F')||(c>='a'&&c<='f');if(c>='a'&&c<='f')canonical[i]=char(c-'a'+'A');}
        if(!valid||!ids.insert(canonical).second||(g.axis!=GuideAxis::Horizontal&&g.axis!=GuideAxis::Vertical)||!std::isfinite(g.position)||std::abs(g.position)>1000000)throw std::runtime_error("Invalid guide identity, axis or position.");
    }
}
void validate(const Document& d) {
    validateGuides(d.guides);
    validateHierarchy(d);validateClipping(d);
    checkSize(d.width,d.height);
    if (d.layers.size()>256 || !std::isfinite(d.resolution) || d.resolution<1 || d.resolution>9600)
        throw std::runtime_error("Invalid document or more than 256 layers.");
    uint64_t total=0;
    for(const auto& l:d.layers) {
        if(int(l.blend)<0||int(l.blend)>=BlendCount)throw std::runtime_error("Unsupported blend mode: invalid identifier");
        if (!std::isfinite(l.x)||!std::isfinite(l.y)||!std::isfinite(l.width)||!std::isfinite(l.height)||
            !std::isfinite(l.rotation)||!std::isfinite(l.opacity)||std::abs(l.x)>1000000||std::abs(l.y)>1000000||
            l.width<.01||l.height<.01||l.width>1000000||l.height>1000000||std::abs(l.rotation)>360000||l.opacity<0||l.opacity>1)
            throw std::runtime_error("Invalid layer transform or opacity.");
        if(l.shape&&(!validShapeStyle(l.shape->style)||!l.shape->image||l.isGroup||!l.image))throw std::runtime_error("Invalid shape size or style.");
        if(l.text&&(!textStyleValid(l.text->style)||!l.text->image||!l.image||l.isGroup||l.shape||l.adjustment))throw std::runtime_error("Invalid text style or character ranges.");
        if(l.adjustment&&(!l.adjustment->valid()||l.isGroup||l.image||l.shape||l.text))throw std::runtime_error("Invalid adjustment layer.");
        validateEffects(l);
        if(l.image) { checkSize(l.image->width,l.image->height); total+=uint64_t(l.image->width)*l.image->height; }
        if(l.mask){checkSize(l.mask->width,l.mask->height);if(l.mask->pixels.size()!=size_t(l.mask->width)*l.mask->height)throw std::runtime_error("Invalid mask pixels.");total+=l.mask->pixels.size();}
        if(l.maskPlacement){validatePlacement(*l.maskPlacement);if(!l.mask)throw std::runtime_error("Mask metadata requires a mask asset.");}
    }
    if(total>MaxSourcePixels) throw std::runtime_error("Source images exceed this computer's document pixel budget.");
}
Pixel solid(uint8_t r,uint8_t g,uint8_t b,uint8_t a) { return {uint8_t((b*a+127)/255),uint8_t((g*a+127)/255),uint8_t((r*a+127)/255),a}; }
static double blend(double b,double s,Blend m) {
    switch(m) {
    case Blend::Multiply:return b*s;
    case Blend::Screen:return b+s-b*s;
    case Blend::Overlay:return b<=.5?2*b*s:1-2*(1-b)*(1-s);
    case Blend::Darken:return std::min(b,s);
    case Blend::Lighten:return std::max(b,s);
    case Blend::Difference:return std::abs(b-s);
    case Blend::Dodge:return b==0?0:s>=1?1:std::min(1.,b/(1-s));
    case Blend::Burn:return b>=1?1:s<=0?0:1-std::min(1.,(1-b)/s);
    case Blend::LinearBurn:return std::max(0.,b+s-1);
    case Blend::LinearDodge:return std::min(1.,b+s);
    case Blend::SoftLight:{double d=b<=.25?((16*b-12)*b+4)*b:std::sqrt(b);return s<=.5?b-(1-2*s)*b*(1-b):b+(2*s-1)*(d-b);}
    case Blend::HardLight:return s<=.5?2*b*s:1-2*(1-b)*(1-s);
    case Blend::VividLight:return s<.5?blend(b,2*s,Blend::Burn):blend(b,2*s-1,Blend::Dodge);
    case Blend::LinearLight:return std::clamp(b+2*s-1,0.,1.);
    case Blend::PinLight:return s<.5?std::min(b,2*s):std::max(b,2*s-1);
    case Blend::HardMix:return b+s>=1?1:0;
    case Blend::Exclusion:return b+s-2*b*s;
    case Blend::Subtract:return std::max(0.,b-s);
    case Blend::Divide:return b==0?0:s==0?1:std::min(1.,b/s);
    default:return s;
    }
}
Pixel over(Pixel dst,Pixel src,double opacity,Blend mode) {
    if(src.a==0||opacity<=0)return dst;
    if(mode==Blend::Normal) {
        unsigned a=unsigned(std::lround(src.a*opacity));
        if(a==255)return src;
        Pixel out;unsigned remainder=255-a;
        out.a=uint8_t(a+(dst.a*remainder+127)/255);
        for(int c=0;c<3;++c)(&out.b)[c]=uint8_t(std::min(unsigned(out.a),unsigned(std::lround((&src.b)[c]*opacity))+((&dst.b)[c]*remainder+127)/255));
        return out;
    }
    double sa=src.a/255.*opacity, da=dst.a/255.;
    if(sa<=0)return dst;
    double a=sa+da*(1-sa); Pixel out; out.a=uint8_t(std::lround(a*255));
    const uint8_t* s=&src.b; const uint8_t* b=&dst.b; uint8_t* o=&out.b;
    blendmath::RGB mixed{};
    if(mode>=Blend::Hue) mixed=blendmath::components(
        {dst.a?dst.r/double(dst.a):0,dst.a?dst.g/double(dst.a):0,dst.a?dst.b/double(dst.a):0},
        {src.r/double(src.a),src.g/double(src.a),src.b/double(src.a)},mode);
    for(int c=0;c<3;++c) {
        double cs=src.a?s[c]/double(src.a):0, cb=dst.a?b[c]/double(dst.a):0;
        double v=(1-sa)*b[c]/255.+(1-da)*sa*cs+sa*da*(mode>=Blend::Hue?mixed[2-c]:blend(cb,cs,mode));
        o[c]=uint8_t(std::clamp(std::lround(v*255),0L,long(out.a)));
    }
    return out;
}
bool localPoint(const Layer& l,double x,double y,double& sx,double& sy) {
    double a=l.rotation*3.141592653589793/180, c=std::cos(a),s=std::sin(a);
    double dx=x-l.x-l.width/2,dy=y-l.y-l.height/2;
    double u=(c*dx+s*dy)/l.width+.5,v=(-s*dx+c*dy)/l.height+.5;
    if(l.flipX)u=1-u;if(l.flipY)v=1-v;
    sx=u*(l.image?l.image->width:l.width);sy=v*(l.image?l.image->height:l.height);
    return u>=0&&u<1&&v>=0&&v<1;
}
// Samples/coverage are finite in [0,255]. Preserve lround's half-up result
// without its general signed/overflow CRT path (or a v+.5 tie-rounding error).
static uint8_t roundedByte(double v){int n=int(v);return uint8_t(n+(v-n>=.5));}
static Pixel sample(const Image& i,double x,double y,LayerSampling sampling) {
    if(sampling==LayerSampling::High){
        double px=x-.5,py=y-.5;int ix=int(std::floor(px)),iy=int(std::floor(py));double fx=px-ix,fy=py-iy,channels[4]={};
        if(fx==0&&fy==0)return i.at(std::clamp(ix,0,i.width-1),std::clamp(iy,0,i.height-1));
        double wx[4],wy[4];for(int n=0;n<4;++n){wx[n]=resizepixels::cubic(n-1-fx);wy[n]=resizepixels::cubic(n-1-fy);}
        for(int yy=0;yy<4;++yy)for(int xx=0;xx<4;++xx){auto p=i.at(std::clamp(ix+xx-1,0,i.width-1),std::clamp(iy+yy-1,0,i.height-1));double weight=wx[xx]*wy[yy];for(int k=0;k<4;++k)channels[k]+=(&p.b)[k]*weight;}
        // Preserve premultiplied color when cubic ringing overshoots opaque alpha.
        // Clamping alpha alone would put colored fringes around lifted pixels.
        if(channels[3]>255){double ratio=255/channels[3];for(int k=0;k<3;++k)channels[k]*=ratio;channels[3]=255;}
        return resizepixels::pixel(channels);
    }
    if(sampling==LayerSampling::Nearest) return i.at(std::clamp(int(x),0,i.width-1),std::clamp(int(y),0,i.height-1));
    x-=.5;y-=.5;int ix=int(std::floor(x)),iy=int(std::floor(y));double fx=x-ix,fy=y-iy;
    int x0=std::clamp(ix,0,i.width-1),x1=std::clamp(ix+1,0,i.width-1);
    int y0=std::clamp(iy,0,i.height-1),y1=std::clamp(iy+1,0,i.height-1);
    const auto &a=i.at(x0,y0),&b=i.at(x1,y0),&c0=i.at(x0,y1),&d=i.at(x1,y1);
    Pixel p;uint8_t* q=&p.b;
    for(int c=0;c<4;++c) {
        double v=0;
        // Keep the original arithmetic order for baseline pixel compatibility.
        v+=(&a.b)[c]*(1-fx)*(1-fy);v+=(&b.b)[c]*fx*(1-fy);
        v+=(&c0.b)[c]*(1-fx)*fy;v+=(&d.b)[c]*fx*fy;
        q[c]=roundedByte(v);
    }return p;
}
Image composite(const Document& d,CompositeCache* cache) {
    Image out(d.width,d.height);
    compositeRegion(d,out,{0,0,d.width,d.height},cache);return out;
}
static uint8_t sampleGray(const GrayImage& image,double x,double y,LayerSampling sampling){
    if(sampling==LayerSampling::High)return resizepixels::byte(resizepixels::sampleChannel(x,y,image.width,image.height,ResizeSampling::High,[&](int a,int b){return double(image.at(a,b));}));
    if(sampling==LayerSampling::Nearest)return image.at(std::clamp(int(x),0,image.width-1),std::clamp(int(y),0,image.height-1));
    x-=.5;y-=.5;int ix=int(std::floor(x)),iy=int(std::floor(y));double fx=x-ix,fy=y-iy,v=0;
    int x0=std::clamp(ix,0,image.width-1),x1=std::clamp(ix+1,0,image.width-1);
    int y0=std::clamp(iy,0,image.height-1),y1=std::clamp(iy+1,0,image.height-1);
    auto a=image.at(x0,y0),b=image.at(x1,y0),c=image.at(x0,y1),d=image.at(x1,y1);
    // Most of a painted mask is solid; interpolation cannot change these bytes.
    if(a==b&&a==c&&a==d)return a;
    v+=a*(1-fx)*(1-fy);v+=b*fx*(1-fy);v+=c*(1-fx)*fy;v+=d*fx*fy;
    return roundedByte(v);
}
uint8_t maskBackground(const GrayImage& image){
    // LayerMask.background reads a <=96px thumbnail's edge; bilinear is the
    // Windows replacement for CoreGraphics high-quality thumbnail sampling.
    double scale=std::min(1.,96./std::max(image.width,image.height));int w=std::max(1,int(image.width*scale)),h=std::max(1,int(image.height*scale));unsigned sum=0,count=0;
    auto add=[&](int x,int y){sum+=sampleGray(image,(x+.5)*image.width/w,(y+.5)*image.height/h,LayerSampling::Smooth);++count;};
    for(int x=0;x<w;++x){add(x,0);if(h>1)add(x,h-1);}for(int y=1;y<h-1;++y){add(0,y);if(w>1)add(w-1,y);}
    return sum*2>=count*255?255:0;
}

static DownsampleCache<Image>& imageDownsampleCache(){static thread_local DownsampleCache<Image> cache;return cache;}
static DownsampleCache<GrayImage>& maskDownsampleCache(){static thread_local DownsampleCache<GrayImage> cache;return cache;}
static SharedTerminalImageCache& sharedTerminalImageCache(){static SharedTerminalImageCache cache;return cache;}
static SharedBrushMaskCache& sharedBrushMaskCache(){static SharedBrushMaskCache cache;return cache;}
static thread_local const Image* liveBrushImage=nullptr;
static thread_local const GrayImage* liveBrushMask=nullptr;
void beginBrushReductionCache(const Layer& original,const Layer& working,bool mask,uint64_t beforeRevision,uint64_t workingRevision){
    liveBrushImage=mask?nullptr:working.image.get();liveBrushMask=mask?working.mask.get():nullptr;
    if(!mask&&original.mask&&working.mask==original.mask)sharedBrushMaskCache().reuseRevision(original.mask,beforeRevision,workingRevision);
    if(mask&&original.mask&&working.mask&&original.mask->width==1&&original.mask->height==1&&downsampleLevel(maskTransform(working).width/working.mask->width)==1){auto uniform=std::make_shared<GrayImage>((working.mask->width+1)/2,(working.mask->height+1)/2,original.mask->at(0,0));maskDownsampleCache().seedLevelOne(working.mask,uniform,workingRevision);}
    else if(mask&&original.mask&&working.mask&&original.mask.get()!=working.mask.get()&&downsampleLevel(maskTransform(original).width/original.mask->width)==1){auto cached=sharedBrushMaskCache().find(original.mask,beforeRevision);if(cached)maskDownsampleCache().seedLevelOne(working.mask,cached,workingRevision);}
    else if(!mask&&original.image&&working.image&&original.image.get()!=working.image.get()&&(!original.effects||!original.effects->visible())&&downsampleLevel(original.width/original.image->width)==1){auto cached=sharedTerminalImageCache().find(original.image,1,beforeRevision);if(cached)imageDownsampleCache().seedLevelOne(working.image,cached->image,workingRevision);}
}
void endBrushReductionCache(){liveBrushImage=nullptr;liveBrushMask=nullptr;}
void updateBrushDownsample(const std::shared_ptr<Image>& source,PixelRect dirty,uint64_t revision){if(source)imageDownsampleCache().update(source,dirty,revision);}
void updateBrushMaskDownsample(const std::shared_ptr<GrayImage>& source,PixelRect dirty,uint64_t revision){if(source)maskDownsampleCache().update(source,dirty,revision);}
void updateBrushReductionRegions(const Layer& layer,bool mask,const std::vector<PixelRect>& regions,uint64_t revision){if(mask)maskDownsampleCache().updateRegions(layer.mask,regions,revision);else imageDownsampleCache().updateRegions(layer.image,regions,revision);}
void relocateBrushMaskReduction(const std::shared_ptr<GrayImage>& oldMask,const std::shared_ptr<GrayImage>& newMask,int dx,int dy,uint64_t revision,uint8_t outside){maskDownsampleCache().relocate(oldMask,newMask,dx,dy,revision,outside);liveBrushMask=newMask.get();}
void reuseMaskImageReductions(const Document& before,const Document& after){
    if(before.revision==after.revision)return;std::unordered_set<const Image*> old;for(const auto& l:before.layers)if(l.image)old.insert(l.image.get());
    for(const auto& l:after.layers)if(l.image&&old.count(l.image.get()))sharedTerminalImageCache().reuseRevision(l.image,before.revision,after.revision);
    std::unordered_set<const GrayImage*> oldMasks;for(const auto& l:before.layers)if(l.mask)oldMasks.insert(l.mask.get());for(const auto& l:after.layers)if(l.mask&&oldMasks.count(l.mask.get()))sharedBrushMaskCache().reuseRevision(l.mask,before.revision,after.revision);
}
struct ImageSampler {
    ReducedSource<Image> reduced;double width=1,height=1;LayerSampling sampling;
    ImageSampler(const Layer& layer,uint64_t revision):sampling(layer.sampling){
        width=layer.image->width;height=layer.image->height;double factor=layer.width/width;
        int level=sampling==LayerSampling::Nearest?0:downsampleLevel(factor);reduced=layer.image.get()==liveBrushImage?imageDownsampleCache().get(layer.image,level,revision):sharedTerminalImageCache().get(layer.image,level,revision,imageDownsampleCache());
        if(sampling!=LayerSampling::Nearest&&(factor*(1<<reduced.level)<=1||layer.rotation==0&&std::abs(factor*(1<<reduced.level)-1)<.001))sampling=LayerSampling::Smooth;
        width/=1<<reduced.level;height/=1<<reduced.level;
    }
    bool contains(double u,double v)const{return u>=0&&v>=0&&u<reduced.image->width/width&&v<reduced.image->height/height;}
    Pixel at(double u,double v)const{return sample(*reduced.image,u*width,v*height,sampling);}
};
// FolderMaskClip applies every ancestor mask to each child, without flattening.
// Precompute document-to-mask maps once per layer; keep the unmasked fast path.
struct MaskSampler {
    ReducedSource<GrayImage> reduced;double width=1,height=1,ax,ay,bx,by,tx,ty,outside=0;LayerSampling sampling;
    explicit MaskSampler(const Layer& owner,uint64_t revision=0,double targetPixelUnit=1){
        auto l=maskTransform(owner);sampling=l.sampling;
        if(owner.maskPlacement&&!samePlacement(*owner.maskPlacement,owner))outside=maskBackground(*owner.mask)/255.;
        width=owner.mask->width;height=owner.mask->height;double factor=l.width/width/targetPixelUnit;
        int level=sampling==LayerSampling::Nearest?0:downsampleLevel(factor);reduced=owner.mask.get()==liveBrushMask?maskDownsampleCache().get(owner.mask,level,revision):sharedBrushMaskCache().get(owner.mask,level,revision,maskDownsampleCache());
        width/=1<<reduced.level;height/=1<<reduced.level;
        if(sampling!=LayerSampling::Nearest&&factor*(1<<reduced.level)<=1)sampling=LayerSampling::Smooth;
        double a=l.rotation*3.141592653589793/180,c=std::cos(a),s=std::sin(a),cx=l.x+l.width/2,cy=l.y+l.height/2;
        ax=c/l.width;ay=s/l.width;bx=-s/l.height;by=c/l.height;
        tx=.5-ax*cx-ay*cy;ty=.5-bx*cx-by*cy;
        if(l.flipX){ax=-ax;ay=-ay;tx=1-tx;}if(l.flipY){bx=-bx;by=-by;ty=1-ty;}
    }
    double coverage(double x,double y)const{
        double u=ax*x+ay*y+tx,v=bx*x+by*y+ty;
        if(u<0||u>=reduced.image->width/width||v<0||v>=reduced.image->height/height)return outside;
        return sampleGray(*reduced.image,u*width,v*height,sampling)/255.;
    }
};
Image renderLayerPixels(const Layer& layer,PixelRect region,bool mask,uint64_t revision,const std::atomic<bool>* cancel){
    if(region.empty()||(mask?!layer.mask:!layer.image))throw std::runtime_error("No source pixels to render.");
    Image out(region.right-region.left,region.bottom-region.top);
    std::optional<ImageSampler> source;std::optional<MaskSampler> gray;
    if(mask){gray.emplace(layer,revision);gray->outside=layer.maskPlacement?maskBackground(*layer.mask)/255.:0;}else source.emplace(layer,revision);
    double a=layer.rotation*3.141592653589793/180,c=std::cos(a),s=std::sin(a);
    for(int y=0;y<out.height;++y){imageOperationCancelled(cancel);for(int x=0;x<out.width;++x){
        double px=region.left+x+.5,py=region.top+y+.5;
        if(mask){auto value=roundedByte(gray->coverage(px,py)*255);out.at(x,y)=solid(value,value,value);}
        else {double dx=px-layer.x-layer.width/2,dy=py-layer.y-layer.height/2,u=(c*dx+s*dy)/layer.width+.5,v=(-s*dx+c*dy)/layer.height+.5;if(layer.flipX)u=1-u;if(layer.flipY)v=1-v;if(source->contains(u,v))out.at(x,y)=source->at(u,v);}
    }}return out;
}
#include "effects_render.h"
bool growBrushEffects(BrushEffectsCache& cache,const Layer& before,const Layer& after,int dx,int dy){
    if(!before.image||!after.image||cache.source.lock()!=before.image||cache.effects.lock()!=after.effects||!cache.proxy.image||dx<0||dy<0)return false;
    int extraW=after.image->width-before.image->width,extraH=after.image->height-before.image->height;
    if(extraW<dx||extraH<dy)return false;
    auto expanded=std::make_shared<Image>(cache.proxy.image->width+extraW,cache.proxy.image->height+extraH);
    for(int y=0;y<cache.proxy.image->height;++y)std::copy_n(&cache.proxy.image->at(0,y),cache.proxy.image->width,&expanded->at(dx,y+dy));
    imageDownsampleCache().relocate(cache.proxy.image,expanded,dx,dy,cache.revision);
    double w=after.width*expanded->width/after.image->width,h=after.height*expanded->height/after.image->height;
    cache.proxy.x=after.x+(after.width-w)/2;cache.proxy.y=after.y+(after.height-h)/2;cache.proxy.width=w;cache.proxy.height=h;cache.proxy.image=std::move(expanded);
    cache.source=after.image;cache.placement=after;cache.maskPlacement=maskTransform(after);return true;
}
bool updateBrushEffects(BrushEffectsCache& cache,const Layer& source,PixelRect dirty,uint64_t revision){
    if(!source.image||!source.effects||!source.effects->visible())return false;
    for(int i:{1,3,4,5})if(auto& e=source.effects->items[i])if(e->enabled&&e->opacity>0)return false;
    bool masked=source.mask&&source.maskEnabled;auto maskPlace=maskTransform(source);
    if(cache.source.lock()!=source.image||cache.effects.lock()!=source.effects||cache.revision!=revision||!sameTransform(cache.placement,source)||cache.masked!=masked||masked&&(cache.mask.lock()!=source.mask||cache.maskVersion!=source.mask->contentVersion||!sameTransform(cache.maskPlacement,maskPlace))){
        cache.proxy=effectrender::prepared(source,revision);cache.proxy.image=std::make_shared<Image>(*cache.proxy.image);cache.source=source.image;cache.effects=source.effects;cache.placement=source;cache.mask=source.mask;cache.maskPlacement=maskPlace;cache.maskVersion=source.mask?source.mask->contentVersion:0;cache.masked=masked;cache.revision=revision;return true;
    }
    int w=source.image->width,h=source.image->height,m=source.effects->margin(),reach=0;
    if(auto& stroke=source.effects->items[0])if(stroke->enabled&&stroke->opacity>0&&stroke->size>0)reach=std::max(1,int(std::lround(stroke->size)));
    PixelRect out{std::max(-m,dirty.left-reach),std::max(-m,dirty.top-reach),std::min(w+m,dirty.right+reach),std::min(h+m,dirty.bottom+reach)};if(out.empty())return true;
    PixelRect in{std::max(0,out.left-reach-1),std::max(0,out.top-reach-1),std::min(w,out.right+reach+1),std::min(h,out.bottom+reach+1)};if(in.empty())return false;
    Layer part=source;part.image=std::make_shared<Image>(in.right-in.left,in.bottom-in.top);for(int y=in.top;y<in.bottom;++y)std::copy_n(&source.image->at(in.left,y),part.image->width,&part.image->at(0,y-in.top));
    if(source.mask&&!source.maskPlacement)part.maskPlacement=static_cast<const Placement&>(source);
    auto center=sourceDocumentPoint(source,(in.left+in.right)/2.,(in.top+in.bottom)/2.,w,h);part.width=source.width*part.image->width/w;part.height=source.height*part.image->height/h;part.x=center.first-part.width/2;part.y=center.second-part.height/2;
    auto patch=effectrender::render(part,revision);for(int y=out.top;y<out.bottom;++y)std::copy_n(&patch->at(out.left-in.left+m,y-in.top+m),out.right-out.left,&cache.proxy.image->at(out.left+m,y+m));
    ++cache.proxy.image->contentVersion;updateBrushDownsample(cache.proxy.image,{out.left+m,out.top+m,out.right+m,out.bottom+m},revision);return true;
}
Layer dragLayerEffects(const Layer& source,uint64_t revision){validateEffects(source);return source.effects&&source.effects->visible()?effectrender::prepared(source,revision):source;}
Layer previewLayerEffects(const Layer& source,uint64_t revision,double zoom,int sideLimit){
    validateEffects(source);if(!source.effects||!source.effects->visible())return source;
    if(!std::isfinite(zoom)||zoom<=0||sideLimit<64||sideLimit>2048)throw std::runtime_error("Invalid effect preview size.");
    double units=std::max(source.width/source.image->width,source.height/source.image->height);
    double factor=std::min({1.,units*zoom*1.5,(sideLimit-8.)/(std::max(source.image->width,source.image->height)+2*source.effects->margin())});int level=std::clamp(int(std::ceil(-std::log2(factor))),0,12);Layer layer=source;
    if(level){struct Entry{std::weak_ptr<Image> source;uint64_t version;int level;std::shared_ptr<Image> result;};static thread_local std::vector<Entry> cache;std::shared_ptr<Image> reduced;
        for(auto& e:cache)if(e.source.lock()==source.image&&e.version==source.image->contentVersion&&e.level==level){reduced=e.result;break;}
        if(!reduced){int step=1<<level,w=(source.image->width+step-1)/step,h=(source.image->height+step-1)/step;reduced=std::make_shared<Image>(w,h);
            for(int y=0;y<h;++y)for(int x=0;x<w;++x){unsigned sum[4]={},count=0;for(int yy=y*step;yy<std::min((y+1)*step,source.image->height);++yy)for(int xx=x*step;xx<std::min((x+1)*step,source.image->width);++xx){auto p=source.image->at(xx,yy);for(int k=0;k<4;++k)sum[k]+=(&p.b)[k];++count;}for(int k=0;k<4;++k)(&reduced->at(x,y).b)[k]=uint8_t((sum[k]+count/2)/count);}
            size_t bytes=reduced->pixels.size()*4;for(auto& e:cache)bytes+=e.result->pixels.size()*4;while(!cache.empty()&&(cache.size()>=8||bytes>16*1024*1024)){bytes-=cache.front().result->pixels.size()*4;cache.erase(cache.begin());}cache.push_back({source.image,source.image->contentVersion,level,reduced});
        }layer.image=reduced;auto effects=std::make_shared<LayerEffects>(*source.effects);double scale=std::ldexp(1.,-level);for(auto& e:effects->items)if(e){e->size*=scale;e->distance*=scale;e->blur*=scale;}layer.effects=effects;layer.sampling=LayerSampling::Smooth;
    }return effectrender::prepared(layer,revision);
}

#include "clipping_render.h"

// EditorCanvas.renderBounds: sample in unchanged document coordinates. This
// avoids translating noise seeds, explicit mask placements or adjustment space.
Image compositeWindow(const Document& source,PixelRect r,int maskIndex){
    int64_t w=int64_t(r.right)-r.left,h=int64_t(r.bottom)-r.top;
    if(w<1||h<1||w>MaxSide||h>MaxSide||w*h>8000000)throw std::runtime_error("Crop preview exceeds its full-resolution budget. Zoom in to preview outside the canvas.");
    Document d=source;
    if(maskIndex<0)for(auto& l:d.layers)if(l.effects&&l.effects->visible())l=effectrender::prepared(l,d.revision);
    Image out{int(w),int(h)};
    if(maskIndex>=0){
        if(maskIndex>=int(d.layers.size())||!d.layers[maskIndex].mask)throw std::runtime_error("Select a layer with a mask.");
        MaskSampler sampler(d.layers[maskIndex],d.revision);sampler.outside=maskBackground(*d.layers[maskIndex].mask)/255.;
        cameraRawRows(out.width,out.height,0,[&](int first,int last){for(int y=first;y<last;++y)for(int x=0;x<out.width;++x){auto v=roundedByte(sampler.coverage(r.left+x+.5,r.top+y+.5)*255);out.at(x,y)=solid(v,v,v);}});return out;
    }
    if(hasSpatialAdjustment(d)){
        // Include complete support of every spatial adjustment in the stack.
        // The visible window never becomes a new blur boundary.
        int64_t pad=0;
        for(const auto& row:layerEntries(d)){const auto& l=d.layers[row.index];if(!row.visible||!l.adjustment||!spatialAdjustment(l.adjustment->kind))continue;
            AdjustmentKernel a(*l.adjustment);if(a.identity)continue;
            double sigma=a.kind==AdjustmentKind::GaussianBlur?a.tone.values[0]:a.tone.values[1]/std::sqrt(12.);
            spatialblur::Kernel k(sigma);pad+=std::max(k.radius,k.margin)+3;
        }
        if(w+2*pad>MaxSide||h+2*pad>MaxSide||(w+2*pad)*(h+2*pad)>8000000)throw std::runtime_error("Crop preview exceeds its full-resolution budget. Zoom in to preview outside the canvas.");
        Image padded(int(w+2*pad),int(h+2*pad));compositeAdjustmentSurface(d,padded,{0,0,padded.width,padded.height},r.left-int(pad),r.top-int(pad));
        for(int y=0;y<out.height;++y)std::copy_n(&padded.at(int(pad),y+int(pad)),out.width,&out.at(0,y));return out;
    }
    ClipPixelRenderer prepared(d);prepared.originX=r.left;prepared.originY=r.top;
    cameraRawRows(out.width,out.height,0,[&](int first,int last){auto renderer=prepared;for(int y=first;y<last;++y)for(int x=0;x<out.width;++x){renderer.point(x+.5,y+.5,true);out.at(x,y)=renderer.compositePixel();}});
    return out;
}

void maskPreviewRegion(const Document& d,int index,Image& out,PixelRect region){
    if(index<0||index>=int(d.layers.size())||!d.layers[index].mask)throw std::runtime_error("Select a layer with a mask.");
    if(out.width!=d.width||out.height!=d.height)throw std::runtime_error("Composite target size mismatch.");
    const auto& l=d.layers[index];MaskSampler sampler(l,d.revision);sampler.outside=maskBackground(*l.mask)/255.;
    region.left=std::clamp(region.left,0,d.width);region.right=std::clamp(region.right,0,d.width);
    region.top=std::clamp(region.top,0,d.height);region.bottom=std::clamp(region.bottom,0,d.height);
    cameraRawRows(region.right-region.left,region.bottom-region.top,0,[&](int first,int last){for(int y=region.top+first;y<region.top+last;++y)for(int x=region.left;x<region.right;++x){auto gray=roundedByte(sampler.coverage(x+.5,y+.5)*255);out.at(x,y)=solid(gray,gray,gray);}});
}
Image maskPreview(const Document& d,int index){Image out(d.width,d.height);maskPreviewRegion(d,index,out,{0,0,d.width,d.height});return out;}
void compositeRegion(const Document& d,Image& out,PixelRect region,CompositeCache* cache) {
    if(out.width!=d.width||out.height!=d.height)throw std::runtime_error("Composite target size mismatch.");
    region.left=std::clamp(region.left,0,d.width);region.right=std::clamp(region.right,0,d.width);
    region.top=std::clamp(region.top,0,d.height);region.bottom=std::clamp(region.bottom,0,d.height);
    if(region.empty())return;
    if(std::any_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return l.effects&&l.effects->visible();})){auto prepared=d;for(auto& l:prepared.layers)if(l.effects&&l.effects->visible())l=effectrender::prepared(l,d.revision);compositeRegion(prepared,out,region,nullptr);return;}
    // Cache only complete frames up to 8M pixels (32MB), never partial brush work.
    if(cache&&uint64_t(d.width)*d.height>8000000){*cache=CompositeCache{};cache=nullptr;}
    if(cache&&(region.left||region.top||region.right!=d.width||region.bottom!=d.height))cache=nullptr;
    if(cache&&(d.active<0||d.active>=int(d.layers.size())||cache->width!=d.width||cache->height!=d.height||cache->revision!=d.revision||cache->layerID!=d.layers[d.active].id||cache->source!=d.layers[d.active].image||!samePlacement(cache->placement,d.layers[d.active])||cache->placement.sampling!=d.layers[d.active].sampling))*cache=CompositeCache{};
    if(std::any_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return !l.maskSourceID.empty()||l.adjustment;})){compositeClipped(d,out,region,cache);return;}
    for(int y=region.top;y<region.bottom;++y)std::fill(out.pixels.begin()+size_t(y)*out.width+region.left,out.pixels.begin()+size_t(y)*out.width+region.right,Pixel{});
    for(const auto& entry:layerEntries(d)) {
        Layer l=d.layers[entry.index];l.opacity=entry.opacity;
        if(!entry.visible||l.isGroup||!l.image||l.opacity==0)continue;
        std::vector<MaskSampler> masks;
        for(int i=entry.index;i>=0;i=layerIndex(d,d.layers[i].parentID)){const auto& owner=d.layers[i];if(owner.mask&&owner.maskEnabled)masks.emplace_back(owner,d.revision);if(owner.parentID.empty())break;}
        auto masked=[&](Pixel p,int x,int y){double a=1;for(const auto& mask:masks)a*=mask.coverage(x+.5,y+.5);if(a!=1)for(int c=0;c<4;++c)(&p.b)[c]=roundedByte((&p.b)[c]*a);return p;};
        // Exact same rounding as over(), computed once per opacity instead of per pixel.
        uint8_t scaled[256];if(l.blend==Blend::Normal&&l.opacity!=1)for(int i=0;i<256;++i)scaled[i]=uint8_t(std::lround(i*l.opacity));
        auto blendPixel=[&](Pixel& dst,Pixel src){
            if(l.blend!=Blend::Normal){dst=over(dst,src,l.opacity,l.blend);return;}
            if(l.opacity!=1)for(int c=0;c<4;++c)(&src.b)[c]=scaled[(&src.b)[c]];
            if(src.a==255)dst=src;
            else if(src.a){unsigned r=255-src.a;for(int c=0;c<4;++c)(&dst.b)[c]=uint8_t((&src.b)[c]+((&dst.b)[c]*r+127)/255);}
        };
        // Imported layers are usually unscaled and pixel aligned. Avoid interpolation and
        // coordinate transforms in this common path without changing the general renderer.
        if(l.rotation==0&&!l.flipX&&!l.flipY&&l.width==l.image->width&&l.height==l.image->height&&l.x==std::floor(l.x)&&l.y==std::floor(l.y)) {
            int x0=std::max(region.left,int(l.x)),y0=std::max(region.top,int(l.y));
            int x1=std::min(region.right,int(l.x)+l.image->width),y1=std::min(region.bottom,int(l.y)+l.image->height);
            if(x0>=x1||y0>=y1)continue;
            cameraRawRows(x1-x0,y1-y0,0,[&](int first,int last){for(int y=y0+first;y<y0+last;++y) {
                Pixel* dst=&out.at(x0,y);const Pixel* src=&l.image->at(x0-int(l.x),y-int(l.y));
                for(int x=x0;x<x1;++x,++dst,++src) {
                    blendPixel(*dst,masks.empty()?*src:masked(*src,x,y));
                }
            }});
            continue;
        }
        if(cache&&entry.index==d.active&&cache->raster){
            auto r=cache->bounds;for(int y=r.top;y<r.bottom;++y)for(int x=r.left;x<r.right;++x){auto p=cache->raster->at(x,y);blendPixel(out.at(x,y),masks.empty()?p:masked(p,x,y));}continue;
        }
        ImageSampler sourceSampler(l,d.revision);
        double a=l.rotation*3.141592653589793/180;
        double cosine=std::cos(a),sine=std::sin(a);
        double rx=(std::abs(std::cos(a))*l.width+std::abs(std::sin(a))*l.height)/2;
        double ry=(std::abs(std::sin(a))*l.width+std::abs(std::cos(a))*l.height)/2;
        double extraX=l.width*(sourceSampler.reduced.image->width/sourceSampler.width-1),extraY=l.height*(sourceSampler.reduced.image->height/sourceSampler.height-1);
        rx+=std::abs(cosine)*extraX+std::abs(sine)*extraY;ry+=std::abs(sine)*extraX+std::abs(cosine)*extraY;
        int x0=std::clamp(int(std::floor(l.x+l.width/2-rx)),region.left,region.right), x1=std::clamp(int(std::ceil(l.x+l.width/2+rx)),region.left,region.right);
        int y0=std::clamp(int(std::floor(l.y+l.height/2-ry)),region.top,region.bottom), y1=std::clamp(int(std::ceil(l.y+l.height/2+ry)),region.top,region.bottom);
        std::unique_ptr<Image> raster;if(cache&&entry.index==d.active)raster=std::make_unique<Image>(d.width,d.height);
        cameraRawRows(x1-x0,y1-y0,0,[&](int first,int last){for(int y=y0+first;y<y0+last;++y)for(int x=x0;x<x1;++x) {
            double dx=x+.5-l.x-l.width/2,dy=y+.5-l.y-l.height/2;
            double u=(cosine*dx+sine*dy)/l.width+.5,v=(-sine*dx+cosine*dy)/l.height+.5;
            if(l.flipX)u=1-u;if(l.flipY)v=1-v;
            if(sourceSampler.contains(u,v)){auto p=sourceSampler.at(u,v);if(raster)raster->at(x,y)=p;blendPixel(out.at(x,y),masks.empty()?p:masked(p,x,y));}
        }});
        if(raster){cache->revision=d.revision;cache->width=d.width;cache->height=d.height;cache->layerID=l.id;cache->placement=l;cache->source=l.image;cache->bounds={x0,y0,x1,y1};cache->raster=std::move(raster);}
    }
}
PixelRect canvasRegion(const Layer& owner,PixelRect r,int w,int h,bool mask) {
    Layer l=owner;if(mask&&owner.maskPlacement)static_cast<Placement&>(l)=*owner.maskPlacement;
    if(r.empty()||(mask?!l.mask:!l.image))return {};
    int gridW=mask?l.mask->width:l.image->width,gridH=mask?l.mask->height:l.image->height;
    // The dirty area must include every reduction filter's source support, plus
    // the final interpolation footprint. Otherwise painting scaled layers leaves
    // stale fringe pixels even when their cached chain has been invalidated.
    int level=l.sampling==LayerSampling::Nearest?0:downsampleLevel(l.width/gridW);
    int support=l.sampling==LayerSampling::Nearest?1:(6*((1<<level)-1)+(1<<level)*(l.sampling==LayerSampling::High?2:1));
    double a=l.rotation*3.141592653589793/180,c=std::cos(a),s=std::sin(a);
    double left=double(w),top=double(h),right=0,bottom=0;
    for(int yy:{r.top-support,r.bottom+support})for(int xx:{r.left-support,r.right+support}) {
        double u=xx/double(gridW),v=yy/double(gridH);if(l.flipX)u=1-u;if(l.flipY)v=1-v;
        double x=(u-.5)*l.width,y=(v-.5)*l.height;
        double dx=l.x+l.width/2+c*x-s*y,dy=l.y+l.height/2+s*x+c*y;
        left=std::min(left,dx);top=std::min(top,dy);right=std::max(right,dx);bottom=std::max(bottom,dy);
    }
    return {int(std::clamp(std::floor(left)-1,0.,double(w))),int(std::clamp(std::floor(top)-1,0.,double(h))),
            int(std::clamp(std::ceil(right)+1,0.,double(w))),int(std::clamp(std::ceil(bottom)+1,0.,double(h)))};
}
void makeEditable(Layer& l) {
    if(l.isGroup||l.adjustment)throw std::runtime_error("Select a pixel layer to paint or adjust.");
    if(!l.image)l.image=std::make_shared<Image>(int(l.width),int(l.height));
    else if(l.image.use_count()!=1)l.image=std::make_shared<Image>(*l.image);
}
// A capsule lies inside its infinite center-line strip. Restrict each row
// conservatively before evaluating exact coverage; never visit the empty
// corners of a fast diagonal stroke's bounding box.
static bool brushDirectClip(const StrokeCoverage* c,const Placement& p,int w,int h,int left,int top,int right,int bottom){
    if(!c||c->selection)return false;if(!c->clipsCanvas)return true;for(int y:{top,bottom})for(int x:{left,right}){auto v=sourceDocumentPoint(p,x,y,w,h);if(v.first<0||v.second<0||v.first>c->canvasWidth||v.second>c->canvasHeight)return false;}return true;
}
static std::pair<int,int> brushRowSpan(int left,int right,int y,double ax,double ay,double dx,double dy,double rx,double ry){
    if(std::abs(dy)<1e-9)return {left,right};double py=(y+.5)/ry-ay,center=ax+dx*py/dy,reach=(1+.5/std::min(rx,ry))*std::hypot(dx,dy)/std::abs(dy);
    double lo=(center-reach)*rx-.5,hi=(center+reach)*rx-.5;
    return {int(std::clamp(std::floor(lo)-1,double(left),double(right))),int(std::clamp(std::ceil(hi)+2,double(left),double(right)))};
}
PixelRect stroke(Layer& l,double x0,double y0,double x1,double y1,double radius,Pixel color,bool erase,StrokeCoverage* strokeCoverage,double hardness) {
    hardness=strokeCoverage?strokeCoverage->hardness:brushHardness(hardness);
    if(hardness<1&&strokeCoverage){if(strokeCoverage->started&&std::hypot(x1-x0,y1-y0)<1e-8)return {};strokeCoverage->started=true;}
    makeEditable(l); double sx0,sy0,sx1,sy1;localPoint(l,x0,y0,sx0,sy0);localPoint(l,x1,y1,sx1,sy1);
    double rx=radius*l.image->width/l.width,ry=radius*l.image->height/l.height;
    rx=std::max(rx,.1);ry=std::max(ry,.1);
    int xlo=int(std::clamp(std::floor(std::min(sx0,sx1)-rx-1),0.,double(l.image->width))),xhi=int(std::clamp(std::ceil(std::max(sx0,sx1)+rx+1),0.,double(l.image->width)));
    int ylo=int(std::clamp(std::floor(std::min(sy0,sy1)-ry-1),0.,double(l.image->height))),yhi=int(std::clamp(std::ceil(std::max(sy0,sy1)+ry+1),0.,double(l.image->height)));
    double ax=sx0/rx,ay=sy0/ry,dx=(sx1-sx0)/rx,dy=(sy1-sy0)/ry,len=dx*dx+dy*dy;
    SoftBrushTip standaloneTip(strokeCoverage?1:hardness);SoftBrushSegment soft(strokeCoverage?strokeCoverage->tip:standaloneTip,dx,dy,radius);
    bool directClip=brushDirectClip(strokeCoverage,l,l.image->width,l.image->height,xlo,ylo,xhi,yhi);
    bool touched=false;
    for(int y=ylo;y<yhi;++y){auto span=brushRowSpan(xlo,xhi,y,ax,ay,dx,dy,rx,ry);for(int x=span.first;x<span.second;++x) {
        double px=(x+.5)/rx-ax,py=(y+.5)/ry-ay,t=len?std::clamp((px*dx+py*dy)/len,0.,1.):0;
        double dist=std::sqrt((px-t*dx)*(px-t*dx)+(py-t*dy)*(py-t*dy)),coverage=std::clamp((1-dist)*std::min(rx,ry)+.5,0.,1.);
        double density=hardness<1?soft.at(px,py):0;
        if(hardness<1)coverage=1-std::exp(-density);
        if(strokeCoverage&&coverage<=0)continue;
        double clip=strokeCoverage&&!directClip?strokeCoverage->clip(x,y,l,l.image->width,l.image->height):1;
        Pixel paint=color;if(strokeCoverage&&strokeCoverage->sample){auto point=sourceDocumentPoint(l,x+.5,y+.5,l.image->width,l.image->height);if(point.first<0||point.second<0||point.first>=strokeCoverage->canvasWidth||point.second>=strokeCoverage->canvasHeight)continue;paint=strokeCoverage->sample(point.first,point.second);if(!paint.a)continue;}
        if(clip<=0)continue;
        Pixel& p=l.image->at(x,y);Pixel previous=p;
        if(strokeCoverage){if(coverage<=0)continue;strokeCoverage->recordTail(l,false,x,y);coverage=hardness<1?strokeCoverage->addDensity(x,y,density):strokeCoverage->add(x,y,coverage);p=strokeCoverage->basePixel(x,y);}
        coverage*=clip;
        if(coverage>0&&(!strokeCoverage||!strokeCoverage->sample))touched=true;
        if(erase) {for(int c=0;c<4;++c)(&p.b)[c]=uint8_t(std::lround((&p.b)[c]*(1-coverage)));}
        else if(coverage==1&&paint.a==255)p=paint;else p=over(p,paint,coverage,Blend::Normal);
        if(strokeCoverage&&strokeCoverage->sample&&std::memcmp(&previous,&p,sizeof(Pixel)))touched=true;
    }
    }
    if(touched)++l.image->contentVersion;
    return touched?PixelRect{xlo,ylo,xhi,yhi}:PixelRect{};
}
void adjust(Layer& l,double exposure,bool invert) {
    makeEditable(l);float tables[768];
    for(int c=0;c<3;++c)for(int x=0;x<256;++x)tables[c*256+x]=float(invert?1-x/255.:std::min(1.,x/255.*std::pow(2.,exposure)));
    // Upstream uses premultiplied RGBA. Equal tables on all channels also work on WIC's BGRA layout.
    levels_apply(reinterpret_cast<uint8_t*>(l.image->pixels.data()),l.image->pixels.size(),tables);++l.image->contentVersion;
}
void fill(Layer& l,Pixel color) {makeEditable(l);std::fill(l.image->pixels.begin(),l.image->pixels.end(),color);++l.image->contentVersion;}
void addMask(Layer& l,bool revealing){if(!l.mask){l.mask=std::make_shared<GrayImage>(1,1,uint8_t(revealing?255:0));l.maskEnabled=true;l.maskLinked=true;l.maskPlacement.reset();}}
void makeMaskEditable(Layer& l){
    if(!l.mask||!l.maskEnabled)throw std::runtime_error("Select an enabled mask to paint.");
    // BrushStroke.swift expands solid masks into the layer's source pixel grid.
    int w=l.image?l.image->width:std::max(1,int(std::lround(l.width))),h=l.image?l.image->height:std::max(1,int(std::lround(l.height)));
    if(l.maskPlacement){bool solid=l.mask->width<=2&&l.mask->height<=2;w=solid?std::max(1,int(std::lround(l.maskPlacement->width))):l.mask->width;h=solid?std::max(1,int(std::lround(l.maskPlacement->height))):l.mask->height;}
    if(l.mask->width!=w||l.mask->height!=h){auto result=std::make_shared<GrayImage>(w,h);for(int y=0;y<h;++y)for(int x=0;x<w;++x)result->at(x,y)=sampleGray(*l.mask,(x+.5)*l.mask->width/w,(y+.5)*l.mask->height/h,LayerSampling::Smooth);l.mask=std::move(result);}
    else if(l.mask.use_count()!=1)l.mask=std::make_shared<GrayImage>(*l.mask);
}
PixelRect strokeMask(Layer& l,double x0,double y0,double x1,double y1,double radius,uint8_t gray,StrokeCoverage* strokeCoverage,double hardness){
    hardness=strokeCoverage?strokeCoverage->hardness:brushHardness(hardness);
    if(hardness<1&&strokeCoverage){if(strokeCoverage->started&&std::hypot(x1-x0,y1-y0)<1e-8)return {};strokeCoverage->started=true;}
    if(!strokeCoverage||!strokeCoverage->fixedMaskGrid)makeMaskEditable(l);auto placement=maskTransform(l);double sx0,sy0,sx1,sy1;localPoint(placement,x0,y0,sx0,sy0);localPoint(placement,x1,y1,sx1,sy1);
    double gridW=placement.width,gridH=placement.height;
    sx0*=l.mask->width/gridW;sx1*=l.mask->width/gridW;sy0*=l.mask->height/gridH;sy1*=l.mask->height/gridH;
    double rx=std::max(.1,radius*l.mask->width/placement.width),ry=std::max(.1,radius*l.mask->height/placement.height);
    int left=int(std::clamp(std::floor(std::min(sx0,sx1)-rx-1),0.,double(l.mask->width))),right=int(std::clamp(std::ceil(std::max(sx0,sx1)+rx+1),0.,double(l.mask->width)));
    int top=int(std::clamp(std::floor(std::min(sy0,sy1)-ry-1),0.,double(l.mask->height))),bottom=int(std::clamp(std::ceil(std::max(sy0,sy1)+ry+1),0.,double(l.mask->height)));
    double ax=sx0/rx,ay=sy0/ry,dx=(sx1-sx0)/rx,dy=(sy1-sy0)/ry,len=dx*dx+dy*dy;
    SoftBrushTip standaloneTip(strokeCoverage?1:hardness);SoftBrushSegment soft(strokeCoverage?strokeCoverage->tip:standaloneTip,dx,dy,radius);
    bool directClip=brushDirectClip(strokeCoverage,placement,l.mask->width,l.mask->height,left,top,right,bottom);
    bool touched=false;
    for(int y=top;y<bottom;++y){auto span=brushRowSpan(left,right,y,ax,ay,dx,dy,rx,ry);for(int x=span.first;x<span.second;++x){double px=(x+.5)/rx-ax,py=(y+.5)/ry-ay,t=len?std::clamp((px*dx+py*dy)/len,0.,1.):0;
        double coverage=std::clamp((1-std::sqrt((px-t*dx)*(px-t*dx)+(py-t*dy)*(py-t*dy)))*std::min(rx,ry)+.5,0.,1.),density=hardness<1?soft.at(px,py):0;if(hardness<1)coverage=1-std::exp(-density);
        if(strokeCoverage&&coverage<=0)continue;
        double clip=strokeCoverage&&!directClip?strokeCoverage->clip(x,y,placement,l.mask->width,l.mask->height):1;if(clip<=0)continue;
        auto& p=l.mask->at(x,y);if(strokeCoverage){if(coverage<=0)continue;strokeCoverage->recordTail(l,true,x,y);coverage=hardness<1?strokeCoverage->addDensity(x,y,density):strokeCoverage->add(x,y,coverage);p=strokeCoverage->baseMaskPixel(x,y);}coverage*=clip;auto value=coverage==1?gray:uint8_t(std::lround(p+(gray-p)*coverage));touched|=value!=p;p=value;}
    }
    if(touched)++l.mask->contentVersion;
    return touched?PixelRect{left,top,right,bottom}:PixelRect{};
}
void fillMask(Layer& l,uint8_t gray){if(!l.mask||!l.maskEnabled)throw std::runtime_error("Select an enabled mask to paint.");l.mask=std::make_shared<GrayImage>(1,1,gray);}
void invertMask(Layer& l){if(!l.mask||!l.maskEnabled)throw std::runtime_error("Select an enabled mask to paint.");if(l.mask.use_count()!=1)l.mask=std::make_shared<GrayImage>(*l.mask);for(auto& p:l.mask->pixels)p=255-p;++l.mask->contentVersion;}
// DocumentHistory.swift: count immutable assets retained ONLY by history,
// including redo. Current document buffers never consume the history allowance.
uint64_t History::retainedBytes(const Document& current)const{
    std::unordered_set<const Image*> images;std::unordered_set<const GrayImage*> gray;
    std::unordered_set<const SelectionMask*> masks;std::unordered_set<const void*> tiles;uint64_t bytes=0;
    auto visit=[&](const Document& d,bool charge){
        for(const auto& l:d.layers){if(l.image&&images.insert(l.image.get()).second&&charge)bytes+=l.image->pixels.size()*4;if(l.mask&&gray.insert(l.mask.get()).second&&charge)bytes+=l.mask->pixels.size();}
        if(d.pixelSelection)for(auto source:{d.pixelSelection->mask,d.pixelSelection->softMask})if(source){if(masks.insert(source.get()).second&&charge)bytes+=source->tiles.size()*96;for(const auto& t:source->tiles)if(t.second.pixels&&tiles.insert(t.second.pixels.get()).second&&charge)bytes+=8192;}
    };
    visit(current,false);for(const auto& d:past_)visit(d.document,true);for(const auto& d:future_)visit(d.document,true);return bytes;
}
void History::trim(const Document& current){
    while(!past_.empty()||!future_.empty()){
        auto count=past_.size()+future_.size();if(count<=entryLimit_&&(count<=1||retainedBytes(current)<=retainedByteLimit_))break;
        // Preserve the closest single transaction even if it is larger than the
        // byte allowance, as Windows already did for its last undo snapshot.
        if(!past_.empty())past_.erase(past_.begin());else future_.erase(future_.begin());
    }
}
void History::push(const Document& d,const Document& current,int command){past_.push_back({d,command});future_.clear();trim(current);}
bool History::undo(Document& d){if(past_.empty())return false;future_.push_back({d,past_.back().command});d=std::move(past_.back().document);past_.pop_back();trim(d);return true;}
bool History::redo(Document& d){if(future_.empty())return false;past_.push_back({d,future_.back().command});d=std::move(future_.back().document);future_.pop_back();trim(d);return true;}

}
