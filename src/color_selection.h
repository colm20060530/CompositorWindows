#pragma once
#include "pixel_selection.h"
#include <cstdlib>
extern "C" {
#include "../vendor/WandPixels.h"
}
// MagicWand.swift and ColorRangeSelection.swift (Wonder Assembly LLC, MIT).
// Unmodified WandPixels.c accepts four-channel data. BGRA channel permutation
// preserves its per-channel comparisons; color sample triples use BGR too.
namespace comp {
struct WandSettings {int tolerance=32,radius=0;bool contiguous=true,allLayers=false;};
inline Image selectionSample(const Document& document,bool allLayers){
    if(allLayers)return composite(document);Document single;single.width=document.width;single.height=document.height;
    if(document.active>=0&&document.active<int(document.layers.size())){auto l=document.layers[document.active];if(!l.isGroup&&l.image){l.parentID.clear();l.maskSourceID.clear();l.mask.reset();l.maskPlacement.reset();l.maskEnabled=false;l.visible=true;l.opacity=1;l.blend=Blend::Normal;single.layers={l};single.active=0;}}
    return composite(single);
}
inline PixelSelectionPtr binarySelection(const std::vector<uint8_t>& bytes,int width,int height){
    checkSize(width,height);if(bytes.size()!=size_t(width)*height)throw std::runtime_error("Invalid selection mask.");
    if(std::none_of(bytes.begin(),bytes.end(),[](uint8_t b){return b!=0;}))return {};
    int32_t *points=nullptr,*loops=nullptr;size_t pointCount=0,loopCount=0;int status=wand_trace(bytes.data(),width,height,&points,&pointCount,&loops,&loopCount);free(points);free(loops);
    if(status==-2)throw std::runtime_error("That selection is too detailed to outline. Try a different Tolerance, or turn on Contiguous.");if(status)throw std::runtime_error("There is not enough memory to make that selection.");
    auto mask=std::make_shared<SelectionMask>();for(int ty=0;ty*64<height;++ty)for(int tx=0;tx*64<width;++tx){auto tile=std::make_shared<std::array<uint16_t,4096>>();for(int y=0;y<64&&ty*64+y<height;++y)for(int x=0;x<64&&tx*64+x<width;++x)if(bytes[size_t(ty*64+y)*width+tx*64+x])(*tile)[size_t(y)*64+x]=0xffff;storeSelectionTile(*mask,tx,ty,std::move(tile));}
    auto selected=std::make_shared<PixelSelection>();selected->mask=std::move(mask);return selected;
}
inline PixelSelectionPtr magicWand(const Image& image,double x,double y,WandSettings settings){
    if(!std::isfinite(x)||!std::isfinite(y)||x<0||y<0||x>=image.width||y>=image.height)return {};
    checkSize(image.width,image.height);settings.tolerance=std::clamp(settings.tolerance,0,255);settings.radius=std::clamp(settings.radius,0,2);
    std::vector<uint8_t> mask(size_t(image.width)*image.height);long count=wand_mask(reinterpret_cast<const uint8_t*>(image.pixels.data()),image.width,image.height,size_t(image.width)*4,size_t(x),size_t(y),settings.radius,settings.tolerance,settings.contiguous,mask.data());
    if(count<0)throw std::runtime_error("There is not enough memory to make that selection.");return count?binarySelection(mask,image.width,image.height):PixelSelectionPtr{};
}
using SampleColor=std::array<uint8_t,3>; // Straight BGR for the vendor byte order.
inline std::optional<SampleColor> colorRangeSample(const Image& image,double x,double y){
    if(!std::isfinite(x)||!std::isfinite(y)||x<0||y<0||x>=image.width||y>=image.height)return {};int ix=int(x),iy=int(y),sums[4]={};
    for(int yy=iy-1;yy<=iy+1;++yy)for(int xx=ix-1;xx<=ix+1;++xx)if(xx>=0&&yy>=0&&xx<image.width&&yy<image.height){auto p=image.at(xx,yy);sums[0]+=p.b;sums[1]+=p.g;sums[2]+=p.r;sums[3]+=p.a;}
    if(!sums[3])return {};SampleColor color{};for(int i=0;i<3;++i)color[i]=uint8_t(std::min(255,(sums[i]*255+sums[3]/2)/sums[3]));return color;
}
struct ColorRangeResult {PixelSelectionPtr selection;Image preview;};
inline Image colorRangePreviewSource(const Image& image){
    checkSize(image.width,image.height);double scale=std::min(584./image.width,400./image.height);Image source(std::max(1,int(image.width*scale)),std::max(1,int(image.height*scale)));
    for(int y=0;y<source.height;++y)for(int x=0;x<source.width;++x)source.at(x,y)=image.at(std::min(image.width-1,int(x/scale)),std::min(image.height-1,int(y/scale)));return source;
}
// The C kernel matches a color when max(channel differences) <= fuzziness.
// Cache the nearest include/exclude distances ONLY at the displayed sample
// pixels. A slider frame is then two integer comparisons per preview pixel;
// the final document selection still uses the unmodified vendor C kernel.
struct ColorRangePreviewCache {
    int width=0,height=0;std::vector<std::array<uint16_t,2>> intervals;
};
inline ColorRangePreviewCache prepareColorRangePreview(const Image& source,const std::vector<SampleColor>& include,const std::vector<SampleColor>& exclude){
    checkSize(source.width,source.height);if(source.width>584||source.height>400||include.size()+exclude.size()>256)throw std::runtime_error("Color range exceeds the preview complexity budget.");
    ColorRangePreviewCache cache;cache.width=source.width;cache.height=source.height;cache.intervals.resize(source.pixels.size());
    for(size_t i=0;i<source.pixels.size();++i){auto p=source.pixels[i];auto& limits=cache.intervals[i];limits={256,256};if(!p.a)continue;
        int rgb[3]={(p.b*255+p.a/2)/p.a,(p.g*255+p.a/2)/p.a,(p.r*255+p.a/2)/p.a};
        auto nearest=[&](const std::vector<SampleColor>& colors){int best=256;for(const auto& color:colors){int d=0;for(int c=0;c<3;++c)d=std::max(d,std::abs(rgb[c]-color[c]));best=std::min(best,d);}return uint16_t(best);};limits={nearest(include),nearest(exclude)};
    }return cache;
}
inline void updateColorRangePreview(const ColorRangePreviewCache& cache,int fuzziness,bool invert,Image& preview){
    if(cache.width<1||cache.height<1||cache.intervals.size()!=size_t(cache.width)*cache.height)throw std::runtime_error("Invalid selection mask.");
    if(preview.width!=cache.width||preview.height!=cache.height)preview=Image(cache.width,cache.height);int tolerance=std::clamp(fuzziness,0,200);
    for(size_t i=0;i<cache.intervals.size();++i){auto limits=cache.intervals[i];bool selected=tolerance>=limits[0]&&tolerance<limits[1];uint8_t v=selected!=invert?255:0;preview.pixels[i]={v,v,v,255};}
}
inline ColorRangeResult colorRangeSelection(const Image& image,const std::vector<SampleColor>& include,const std::vector<SampleColor>& exclude,int fuzziness,bool invert,bool buildPreview=true){
    checkSize(image.width,image.height);if(include.empty())return {};
    // Bound the original C kernel's pixels-times-samples work, without changing
    // color matching or silently dropping requested colors.
    if(include.size()+exclude.size()>256||uint64_t(image.width)*image.height*(include.size()+exclude.size())>64000000)throw std::runtime_error("Color range exceeds the preview complexity budget.");
    static_assert(sizeof(SampleColor)==3,"Packed color triples required");std::vector<uint8_t> mask(size_t(image.width)*image.height);
    color_range_mask(reinterpret_cast<const uint8_t*>(image.pixels.data()),image.width,image.height,size_t(image.width)*4,reinterpret_cast<const uint8_t*>(include.data()),int(include.size()),reinterpret_cast<const uint8_t*>(exclude.data()),int(exclude.size()),std::clamp(fuzziness,0,200),invert,mask.data());
    ColorRangeResult result;result.selection=binarySelection(mask,image.width,image.height);if(!buildPreview)return result;double scale=std::min(584./image.width,400./image.height);result.preview=Image(std::max(1,int(image.width*scale)),std::max(1,int(image.height*scale)));
    for(int y=0;y<result.preview.height;++y)for(int x=0;x<result.preview.width;++x){auto v=mask[size_t(std::min(image.height-1,int(y/scale)))*image.width+std::min(image.width-1,int(x/scale))];result.preview.at(x,y)={v,v,v,255};}return result;
}
}
