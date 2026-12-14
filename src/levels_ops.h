#pragma once
#include "pixel_selection.h"
#include "image_ops.h"
#include <array>
#include <numeric>
#include <cstring>
extern "C" {
#include "../vendor/LevelsPixels.h"
}
namespace comp {
// MIT Compositor Document/Levels.swift / LevelsAutomatic.swift.
enum class LevelsChannel {RGB,Red,Green,Blue};
struct LevelRange {
    double black=0,gamma=1,white=255,outputBlack=0,outputWhite=255;
    LevelRange normalized()const{auto clamp=[](double n,double lo,double hi,double fallback){return std::isfinite(n)?std::clamp(n,lo,hi):fallback;};auto s=*this;s.black=clamp(black,0,254,0);s.white=clamp(white,s.black+1,255,255);s.gamma=clamp(gamma,.1,9.99,1);s.outputBlack=clamp(outputBlack,0,255,0);s.outputWhite=clamp(outputWhite,0,255,255);return s;}
    double apply(double v)const{auto s=normalized();return (s.outputBlack+std::pow(std::clamp((v*255-s.black)/(s.white-s.black),0.,1.),1/s.gamma)*(s.outputWhite-s.outputBlack))/255;}
    bool operator==(const LevelRange& s)const{return black==s.black&&gamma==s.gamma&&white==s.white&&outputBlack==s.outputBlack&&outputWhite==s.outputWhite;}
};
struct LevelsSettings {
    LevelsChannel channel=LevelsChannel::RGB;std::array<LevelRange,4> ranges{};
    bool identity()const{return std::all_of(ranges.begin(),ranges.end(),[](const LevelRange& r){return r.normalized()==LevelRange{};});}
    LevelRange current()const{return ranges.at(size_t(channel));}
    void setCurrent(LevelRange range){ranges.at(size_t(channel))=range.normalized();}
    double apply(double v,LevelsChannel c)const{return ranges[0].apply(ranges.at(size_t(c)).apply(v));}
};
// MIT Document/LevelsAutomatic.swift: calibrate all channels from original RGB.
enum class LevelsSample {Black,Gray,White};
inline LevelsSettings sampledLevels(LevelsSettings settings,const std::array<double,3>& rgb,LevelsSample mode){
    settings.ranges[0]={};for(int c=1;c<=3;++c){auto range=settings.ranges[c];double v=rgb[c-1]*255;
        switch(mode){case LevelsSample::Black:range.black=std::min(range.white-1,std::max(0.,v));break;case LevelsSample::White:range.white=std::max(range.black+1,std::min(255.,v));break;case LevelsSample::Gray:{double fraction=(v-range.black)/(range.white-range.black);if(!(fraction>0&&fraction<1))continue;range.gamma=std::log(fraction)/std::log(.5);break;}}
        range.outputBlack=0;range.outputWhite=255;settings.ranges[c]=range.normalized();
    }return settings;
}
inline std::optional<std::array<double,3>> levelsOriginalSample(const Layer& source,double x,double y,int canvasWidth,int canvasHeight){
    if(!source.image||!std::isfinite(x)||!std::isfinite(y)||x<0||y<0||x>=canvasWidth||y>=canvasHeight)return {};
    double sx,sy;if(!localPoint(source,x,y,sx,sy)||!std::isfinite(sx)||!std::isfinite(sy)||sx<0||sy<0||sx>=source.image->width||sy>=source.image->height)return {};
    auto p=source.image->at(int(std::floor(sx)),int(std::floor(sy)));if(!p.a)return {};
    return std::array<double,3>{{std::min(1.,double(p.r)/p.a),std::min(1.,double(p.g)/p.a),std::min(1.,double(p.b)/p.a)}};
}
using LevelsHistogram=std::array<std::array<double,256>,4>;
inline double levelsHistogramScale(const std::array<double,256>& bins){double peak=0;std::vector<double> interior;for(int i=0;i<256;++i)if(std::isfinite(bins[i])&&bins[i]>0){peak=std::max(peak,bins[i]);if(i>0&&i<255)interior.push_back(bins[i]);}if(interior.empty())return peak;std::sort(interior.begin(),interior.end());return std::min(peak,interior[size_t((interior.size()-1)*.95)]*4);}
inline void levelsCancelled(const std::atomic<bool>* cancel){if(cancel&&cancel->load())throw std::runtime_error("Image operation canceled.");}
inline uint8_t levelsCoverage(const Layer& layer,const PixelSelectionPtr& selection,int canvasWidth,int canvasHeight,int x,int y){if(!selection)return 255;auto p=sourceDocumentPoint(layer,x+.5,y+.5,layer.image->width,layer.image->height);return uint8_t(std::lround(pixelSelectionCoverage(selection.get(),p.first,p.second,canvasWidth,canvasHeight)*255));}
inline std::shared_ptr<Image> levelsImage(const Layer& layer,const LevelsSettings& settings,const PixelSelectionPtr& selection,int canvasWidth,int canvasHeight,const std::atomic<bool>* cancel=nullptr){
    if(!layer.image)throw std::runtime_error("Select one visible image layer to adjust colors.");levelsCancelled(cancel);if(settings.identity()||selection&&selection->empty())return layer.image;
    auto out=std::make_shared<Image>(*layer.image);std::array<float,768> tables{};
    // C accepts RGBA; Windows stores BGRA. Reorder lookup tables, never alpha.
    for(int c=0;c<3;++c)for(int x=0;x<256;++x)tables[c*256+x]=float(settings.apply(x/255.,LevelsChannel(3-c)));
    for(int y=0;y<out->height;++y){levelsCancelled(cancel);levels_apply(reinterpret_cast<uint8_t*>(&out->at(0,y)),size_t(out->width),tables.data());if(selection)for(int x=0;x<out->width;++x){double a=levelsCoverage(layer,selection,canvasWidth,canvasHeight,x,y)/255.;auto& p=out->at(x,y);auto old=layer.image->at(x,y);for(int c=0;c<4;++c)(&p.b)[c]=uint8_t(std::lround((&old.b)[c]+((&p.b)[c]-(&old.b)[c])*a));}}
    return out;
}
inline LevelsHistogram levelsHistogram(const Layer& layer,const PixelSelectionPtr& selection,int canvasWidth,int canvasHeight,const std::atomic<bool>* cancel=nullptr){
    std::array<double,1024> raw{};LevelsHistogram bins{};if(!layer.image)throw std::runtime_error("Select one visible image layer to adjust colors.");std::vector<uint8_t> coverage(selection?size_t(layer.image->width):0);
    // The original histogram uses round(channel * 255 / alpha), which has
    // only 65536 possible inputs. Reuse the exact integer result so every
    // interactive frame avoids three floating point divisions per pixel.
    static const auto straight=[] {std::array<std::array<uint8_t,256>,256> table{};for(unsigned a=1;a<256;++a)for(unsigned c=0;c<256;++c)table[a][c]=uint8_t(std::min(255u,(2*c*255+a)/(2*a)));return table;}();
    for(int y=0;y<layer.image->height;++y){levelsCancelled(cancel);if(selection)for(int x=0;x<layer.image->width;++x)coverage[x]=levelsCoverage(layer,selection,canvasWidth,canvasHeight,x,y);auto pixels=reinterpret_cast<const uint8_t*>(&layer.image->at(0,y));for(int x=0;x<layer.image->width;++x){auto p=pixels+size_t(x)*4;if(!p[3])continue;double weight=p[3]/255.0*(selection?coverage[x]/255.0:1);for(int c=0;c<3;++c){int value=straight[p[3]][p[c]];raw[size_t((c+1)*256+value)]+=weight;raw[size_t(value)]+=weight/3.0;}}}
    for(int c=0;c<4;++c)std::copy_n(raw.data()+std::array<int,4>{{0,3,2,1}}[c]*256,256,bins[c].begin());return bins;
}
enum class LevelsAuto {Contrast,Color,Neutral};
inline LevelsSettings automaticLevels(const LevelsHistogram& histogram,LevelsAuto mode){
    LevelsSettings result;auto endpoints=[](const auto& bins)->std::optional<std::pair<double,double>>{double total=std::accumulate(bins.begin(),bins.end(),0.),sum=0;if(total<=0)return {};int low=0,high=255;for(int i=0;i<256;++i){sum+=bins[i];if(sum>total*.001){low=i;break;}}sum=0;for(int i=255;i>=0;--i){sum+=bins[i];if(sum>total*.001){high=i;break;}}if(low>=high)return {};return {{double(low),double(high)}};};
    if(mode==LevelsAuto::Contrast){double low=255,high=0;for(int c=1;c<4;++c)if(auto e=endpoints(histogram[c])){low=std::min(low,e->first);high=std::max(high,e->second);}if(low<high){result.ranges[0].black=low;result.ranges[0].white=high;}}
    else for(int c=1;c<4;++c)if(auto e=endpoints(histogram[c])){auto& range=result.ranges[c];range.black=e->first;range.white=e->second;if(mode==LevelsAuto::Neutral){double total=std::accumulate(histogram[c].begin(),histogram[c].end(),0.),mean=0;for(int i=0;i<256;++i)mean+=range.apply(i/255.)*histogram[c][i];mean/=total;if(mean>0&&mean<1)range.gamma=std::clamp(std::log(mean)/std::log(.5),.1,9.99);}}
    return result;
}
inline Layer levelsPreviewSource(Layer layer,const std::atomic<bool>* cancel=nullptr,int maxSide=8000){
    if(!layer.image)throw std::runtime_error("Select one visible image layer to adjust colors.");int side=std::max(layer.image->width,layer.image->height);if(maxSide<=0)throw std::runtime_error("Invalid preview limit.");if(side<=maxSide)return layer;double factor=double(maxSide)/side;int w=std::max(1,int(layer.image->width*factor)),h=std::max(1,int(layer.image->height*factor));auto out=std::make_shared<Image>(w,h);
    for(int y=0;y<h;++y){levelsCancelled(cancel);for(int x=0;x<w;++x){double c[4]{};for(int i=0;i<4;++i)c[i]=resizepixels::sampleChannel((x+.5)*layer.image->width/w,(y+.5)*layer.image->height/h,layer.image->width,layer.image->height,ResizeSampling::Smooth,[&](int a,int b){return double((&layer.image->at(a,b).b)[i]);});out->at(x,y)=resizepixels::pixel(c);}}layer.image=out;return layer;
}
inline bool canApplyLevels(const Document& d,bool mask,bool multiple){if(mask||multiple||d.active<0||d.active>=int(d.layers.size())||d.pixelSelection&&d.pixelSelection->empty())return false;auto& l=d.layers[d.active];if(l.isGroup||!l.image)return false;for(auto& e:layerEntries(d))if(e.index==d.active)return e.visible;return false;}
// A session-local editable transaction; source pixels are never adjusted twice.
struct LevelsRecall {
    std::string documentID,layerID;int width=0,height=0;Placement placement;
    std::shared_ptr<Image> baseImage;std::weak_ptr<Image> appliedImage;PixelSelectionPtr selection;LevelsSettings settings;
    bool matches(const Document& d)const{return d.id==documentID&&d.width==width&&d.height==height&&d.active>=0&&d.active<int(d.layers.size())&&d.layers[d.active].id==layerID&&d.layers[d.active].image==appliedImage.lock()&&samePlacement(d.layers[d.active],placement)&&samePixelSelection(d.pixelSelection,selection);}
};
inline std::optional<Document> revisedLevels(const Document& d,const std::shared_ptr<Image>& baseImage,const LevelsSettings& settings,const std::atomic<bool>* cancel=nullptr){
    if(!canApplyLevels(d,false,false)||!baseImage)return {};auto source=d.layers[d.active];source.image=baseImage;
    auto image=levelsImage(source,settings,d.pixelSelection,d.width,d.height,cancel);auto old=d.layers[d.active].image;
    if(image==old||image->width==old->width&&image->height==old->height&&image->pixels.size()==old->pixels.size()&&!std::memcmp(image->pixels.data(),old->pixels.data(),old->pixels.size()*sizeof(Pixel)))return {};
    auto next=d;next.layers[next.active].image=image;validate(next);return next;
}
inline std::optional<Document> appliedLevels(const Document& d,const LevelsSettings& settings,const std::atomic<bool>* cancel=nullptr){if(!canApplyLevels(d,false,false))return {};return revisedLevels(d,d.layers[d.active].image,settings,cancel);}
}
