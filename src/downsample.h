#pragma once
#include "image_ops.h"
#include "camera_raw_rows.h"
#include "downsample_accel.h"
#include <list>
#include <mutex>
#include <type_traits>
#include <emmintrin.h>
#include <cstring>
namespace comp {
// MIT DownsampleCache.swift: exact powers of two, ceil odd dimensions, six
// levels. Windows uses the same CPU Lanczos-3 replacement as Image Size.
inline int downsampleLevel(double factor){return std::isfinite(factor)&&factor>0&&factor<.5?int(std::min(6.,std::floor(std::log2(1/factor)))):0;}
inline GrayImage halveMask(const GrayImage& source){
    GrayImage horizontal((source.width+1)/2,source.height,0),out(horizontal.width,(source.height+1)/2,0);
    // Gray coverage repeats its odd last row/column instead of fading to clear.
    auto filtered=[](int position,int count,auto fetch){double value=0,sum=0,center=position*2+.5;int first=int(std::floor(center-6));for(int i=first;i<=first+12;++i){double weight=resizepixels::halfWeights()[size_t(i-first)];sum+=weight;value+=fetch(std::clamp(i,0,count-1))*weight;}return resizepixels::byte(value/sum);};
    for(int y=0;y<horizontal.height;++y)for(int x=0;x<horizontal.width;++x)horizontal.at(x,y)=filtered(x,source.width,[&](int i){return source.at(i,y);});
    for(int y=0;y<out.height;++y)for(int x=0;x<out.width;++x)out.at(x,y)=filtered(y,source.height,[&](int i){return horizontal.at(x,i);});return out;
}
inline Image halveSource(const Image& source);
inline GrayImage halveSource(const GrayImage& source){return halveMask(source);}
// Recompute only output pixels whose Lanczos support intersects a changed
// source rectangle. Preserve the same two-pass intermediate byte rounding as
// resizepixels::halve; no reduced-quality preview is substituted.
inline void updateHalvedImageArea(const Image& source,Image& out,PixelRect r,bool allowAvx2=true){
    if(r.empty())return;
    if(allowAvx2&&hasDownsampleAvx2()){downsampleImageRowsAvx2(source,out,r,resizepixels::halfWeights().data());return;}
    const auto& weights=resizepixels::halfWeights();double sum=0;for(double weight:weights)sum+=weight;auto divisor=_mm_set1_pd(sum);
    auto add=[](__m128d& bg,__m128d& ra,const Pixel& p,double weight){uint32_t packed;std::memcpy(&packed,&p,4);auto bytes=_mm_cvtsi32_si128(int(packed));auto words=_mm_unpacklo_epi8(bytes,_mm_setzero_si128());auto channels=_mm_unpacklo_epi16(words,_mm_setzero_si128());auto w=_mm_set1_pd(weight);bg=_mm_add_pd(bg,_mm_mul_pd(_mm_cvtepi32_pd(channels),w));ra=_mm_add_pd(ra,_mm_mul_pd(_mm_cvtepi32_pd(_mm_srli_si128(channels,8)),w));};
    auto pixel=[&](__m128d bg,__m128d ra){double channels[4];_mm_storeu_pd(channels,_mm_div_pd(bg,divisor));_mm_storeu_pd(channels+2,_mm_div_pd(ra,divisor));return resizepixels::pixel(channels);};
    for(int block=r.top;block<r.bottom;block+=64){int end=std::min(block+64,r.bottom),firstRow=std::max(0,2*block-6),lastRow=std::min(source.height,2*(end-1)+7);Image horizontal(r.right-r.left,lastRow-firstRow);
        for(int sy=firstRow;sy<lastRow;++sy)for(int x=r.left;x<r.right;++x){auto bg=_mm_setzero_pd(),ra=_mm_setzero_pd();int firstX=2*x-6;if(firstX>=0&&firstX+12<source.width){for(int i=0;i<13;++i)add(bg,ra,source.at(firstX+i,sy),weights[size_t(i)]);}else for(int i=0;i<13;++i){int sx=firstX+i;if(sx>=0&&sx<source.width)add(bg,ra,source.at(sx,sy),weights[size_t(i)]);}horizontal.at(x-r.left,sy-firstRow)=pixel(bg,ra);}
        for(int y=block;y<end;++y){const Pixel* rows[13]{};for(int j=0;j<13;++j){int sy=2*y-6+j;if(sy>=firstRow&&sy<lastRow)rows[j]=&horizontal.at(0,sy-firstRow);}for(int x=r.left;x<r.right;++x){auto bg=_mm_setzero_pd(),ra=_mm_setzero_pd();for(int j=0;j<13;++j)if(rows[j])add(bg,ra,rows[j][x-r.left],weights[size_t(j)]);out.at(x,y)=pixel(bg,ra);}}
    }
}
inline PixelRect updateHalvedImage(const Image& source,Image& out,PixelRect dirty){
    if(dirty.empty())return {};PixelRect r{std::max(0,(dirty.left-8)/2),std::max(0,(dirty.top-8)/2),std::min(out.width,(dirty.right+9)/2),std::min(out.height,(dirty.bottom+9)/2)};updateHalvedImageArea(source,out,r);++out.contentVersion;return r;
}
// Build a cold reduction in bounded independent row bands. Each output pixel
// retains the same horizontal Gray/BGRA rounding and vertical filter order.
inline Image halveSource(const Image& source){
    Image out((source.width+1)/2,(source.height+1)/2);static CameraRawRowPool pool(1);int count=source.pixels.size()>=262144?std::min(source.pixels.size()>=4000000?8:4,pool.capacity()):1;
    std::vector<std::future<void>> jobs;jobs.reserve(size_t(count-1));std::exception_ptr error;auto work=[&](int i){updateHalvedImageArea(source,out,{0,out.height*i/count,out.width,out.height*(i+1)/count});};
    try{for(int i=1;i<count;++i)jobs.push_back(pool.submit([&,i]{work(i);}));work(0);}catch(...){error=std::current_exception();}for(auto& job:jobs)try{job.get();}catch(...){if(!error)error=std::current_exception();}if(error)std::rethrow_exception(error);return out;
}
// Update exactly the affected Lanczos-3 output, including clamped mask edges.
// The horizontal pass is rounded to Gray8 before the vertical pass, exactly
// as in halveMask; the output therefore matches a complete rebuild.
inline void updateHalvedMaskArea(const GrayImage& source,GrayImage& out,PixelRect r){
    if(r.empty())return;
    const auto& weights=resizepixels::halfWeights();
    for(int block=r.top;block<r.bottom;block+=64){int end=std::min(block+64,r.bottom),firstRow=std::max(0,2*block-6),lastRow=std::min(source.height,2*(end-1)+7);GrayImage horizontal(r.right-r.left,lastRow-firstRow,0);
        for(int sy=firstRow;sy<lastRow;++sy)for(int x=r.left;x<r.right;++x){double value=0,sum=0;int firstX=2*x-6;for(int i=0;i<13;++i){double weight=weights[size_t(i)];sum+=weight;value+=source.at(std::clamp(firstX+i,0,source.width-1),sy)*weight;}horizontal.at(x-r.left,sy-firstRow)=resizepixels::byte(value/sum);}
        for(int y=block;y<end;++y)for(int x=r.left;x<r.right;++x){double value=0,sum=0;int firstY=2*y-6;for(int i=0;i<13;++i){double weight=weights[size_t(i)];sum+=weight;int sy=std::clamp(firstY+i,0,source.height-1);value+=horizontal.at(x-r.left,sy-firstRow)*weight;}out.at(x,y)=resizepixels::byte(value/sum);}
    }
}
inline PixelRect updateHalvedMask(const GrayImage& source,GrayImage& out,PixelRect dirty){
    if(dirty.empty())return {};PixelRect r{std::max(0,(dirty.left-8)/2),std::max(0,(dirty.top-8)/2),std::min(out.width,(dirty.right+9)/2),std::min(out.height,(dirty.bottom+9)/2)};updateHalvedMaskArea(source,out,r);++out.contentVersion;return r;
}
inline void updateHalvedSource(const Image& source,Image& out,PixelRect dirty){updateHalvedImage(source,out,dirty);}
inline void updateHalvedSource(const GrayImage& source,GrayImage& out,PixelRect dirty){updateHalvedMask(source,out,dirty);}
inline void updateHalvedSourceArea(const Image& source,Image& out,PixelRect region){updateHalvedImageArea(source,out,region);}
inline void updateHalvedSourceArea(const GrayImage& source,GrayImage& out,PixelRect region){updateHalvedMaskArea(source,out,region);}
template<class T>struct ReducedSource {std::shared_ptr<const T> image;int level=0;};
template<class T>class DownsampleCache {
    struct Entry {std::weak_ptr<const T> source;uint64_t revision,contentVersion;std::vector<std::shared_ptr<T>> levels;};
    std::list<Entry> entries_;size_t budget_;
public:
    explicit DownsampleCache(size_t budget=4000000):budget_(budget){}
    size_t pixels()const {size_t sum=0;for(const auto& e:entries_)for(const auto& p:e.levels)sum+=p->pixels.size();return sum;}
    ReducedSource<T> get(const std::shared_ptr<const T>& source,int wanted,uint64_t revision){
        if(wanted<1||source->width==1&&source->height==1)return {source,0};wanted=std::min(wanted,6);
        for(auto i=entries_.begin();i!=entries_.end();)if(i->source.expired())i=entries_.erase(i);else ++i;
        auto found=std::find_if(entries_.begin(),entries_.end(),[&](const Entry& e){return e.source.lock()==source&&e.revision==revision&&e.contentVersion==source->contentVersion;});
        if(found==entries_.end()){entries_.push_front({source,revision,source->contentVersion,{}});found=entries_.begin();}else entries_.splice(entries_.begin(),entries_,found);
        auto& levels=entries_.front().levels;
        while(int(levels.size())<wanted){std::shared_ptr<const T> previous=levels.empty()?source:levels.back();if(previous->width==1&&previous->height==1)break;levels.push_back(std::make_shared<T>(halveSource(*previous)));}
        int applied=std::min(wanted,int(levels.size()));ReducedSource<T> result{levels[size_t(applied-1)],applied};
        // Enforce the actual retained budget, even if a single chain is too big.
        // The caller keeps the current result alive only for its draw.
        while(pixels()>budget_&&!entries_.empty())entries_.pop_back();return result;
    }
    void update(const std::shared_ptr<const T>& source,PixelRect dirty,uint64_t revision){
        for(auto& entry:entries_)if(entry.source.lock()==source&&entry.revision==revision){auto area=dirty;std::shared_ptr<const T> previous=source;for(auto& level:entry.levels){if constexpr(std::is_same_v<T,Image>)area=updateHalvedImage(*previous,*level,area);else area=updateHalvedMask(*previous,*level,area);previous=level;}entry.contentVersion=source->contentVersion;break;}
    }
    void updateRegions(const std::shared_ptr<const T>& source,const std::vector<PixelRect>& dirty,uint64_t revision){
        for(auto& entry:entries_)if(entry.source.lock()==source&&entry.revision==revision){auto regions=dirty;std::shared_ptr<const T> previous=source;
            for(auto& level:entry.levels){std::vector<PixelRect> strips(size_t((level->height+15)/16));for(auto a:regions)if(!a.empty()){PixelRect r{std::max(0,(a.left-8)/2),std::max(0,(a.top-8)/2),std::min(level->width,(a.right+9)/2),std::min(level->height,(a.bottom+9)/2)};if(r.empty())continue;for(int i=r.top/16;i<=(r.bottom-1)/16;++i){auto& v=strips[size_t(i)];PixelRect q{r.left,std::max(r.top,i*16),r.right,std::min(r.bottom,(i+1)*16)};if(v.empty())v=q;else{v.left=std::min(v.left,q.left);v.right=std::max(v.right,q.right);v.top=std::min(v.top,q.top);v.bottom=std::max(v.bottom,q.bottom);}}}
                std::vector<PixelRect> patches;size_t pixels=0;for(auto r:strips)if(!r.empty()){patches.push_back(r);pixels+=size_t(r.right-r.left)*(r.bottom-r.top);}auto work=[&](int first,int last){for(int i=first;i<last;++i){updateHalvedSourceArea(*previous,*level,patches[size_t(i)]);}};
                int count=pixels>=16000?std::min({4,cameraRawRowPool().capacity(),int(patches.size())}):1;std::vector<std::future<void>> jobs;jobs.reserve(size_t(count-1));std::exception_ptr error;try{for(int i=1;i<count;++i)jobs.push_back(cameraRawRowPool().submit([&,i]{work(int(patches.size())*i/count,int(patches.size())*(i+1)/count);}));work(0,int(patches.size())/count);}catch(...){error=std::current_exception();}for(auto& j:jobs)try{j.get();}catch(...){if(!error)error=std::current_exception();}if(error)std::rethrow_exception(error);++level->contentVersion;previous=level;regions=std::move(patches);
            }entry.contentVersion=source->contentVersion;break;
        }
    }
    bool seedLevelOne(const std::shared_ptr<const T>& source,const std::shared_ptr<const T>& reduced,uint64_t revision){
        if(!source||!reduced||reduced->pixels.size()>budget_||reduced->width!=(source->width+1)/2||reduced->height!=(source->height+1)/2)return false;
        entries_.push_front({source,revision,source->contentVersion,{std::make_shared<T>(*reduced)}});while(pixels()>budget_&&!entries_.empty())entries_.pop_back();return true;
    }
    bool relocate(const std::shared_ptr<const T>& oldSource,const std::shared_ptr<const T>& newSource,int dx,int dy,uint64_t revision,uint8_t outside=0){
        {
            auto found=std::find_if(entries_.begin(),entries_.end(),[&](const Entry& e){return e.source.lock()==oldSource&&e.revision==revision&&e.contentVersion==oldSource->contentVersion&&!e.levels.empty();});
            if(found==entries_.end()||dx<0||dy<0||dx+oldSource->width>newSource->width||dy+oldSource->height>newSource->height)return false;
            int alignment=1<<found->levels.size();if(dx%alignment||dy%alignment)return false;
            size_t needed=0;int w=newSource->width,h=newSource->height;for(size_t i=0;i<found->levels.size();++i){w=(w+1)/2;h=(h+1)/2;needed+=size_t(w)*h;}if(needed>budget_)return false;
            Entry moved{newSource,revision,newSource->contentVersion,{}};std::shared_ptr<const T> oldPrev=oldSource,newPrev=newSource;int ox=dx,oy=dy;
            for(auto& oldLevel:found->levels){std::shared_ptr<T> next;if constexpr(std::is_same_v<T,Image>)next=std::make_shared<T>((newPrev->width+1)/2,(newPrev->height+1)/2);else next=std::make_shared<T>((newPrev->width+1)/2,(newPrev->height+1)/2,outside);int nx=ox/2,ny=oy/2;
                for(int y=0;y<oldLevel->height;++y)std::copy_n(&oldLevel->at(0,y),oldLevel->width,&next->at(nx,ny+y));
                int x0=ox,y0=oy,x1=ox+oldPrev->width,y1=oy+oldPrev->height;auto patch=[&](int l,int t,int r,int b){PixelRect area{std::max(0,l),std::max(0,t),std::min(newPrev->width,r),std::min(newPrev->height,b)};updateHalvedSource(*newPrev,*next,area);};
                // Only the old image perimeter can differ after transparent padding.
                patch(x0-8,y0-8,x0+8,y1+8);patch(x1-8,y0-8,x1+8,y1+8);patch(x0-8,y0-8,x1+8,y0+8);patch(x0-8,y1-8,x1+8,y1+8);
                moved.levels.push_back(next);oldPrev=oldLevel;newPrev=next;ox=nx;oy=ny;
            }
            entries_.push_front(std::move(moved));while(pixels()>budget_&&!entries_.empty())entries_.pop_back();return true;
        }
    }
};
// Share immutable final reduction levels between the renderer and UI. The
// revision/content checks and independent pixel budget bound reuse and memory.
class SharedTerminalImageCache {
    struct Entry {std::weak_ptr<const Image> source;uint64_t revision,version;int requested,level;std::shared_ptr<const Image> reduced;};
    mutable std::mutex mutex_;std::list<Entry> entries_;size_t budget_,chainThreshold_;
    size_t pixelsUnlocked()const{size_t n=0;for(const auto& e:entries_)n+=e.reduced->pixels.size();return n;}
public:
    explicit SharedTerminalImageCache(size_t budget=8000000,size_t chainThreshold=0):budget_(budget),chainThreshold_(chainThreshold){}
    size_t pixels()const{std::lock_guard<std::mutex> lock(mutex_);return pixelsUnlocked();}
    std::optional<ReducedSource<Image>> find(const std::shared_ptr<const Image>& source,int requested,uint64_t revision){
        std::lock_guard<std::mutex> lock(mutex_);for(auto i=entries_.begin();i!=entries_.end();++i)if(i->source.lock()==source&&i->revision==revision&&i->version==source->contentVersion&&i->requested==requested){auto result=ReducedSource<Image>{i->reduced,i->level};entries_.splice(entries_.begin(),entries_,i);return result;}return {};
    }
    void reuseRevision(const std::shared_ptr<const Image>& source,uint64_t before,uint64_t after){
        if(before==after)return;std::lock_guard<std::mutex> lock(mutex_);std::vector<Entry> copies;
        for(const auto& e:entries_)if(e.source.lock()==source&&e.revision==before&&e.version==source->contentVersion){bool exists=std::any_of(entries_.begin(),entries_.end(),[&](const Entry& x){return x.source.lock()==source&&x.revision==after&&x.version==e.version&&x.requested==e.requested;});if(!exists){auto copy=e;copy.revision=after;copies.push_back(std::move(copy));}}
        for(auto& copy:copies)entries_.push_front(std::move(copy));while(pixelsUnlocked()>budget_&&!entries_.empty())entries_.pop_back();
    }
    ReducedSource<Image> get(const std::shared_ptr<const Image>& source,int requested,uint64_t revision,DownsampleCache<Image>& local){
        requested=std::clamp(requested,0,6);if(!requested)return {source,0};uint64_t chain=0;int w=source->width,h=source->height,level=0;
        while(level<requested&&(w>1||h>1)){w=(w+1)/2;h=(h+1)/2;chain+=uint64_t(w)*h;++level;}
        if(!level||chain<=chainThreshold_||uint64_t(w)*h>budget_)return local.get(source,requested,revision);
        auto version=source->contentVersion;{
            std::lock_guard<std::mutex> lock(mutex_);for(auto it=entries_.begin();it!=entries_.end();)if(it->source.expired())it=entries_.erase(it);else ++it;
            auto found=std::find_if(entries_.begin(),entries_.end(),[&](const Entry& e){return e.source.lock()==source&&e.revision==revision&&e.version==version&&e.requested==requested;});
            if(found!=entries_.end()){auto result=ReducedSource<Image>{found->reduced,found->level};entries_.splice(entries_.begin(),entries_,found);return result;}
        }
        auto computed=local.get(source,requested,revision);if(source->contentVersion!=version)return computed;
        auto immutable=std::make_shared<Image>(*computed.image);std::lock_guard<std::mutex> lock(mutex_);
        // A racing renderer may have installed the same version while this
        // thread was computing; prefer its already immutable frame.
        for(auto& e:entries_)if(e.source.lock()==source&&e.revision==revision&&e.version==version&&e.requested==requested)return {e.reduced,e.level};
        entries_.push_front({source,revision,version,requested,computed.level,immutable});while(pixelsUnlocked()>budget_&&!entries_.empty())entries_.pop_back();return {immutable,computed.level};
    }
};
// Worker-rendered gray reductions can seed a detached brush mask without a
// whole-image rebuild on the UI thread. Published levels are immutable.
class SharedBrushMaskCache {
    struct Entry{std::weak_ptr<const GrayImage> source;uint64_t revision,version;std::shared_ptr<const GrayImage> reduced;int requested,level;};
    std::mutex mutex_;std::list<Entry> entries_;size_t pixels_=0;static constexpr size_t Budget=4000000;
    void trim(){for(auto it=entries_.begin();it!=entries_.end();)if(it->source.expired()){pixels_-=it->reduced->pixels.size();it=entries_.erase(it);}else ++it;while(pixels_>Budget&&!entries_.empty()){pixels_-=entries_.back().reduced->pixels.size();entries_.pop_back();}}
public:
    std::shared_ptr<const GrayImage> find(const std::shared_ptr<const GrayImage>& source,uint64_t revision){
        std::lock_guard<std::mutex> lock(mutex_);for(auto i=entries_.begin();i!=entries_.end();++i)if(i->source.lock()==source&&i->revision==revision&&i->version==source->contentVersion&&i->requested==1&&i->level==1){auto result=i->reduced;entries_.splice(entries_.begin(),entries_,i);return result;}return {};
    }
    void reuseRevision(const std::shared_ptr<const GrayImage>& source,uint64_t before,uint64_t after){
        if(!source||before==after)return;std::lock_guard<std::mutex> lock(mutex_);std::vector<Entry> copies;for(const auto& e:entries_)if(e.source.lock()==source&&e.revision==before&&e.version==source->contentVersion){bool exists=std::any_of(entries_.begin(),entries_.end(),[&](const Entry& x){return x.source.lock()==source&&x.revision==after&&x.version==e.version&&x.requested==e.requested;});if(!exists){auto copy=e;copy.revision=after;copies.push_back(std::move(copy));}}for(auto& copy:copies){pixels_+=copy.reduced->pixels.size();entries_.push_front(std::move(copy));}trim();
    }
    ReducedSource<GrayImage> get(const std::shared_ptr<const GrayImage>& source,int wanted,uint64_t revision,DownsampleCache<GrayImage>& local){
        wanted=std::clamp(wanted,0,6);if(!wanted)return {source,0};{std::lock_guard<std::mutex> lock(mutex_);trim();for(auto i=entries_.begin();i!=entries_.end();++i)if(i->source.lock()==source&&i->revision==revision&&i->version==source->contentVersion&&i->requested==wanted){auto result=ReducedSource<GrayImage>{i->reduced,i->level};entries_.splice(entries_.begin(),entries_,i);return result;}}
        auto version=source->contentVersion;auto value=local.get(source,wanted,revision);if(!value.level||value.image->pixels.size()>Budget||source->contentVersion!=version)return value;auto copy=std::make_shared<GrayImage>(*value.image);std::lock_guard<std::mutex> lock(mutex_);for(auto& e:entries_)if(e.source.lock()==source&&e.revision==revision&&e.version==version&&e.requested==wanted)return {e.reduced,e.level};entries_.push_front({source,revision,version,copy,wanted,value.level});pixels_+=copy->pixels.size();trim();return {copy,value.level};
    }
};

}
