#include "psd_import.h"
#include "layer_groups.h"
#include "adjustment_ops.h"
#include "text_render.h"
#include "shape_ops.h"
#include <d2d1.h>
#include <wincodec.h>
#include <windows.h>
#include <fstream>
#include <map>
#include <set>
#include <cstring>
#include <climits>
#include "../vendor/zlib/zlib.h"

namespace comp { namespace psd {
[[noreturn]] void bad(){throw std::runtime_error("Invalid or truncated PSD/PSB file.");}
[[noreturn]] void unsupported(){throw std::runtime_error("This PSD contains unsupported layer data. No layers were imported; the source file is unchanged.");}
void canceled(const std::atomic<bool>* flag){if(flag&&flag->load())throw std::runtime_error("Operation cancelled.");}
struct Cursor {
    const uint8_t* data=nullptr;size_t size=0,pos=0;
    size_t left()const{return size-pos;}
    void need(uint64_t n)const{if(n>left())bad();}
    void skip(uint64_t n){need(n);pos+=size_t(n);}
    uint8_t u8(){need(1);return data[pos++];}
    uint16_t u16(){auto a=u8();return uint16_t(unsigned(a)*256+u8());}
    uint32_t u32(){auto a=u16();return uint32_t(a)*65536+u16();}
    uint64_t u64(){auto a=u32();return uint64_t(a)*0x100000000ULL+u32();}
    int i16(){auto v=u16();return v<32768?int(v):int(v)-65536;}
    int64_t i32(){auto v=u32();return v<=0x7fffffff?int64_t(v):int64_t(v)-0x100000000LL;}
    uint64_t length(bool large){return large?u64():u32();}
    Cursor take(uint64_t n){need(n);Cursor c{data+pos,size_t(n),0};pos+=size_t(n);return c;}
    std::string key(){auto c=take(4);return std::string(reinterpret_cast<const char*>(c.data),4);}
    void padding(){while(left())if(u8()!=0)bad();}
};
#include "psd_adjustments.h"
#include "psd_text.h"
struct Rect {
    int64_t t=0,l=0,b=0,r=0;
    // Photoshop's source layer can exceed our surface limit. Its bounded
    // intersection may still fit; decoded surfaces remain limited below.
    int w()const{if(r<l||r-l>300000)bad();return int(r-l);}
    int h()const{if(b<t||b-t>300000)bad();return int(b-t);}
    bool operator==(const Rect& other)const{return t==other.t&&l==other.l&&b==other.b&&r==other.r;}
};
Rect rect(Cursor& c){Rect r;r.t=c.i32();r.l=c.i32();r.b=c.i32();r.r=c.i32();r.w();r.h();return r;}
Rect clipToCanvas(Rect r,int width,int height){
    if(!r.w()||!r.h())return r;
    r.l=std::clamp<int64_t>(r.l,0,width);
    r.r=std::max(r.l,std::clamp<int64_t>(r.r,0,width));
    r.t=std::clamp<int64_t>(r.t,0,height);
    r.b=std::max(r.t,std::clamp<int64_t>(r.b,0,height));
    return r;
}
uint64_t area(const Rect& r){auto w=r.w(),h=r.h();auto a=uint64_t(w)*h;if(w>MaxSide||h>MaxSide||a>MaxPixels)throw std::runtime_error("PSD exceeds the image size or pixel budget.");return a;}
void charge(uint64_t& budget,uint64_t n){if(n>budget)throw std::runtime_error("PSD exceeds the image size or pixel budget.");budget-=n;}
#include "psd_vector.h"
struct Record {
    Rect bounds,maskBounds,sourceBounds,sourceMaskBounds;uint8_t opacity=255,fill=255,maskDefault=255;
    bool hidden=false,clipping=false,hasMask=false,maskEnabled=true,maskLinked=true,smartObject=false,discardedEffects=false,extraChannels=false;
    int section=0;std::wstring name;std::string blend="norm";
    std::vector<std::pair<int,uint64_t>> channels;
    std::shared_ptr<const LayerAdjustment> adjustment;
    Cursor text;bool textMarker=false,unknownAdjustment=false;
    vectorPSD::Extras vector;
    bool maskFromRender=false,pixelsCropped=false,maskCropped=false,maskInverted=false;
};
std::wstring macName(Cursor c){
    if(!c.size)return L"Layer";
    int n=MultiByteToWideChar(10000,0,reinterpret_cast<const char*>(c.data),int(c.size),nullptr,0);
    if(!n)bad();std::wstring s(size_t(n),L'\0');MultiByteToWideChar(10000,0,reinterpret_cast<const char*>(c.data),int(c.size),s.data(),n);return s;
}
std::wstring unicodeName(Cursor c){
    auto count=c.u32();if(count>65536||uint64_t(count)*2>c.left())bad();std::wstring s;
    for(uint32_t i=0;i<count;++i){auto u=c.u16();if(u>=0xd800&&u<=0xdbff){if(++i>=count)bad();auto v=c.u16();if(v<0xdc00||v>0xdfff)bad();s.push_back(wchar_t(u));s.push_back(wchar_t(v));}
        else {if(u>=0xdc00&&u<=0xdfff)bad();s.push_back(wchar_t(u));}}
    while(!s.empty()&&!s.back())s.pop_back();if(s.find(L'\0')!=std::wstring::npos)bad();return s;
}
void extraInfo(Cursor& c,Record* layer,bool large,bool conversions=false,Cursor* deepLayers=nullptr){
    const std::set<std::string> longKeys={"LMsk","Lr16","Lr32","Layr","Mt16","Mt32","Mtrn","Alph","FMsk","lnk2","FEid","FXid","PxSD"};
    // Only metadata known not to alter pixels is ignored. Unknown rendering data
    // must not turn a complex PSD into a deceptively successful raster import.
    const std::set<std::string> metadata={"lyid","lclr","lnsr","shmd","fxrp","lspf","Lrvr"};
    std::set<std::string> seen;
    while(c.left()>=12){
        auto signature=c.key();if(signature!="8BIM"&&signature!="8B64")bad();auto key=c.key();
        auto n=c.length(signature=="8B64"||(large&&longKeys.count(key)));auto v=c.take(n);if(n&1)c.skip(1);
        if(!seen.insert(key).second)bad();
        if(key=="Lr16"&&deepLayers){
            if(deepLayers->size||!v.size)bad();
            *deepLayers=v;
            continue;
        }
        // Cached smart pixels need no embedded/external linked-file payload.
        // Skip only known Linked Layer keys after a smart-object loss is
        // already present in the mandatory review. Never follow any path.
        if(!layer){if(conversions&&(key=="lnkD"||key=="lnk2"||key=="lnk3"))continue;unsupported();}
        if(key=="luni")layer->name=unicodeName(v);
        else if(key=="vmsk"||key=="vsms"||key=="vogk"||key=="SoCo"||key=="vstk"){if(v.size>8000000)bad();layer->vector.emplace(key,v);}
        else if(key=="TySh"||key=="tySh"){if(layer->text.size||v.size>8000000)bad();layer->text=v;layer->textMarker=true;}
        else if(key=="txt2"){if(!conversions)unsupported();layer->textMarker=true;}
        else if(conversions&&(key=="SoLd"||key=="SoLE")){layer->smartObject=true;}
        else if(conversions&&(key=="lfx2"||key=="lrFX"||key=="lmfx")){layer->discardedEffects=true;}
        else if(key=="levl"||key=="curv"||key=="hue2"||key=="hue "){if(layer->adjustment)unsupported();layer->adjustment=adjustment(key,v);}
        else if(key=="expA"||key=="grdm"||key=="brit"||key=="blnc"||key=="nvrt"||key=="thrs"||key=="post"||key=="mixr"||key=="selc"||key=="blwh"||key=="phfl"||key=="vibA"){if(!conversions||layer->unknownAdjustment||layer->adjustment||v.size>8000000)unsupported();layer->unknownAdjustment=true;}
        else if(key=="iOpa"){layer->fill=v.u8();v.padding();}
        else if(key=="lsct"||key=="lsdk"){
            if(layer->section)bad();layer->section=int(v.u32());if(layer->section<0||layer->section>3)bad();
            if(v.left()){if(v.key()!="8BIM")bad();auto blend=v.key();if(layer->section==1||layer->section==2)layer->blend=blend;}
            if(v.left()){if(v.u32()!=0)unsupported();}v.padding();
        }else if(key=="clbl"||key=="infx"||key=="knko"){
            auto value=v.u8();v.padding();if(value!=(key=="knko"?0:1))unsupported();
        }else if(!metadata.count(key))unsupported();
    }
    c.padding();
}
Record record(Cursor& c,bool large,bool conversions=false){
    Record r;r.bounds=rect(c);auto count=c.u16();if(count>56)bad();std::set<int> ids;
    for(unsigned i=0;i<count;++i){int id=c.i16();auto length=c.length(large);if(!ids.insert(id).second||length<2)bad();
        if(id< -2)unsupported();if(id>2){if(!conversions)unsupported();r.extraChannels=true;}r.channels.push_back({id,length});}
    if(c.key()!="8BIM")bad();r.blend=c.key();r.opacity=c.u8();auto clip=c.u8();if(clip>1)bad();r.clipping=clip!=0;
    auto flags=c.u8();if(flags&0xe0)unsupported();r.hidden=(flags&2)!=0;if(c.u8())bad();
    auto extra=c.take(c.u32());auto mask=extra.take(extra.u32());
    if(mask.size){if(mask.size!=20)unsupported();r.hasMask=true;r.maskBounds=rect(mask);r.maskDefault=mask.u8();auto mf=mask.u8();
        // Density/feather and inverted vector-rendered masks remain unsupported.
        if(mf&~15)unsupported();r.maskFromRender=(mf&8)!=0;r.maskEnabled=(mf&2)==0;r.maskLinked=(mf&1)==0;r.maskInverted=(mf&4)!=0;if(r.maskInverted&&(!conversions||r.maskFromRender))unsupported();mask.padding();
        // Adobe's bit 0 stores mask coordinates relative to this layer.
        // Normalize to document space before the upstream layer-grid placement.
        if(mf&1){r.maskBounds.l+=r.bounds.l;r.maskBounds.r+=r.bounds.l;r.maskBounds.t+=r.bounds.t;r.maskBounds.b+=r.bounds.t;}
    }
    auto ranges=extra.take(extra.u32());if(ranges.size%8)bad();while(ranges.left())if(ranges.u32()!=0x0000ffff)unsupported();
    auto length=extra.u8();r.name=macName(extra.take(length));extra.skip((4-(length+1)%4)%4);extraInfo(extra,&r,large,conversions);
    if(r.section==3&&r.extraChannels)unsupported();
    if(r.smartObject&&(r.section||r.adjustment)||r.section==3&&r.discardedEffects)unsupported();
    if(r.unknownAdjustment&&(r.section||r.adjustment||r.smartObject||r.textMarker||!r.vector.empty()||r.discardedEffects))unsupported();
    if(r.textMarker&&(r.section||r.adjustment||r.smartObject))unsupported();
    if(!r.vector.empty()&&(r.section||r.adjustment||r.smartObject||r.textMarker))unsupported();
    if(r.vector.count("vmsk")&&r.vector.count("vsms"))unsupported();
    if(r.maskFromRender&&r.vector.empty())unsupported();
    if(r.hasMask!=bool(ids.count(-2)))bad();if(r.adjustment&&r.section)unsupported();if(r.name.empty())r.name=L"Layer";r.sourceBounds=r.bounds;r.sourceMaskBounds=r.maskBounds;return r;
}
// Adobe PSD/PSB ZIP channels are zlib streams. Inflate one row at a time:
// cropped large layers never require allocating the uncut source surface.
template<class Row> void zipRows(Cursor& input,int width,int height,int channels,bool prediction,const std::atomic<bool>* cancel,Row row){
    if(width<=0||height<=0||channels<=0||uint64_t(width)*height*channels>MaxPixels*8||input.left()>UINT_MAX)throw std::runtime_error("PSD ZIP data exceeds the decompression budget.");
    z_stream stream{};stream.next_in=const_cast<Bytef*>(input.data+input.pos);stream.avail_in=uInt(input.left());if(inflateInit(&stream)!=Z_OK)throw std::runtime_error("Cannot initialize PSD ZIP decompression.");struct End{z_stream* s;~End(){inflateEnd(s);}} end{&stream};std::vector<uint8_t> pixels(size_t(width),uint8_t(0));int result=Z_OK;
    for(int channel=0;channel<channels;++channel)for(int y=0;y<height;++y){canceled(cancel);stream.next_out=pixels.data();stream.avail_out=uInt(width);do{uInt beforeIn=stream.avail_in,beforeOut=stream.avail_out;result=inflate(&stream,Z_NO_FLUSH);if(result!=Z_OK&&result!=Z_STREAM_END)bad();if(result==Z_STREAM_END&&(stream.avail_out||channel!=channels-1||y!=height-1))bad();if(beforeIn==stream.avail_in&&beforeOut==stream.avail_out)bad();}while(stream.avail_out);if(prediction)for(int x=1;x<width;++x)pixels[size_t(x)]=uint8_t(pixels[size_t(x)]+pixels[size_t(x-1)]);row(channel,y,pixels.data());}
    if(result!=Z_STREAM_END){uint8_t extra=0;stream.next_out=&extra;stream.avail_out=1;result=inflate(&stream,Z_FINISH);if(result!=Z_STREAM_END||stream.avail_out!=1)bad();}input.skip(input.left()-stream.avail_in);if(input.left()&&(input.left()!=1||input.u8()!=0))bad();
}
// Channel samples are big-endian. The 16-bit predictor accumulates
// whole samples, including carry across the low byte, and restarts each row.
template<class Row> void sampleRows(Cursor& input,int width,int height,int channels,bool large,
    bool wide,const std::atomic<bool>* cancel,Row accept){
    const auto compression=input.u16();
    if(compression>3)throw std::runtime_error("PSD compression is unsupported.");
    if(!width||!height){input.padding();return;}
    const int stride=width*(wide?2:1);
    std::vector<uint8_t> samples(size_t(width),0);
    auto decode=[&](int channel,int y,const uint8_t* bytes){
        if(!wide){accept(channel,y,bytes);return;}
        unsigned previous=0;
        for(int x=0;x<width;++x){
            unsigned value=(unsigned(bytes[2*x])<<8)|bytes[2*x+1];
            if(compression==3)value=previous=(value+previous)&65535;
            samples[x]=uint8_t((value+128)/257);
        }
        accept(channel,y,samples.data());
    };
    if(compression>=2){
        zipRows(input,stride,height,channels,compression==3&&!wide,cancel,decode);
        return;
    }
    std::vector<uint32_t> lengths;
    if(compression==1)for(int i=0;i<channels*height;++i)
        lengths.push_back(large?input.u32():input.u16());
    std::vector<uint8_t> decoded(size_t(stride),0);
    for(int c=0;c<channels;++c)for(int y=0;y<height;++y){
        canceled(cancel);
        if(!compression){decode(c,y,input.take(stride).data);continue;}
        auto packed=input.take(lengths[size_t(c)*height+y]);
        size_t x=0;
        while(packed.left()){
            int n=packed.u8();
            if(n==128)continue;
            size_t run=n<128?size_t(n+1):size_t(257-n);
            if(run>decoded.size()-x)bad();
            if(n<128)memcpy(decoded.data()+x,packed.take(run).data,run);
            else memset(decoded.data()+x,packed.u8(),run);
            x+=run;
        }
        if(x!=decoded.size())bad();
        decode(c,y,decoded.data());
    }
}
std::vector<uint8_t> readPlane(Cursor input,Rect source,Rect target,bool large,bool wide,const std::atomic<bool>* cancel){
    int width=target.w(),height=target.h();
    int64_t dx=target.l-source.l,dy=target.t-source.t;
    if(width&&height&&(dx<0||dy<0||dx+width>source.w()||dy+height>source.h()))bad();
    std::vector<uint8_t> pixels(size_t(width)*height);
    sampleRows(input,source.w(),source.h(),1,large,wide,cancel,[&](int,int y,const uint8_t* row){
        if(width&&y>=dy&&y<dy+height)memcpy(pixels.data()+size_t(y-dy)*width,row+dx,width);
    });
    if(input.left())bad();
    return pixels;
}
Blend blendMode(const std::string& key,bool* converted=nullptr){
    static const char* keys[]={"norm","dark","mul ","idiv","lbrn","lite","scrn","div ","lddg","over","sLit","hLit","vLit","lLit","pLit","hMix","diff","smud","fsub","fdiv","hue ","sat ","colr","lum "};
    for(int i=0;i<BlendCount;++i)if(key==keys[i])return Blend(i);if(converted){*converted=true;return Blend::Normal;}unsupported();
}
Layer decodeLayer(const Record& r,Cursor& c,bool large,bool wide,bool gray,uint64_t& budget,const Document& doc,const std::atomic<bool>* cancel,std::vector<PSDConversion>* conversions){
    Layer l;l.id=newID();l.name=r.name;l.isGroup=r.section==1||r.section==2;l.visible=!r.hidden;l.opacity=(r.opacity/255.)*(r.fill/255.);l.adjustment=r.adjustment;
    l.x=double(r.bounds.l);l.y=double(r.bounds.t);l.width=r.bounds.w();l.height=r.bounds.h();
    auto note=[&](PSDConversionKind kind){if(!conversions)unsupported();conversions->push_back({l.id,l.name,kind,r.blend});};
    if(l.isGroup){if(r.blend!="pass")note(PSDConversionKind::PassThroughGroup);l.x=l.y=0;l.width=doc.width;l.height=doc.height;}
    else if(r.section!=3&&!r.unknownAdjustment){bool changed=false;l.blend=blendMode(r.blend,conversions?&changed:nullptr);if(changed)note(PSDConversionKind::NormalBlend);}
    if(l.adjustment||r.unknownAdjustment){l.x=l.y=0;l.width=doc.width;l.height=doc.height;}
    if(!l.isGroup&&!l.adjustment&&!r.unknownAdjustment&&r.section!=3)charge(budget,area(r.bounds));
    const bool emptyCropped=r.pixelsCropped&&!l.isGroup&&!l.adjustment&&!r.unknownAdjustment&&r.section!=3&&(!r.bounds.w()||!r.bounds.h());
    const int gridW=l.isGroup||l.adjustment||r.unknownAdjustment||emptyCropped?doc.width:r.bounds.w(),gridH=l.isGroup||l.adjustment||r.unknownAdjustment||emptyCropped?doc.height:r.bounds.h();
    // An image entirely outside the canvas becomes an empty canvas-sized layer.
    // A surviving mask patch still uses document coordinates on that grid.
    if(emptyCropped){l.x=l.y=0;l.width=doc.width;l.height=doc.height;}
    if(r.hasMask){if(!gridW||!gridH||(!r.pixelsCropped&&!r.maskCropped&&!area(r.maskBounds)))bad();charge(budget,uint64_t(gridW)*gridH);}
    if(r.extraChannels)note(PSDConversionKind::LayerExtraChannelsSkipped);
    std::map<int,std::vector<uint8_t>> planes;
    for(auto channel:r.channels){canceled(cancel);auto bytes=c.take(channel.second);if(channel.first>2)continue;bool mask=channel.first==-2;
        if((l.adjustment||r.unknownAdjustment)&&!mask)continue; // PSD adjustment image channels are undefined, not source pixels.
        if((l.isGroup||r.section==3)&&!mask){if(r.bounds.w()||r.bounds.h())unsupported();}
        const auto& target=mask?r.maskBounds:r.bounds;
        const bool cropped=mask?r.maskCropped:r.pixelsCropped;
        if(gray&&channel.first>0)unsupported();
        const auto& source=cropped?(mask?r.sourceMaskBounds:r.sourceBounds):target;
        planes[channel.first]=readPlane(bytes,source,target,large,wide,cancel);
    }
    const bool hasColorCache=planes.count(0)&&(gray||(planes.count(1)&&planes.count(2)));
    if(!l.isGroup&&!l.adjustment&&!r.unknownAdjustment&&r.section!=3&&!emptyCropped&&gridW&&gridH){
        if(!hasColorCache)bad();l.image=std::make_shared<Image>(gridW,gridH);auto a=planes.find(-1);
        for(int y=0;y<gridH;++y){canceled(cancel);for(int x=0;x<gridW;++x){auto i=size_t(y)*gridW+x;l.image->pixels[i]=solid(planes[0][i],planes[gray?0:1][i],planes[gray?0:2][i],a==planes.end()?255:a->second[i]);}}
    }
    if(r.smartObject){if(!l.image)unsupported();note(PSDConversionKind::SmartObjectPixels);}
    if(r.pixelsCropped||r.maskCropped)note(PSDConversionKind::CropToCanvas);
    if(r.discardedEffects)note(PSDConversionKind::DiscardedEffects);
    if(r.hasMask){
        auto found=planes.find(-2);if(found==planes.end())bad();l.mask=std::make_shared<GrayImage>(gridW,gridH,r.maskDefault);l.maskEnabled=r.maskEnabled;l.maskLinked=r.maskLinked;
        // Translate the stored patch to the layer grid; do not stretch the patch.
        int64_t dx=r.maskBounds.l-int64_t(l.x),dy=r.maskBounds.t-int64_t(l.y);
        for(int y=0;y<gridH;++y){canceled(cancel);auto sy=int64_t(y)-dy;if(sy<0||sy>=r.maskBounds.h())continue;
            for(int x=0;x<gridW;++x){auto sx=int64_t(x)-dx;if(sx>=0&&sx<r.maskBounds.w())l.mask->at(x,y)=found->second[size_t(sy)*r.maskBounds.w()+size_t(sx)];}}
        if(r.maskInverted){for(int y=0;y<gridH;++y){canceled(cancel);for(int x=0;x<gridW;++x)l.mask->at(x,y)=uint8_t(255-l.mask->at(x,y));}note(PSDConversionKind::InvertedMask);}
    }
    if(!l.width||!l.height){l.width=doc.width;l.height=doc.height;}
    if(r.pixelsCropped&&(r.textMarker||!r.vector.empty())){
        // The original text or vector could recreate pixels beyond the crop.
        // Keep the validated cache, and keep independent user-mask coordinates.
        if(!hasColorCache)unsupported();
        note(r.textMarker?PSDConversionKind::CroppedTextPixels:PSDConversionKind::CroppedVectorPixels);
        if(r.maskFromRender)l.mask.reset();
        return l;
    }
    if(!r.vector.empty()){
        auto replacementBudget=budget+(l.image?l.image->pixels.size():0);
        auto result=vectorPSD::render(r.vector,doc.width,doc.height,bool(l.image),replacementBudget,cancel);
        if(result){
            budget=replacementBudget;
            if(l.mask&&!r.maskFromRender)l.maskPlacement=static_cast<const Placement&>(l);
            l.image=result->image;l.x=result->x;l.y=result->y;l.width=l.image->width;l.height=l.image->height;
            if(result->style){l.shape=LayerShape{*result->style,l.image};if(result->lostStroke)note(PSDConversionKind::VectorStroke);}
            else note(PSDConversionKind::VectorRaster);
            validatePlacement(l);
        }else {if(!l.image)unsupported();note(PSDConversionKind::VectorRaster);}
        // Adobe bit 3 denotes a vector-rendered mask already baked into the
        // cache/reconstructed shape, not an independent user pixel mask.
        if(r.maskFromRender){l.mask.reset();l.maskPlacement.reset();}
    }
    if(r.textMarker){
        auto source=r.text.size?textPSD::parse(r.text):std::optional<textPSD::Source>{};
        if(!source){if(!l.image)unsupported();note(PSDConversionKind::TextRaster);}
        else {
            auto& s=*source;for(auto reason:s.notes)note(reason);
            const auto& faces=textFaces();auto font=std::find_if(faces.begin(),faces.end(),[&](const TextFace& f){return f.name==s.style.font||f.postscript==s.style.font;});
            if(font==faces.end()){note(PSDConversionKind::TextMissingFont);s.style.font=L"Segoe UI";}else s.style.font=font->name;
            auto layout=makeTextLayout(s.style);
            budget+=l.image?l.image->pixels.size():0;
            charge(budget,uint64_t(layout->width)*layout->height);
            auto image=renderText(s.style,layout,cancel);
            if(l.mask)l.maskPlacement=static_cast<const Placement&>(l);
            l.width=image->width;l.height=image->height;l.rotation=s.rotation;l.flipY=s.flip;l.x=l.y=0;
            double ax=s.frame||s.style.alignment==TextAlign::Left?12:s.style.alignment==TextAlign::Center?l.width/2:l.width-12;
            double ay=12;if(!s.frame){UINT32 count=0;layout->layout->GetLineMetrics(nullptr,0,&count);if(!count)bad();std::vector<DWRITE_LINE_METRICS> lines(count);if(FAILED(layout->layout->GetLineMetrics(lines.data(),count,&count)))bad();ay+=lines[0].baseline;}
            auto p=textPoint(l,ax/l.width,ay/l.height);l.x=s.x-p.first;l.y=s.y-p.second;validatePlacement(l);
            l.image=std::move(image);l.text=std::make_shared<TextLayer>(TextLayer{s.style,l.image});
        }
    }
    return l;
}
} // namespace psd

bool isPSD(const std::filesystem::path& path){std::ifstream stream(path,std::ios::binary);char magic[4]{};stream.read(magic,4);return stream.gcount()==4&&!memcmp(magic,"8BPS",4);}
static Document decodePSDImpl(const uint8_t* data,size_t size,uint64_t remainingPixels,const std::atomic<bool>* cancel,std::vector<PSDConversion>* conversions){
    using namespace psd;canceled(cancel);if(!data||size<26)bad();Cursor file{data,size,0};if(file.key()!="8BPS")bad();auto version=file.u16();if(version!=1&&version!=2)bad();bool large=version==2;
    for(int i=0;i<6;++i)if(file.u8())bad();auto channels=file.u16();if(channels<1||channels>56||(channels>4&&!conversions))unsupported();
    auto height=file.u32(),width=file.u32();if(height>MaxSide||width>MaxSide)bad();checkSize(int(width),int(height));
    const auto depth=file.u16(),mode=file.u16();
    const bool gray=mode==1,wide=depth==16;
    if((mode!=3&&!gray)||(depth!=8&&!wide)||(gray?channels>2:channels<3))
        throw std::runtime_error("Unsupported Photoshop color mode or bit depth.");
    auto colorData=file.take(file.u32());if(colorData.size)unsupported();auto resources=file.take(file.u32());Document doc;doc.id=newID();doc.width=int(width);doc.height=int(height);
    while(resources.left()){
        canceled(cancel);if(resources.key()!="8BIM")bad();auto id=resources.u16();auto n=resources.u8();resources.skip(n);if((n+1)&1)resources.skip(1);
        auto len=resources.u32();auto value=resources.take(len);if(len&1)resources.skip(1);
        if(id==1005){if(len!=16)bad();doc.resolution=value.u32()/65536.;if(doc.resolution<1||doc.resolution>9600)bad();}
    }
    auto section=file.take(file.length(large));std::vector<Record> records;
    if(gray||wide){
        // Never silently substitute the merged image for a layered document.
        if(!conversions)unsupported();
        if(wide)conversions->push_back({{},L"Photoshop",PSDConversionKind::ConvertDepth,{}});
        if(gray)conversions->push_back({{},L"Photoshop",PSDConversionKind::ConvertGray,{}});
    }
    if(section.size){
        auto info=section.take(section.length(large));
        if(wide&&section.left()){
            auto global=section.take(section.u32());
            if(global.size)unsupported();
            extraInfo(section,nullptr,large,false,&info);
        }
        if(info.size){int count=std::abs(info.i16());if(count>512)throw std::runtime_error("PSD contains too many layers for this preview.");for(int i=0;i<count;++i){canceled(cancel);records.push_back(record(info,large,conversions!=nullptr));}
            // Mirror the upstream budget decision before allocating channel
            // surfaces. The conversion must be explicitly reviewed by callers.
            uint64_t needed=0;bool over=false;for(const auto& r:records){bool group=r.section==1||r.section==2,ordinary=!group&&!r.adjustment&&!r.unknownAdjustment&&r.section!=3;uint64_t pixels=uint64_t(r.bounds.w())*r.bounds.h();if(ordinary){needed+=pixels;over|=r.bounds.w()>MaxSide||r.bounds.h()>MaxSide||pixels>MaxPixels;}if(r.hasMask){uint64_t grid=group||r.adjustment||r.unknownAdjustment?uint64_t(doc.width)*doc.height:pixels;needed+=grid;over|=r.maskBounds.w()>MaxSide||r.maskBounds.h()>MaxSide||uint64_t(r.maskBounds.w())*r.maskBounds.h()>MaxPixels;}}
            if(over||needed>remainingPixels){
                if(!conversions)throw std::runtime_error("PSD exceeds the image size or pixel budget.");
                for(auto& r:records){
                    canceled(cancel);
                    const auto bounds=clipToCanvas(r.bounds,doc.width,doc.height);
                    const auto mask=r.hasMask?clipToCanvas(r.maskBounds,doc.width,doc.height):r.maskBounds;
                    r.pixelsCropped=!(bounds==r.bounds);
                    r.maskCropped=!(mask==r.maskBounds);
                    if(r.smartObject&&(r.pixelsCropped||r.maskCropped)&&(!bounds.w()||!bounds.h()))unsupported();
                    r.bounds=bounds;
                    r.maskBounds=mask;
                }
            }
            std::vector<std::string> groups;std::map<std::string,std::string> base;
            for(const auto& r:records){canceled(cancel);auto l=decodeLayer(r,info,large,wide,gray,remainingPixels,doc,cancel,conversions);
                if(r.unknownAdjustment){if(!conversions)unsupported();conversions->push_back({l.id,l.name,PSDConversionKind::AdjustmentSkipped,r.blend});continue;}
                if(r.section==3){if(r.hasMask||r.clipping||groups.size()>=64)bad();groups.push_back(newID());continue;}
                if(l.isGroup){if(groups.empty()||r.clipping)bad();auto oldID=l.id;l.id=groups.back();groups.pop_back();if(conversions)for(auto& item:*conversions)if(item.layerID==oldID)item.layerID=l.id;}
                l.parentID=groups.empty()?std::string():groups.back();
                if(r.clipping){auto it=base.find(l.parentID);if(it==base.end()||it->second.empty()){if(!conversions)unsupported();conversions->push_back({l.id,l.name,PSDConversionKind::ClippingSkipped,r.blend});}else l.maskSourceID=it->second;}
                else base[l.parentID]=l.isGroup||l.adjustment?std::string():l.id;
                if(doc.layers.size()>=256)throw std::runtime_error("PSD contains too many layers for this preview.");doc.layers.push_back(std::move(l));}
            if(!groups.empty())bad();info.padding();}
        if(section.left()){auto global=section.take(section.u32());if(global.size)unsupported();bool hasSmart=conversions&&std::any_of(conversions->begin(),conversions->end(),[](const PSDConversion& item){return item.kind==PSDConversionKind::SmartObjectPixels;});extraInfo(section,nullptr,large,hasSmart);}
    }
    if(doc.layers.empty()){
        // Without layer records the role of an additional composite channel
        // is ambiguous; don't guess whether it is alpha or a spot channel.
        if(channels>4)unsupported();
        if(!records.empty())throw std::runtime_error("PSD contains no importable layers after conversion.");
        // Background-only PSD: no layer records exist, so the merged image is
        // the actual single layer, not a fallback for unsupported layered data.
        charge(remainingPixels,uint64_t(width)*height);
        Layer l;l.id=newID();l.name=L"Background";l.width=width;l.height=height;
        file.need(2);
        if(file.data[file.pos]==0&&file.data[file.pos+1]==0)
            file.need(2+uint64_t(width)*height*channels*(wide?2:1));
        l.image=std::make_shared<Image>(int(width),int(height));
        sampleRows(file,int(width),int(height),channels,large,wide,cancel,[&](int channel,int y,const uint8_t* row){
            auto dst=&l.image->at(0,y);
            for(unsigned x=0;x<width;++x){
                auto& pixel=dst[x];
                if(channel==0){
                    pixel.r=row[x];pixel.a=255;
                    if(gray)pixel.g=pixel.b=row[x];
                }else if(!gray&&channel==1)pixel.g=row[x];
                else if(!gray&&channel==2)pixel.b=row[x];
                else pixel=solid(pixel.r,pixel.g,pixel.b,row[x]);
            }
        });
        file.padding();
        doc.layers.push_back(std::move(l));
    }
    if(channels>4)conversions->push_back({{},L"Photoshop document",PSDConversionKind::DocumentExtraChannelsSkipped,{}});
    doc.active=int(doc.layers.size())-1;canceled(cancel);validate(doc);return doc;
}
Document decodePSD(const uint8_t* data,size_t size,uint64_t remainingPixels,const std::atomic<bool>* cancel){return decodePSDImpl(data,size,remainingPixels,cancel,nullptr);}
PSDReadResult decodePSDWithConversions(const uint8_t* data,size_t size,uint64_t remainingPixels,const std::atomic<bool>* cancel){PSDReadResult result;result.document=decodePSDImpl(data,size,remainingPixels,cancel,&result.conversions);return result;}
static Document loadPSDImpl(const std::filesystem::path& path,uint64_t remainingPixels,const std::atomic<bool>* cancel,std::vector<PSDConversion>* conversions){
    struct Mapping {HANDLE file=INVALID_HANDLE_VALUE,map=nullptr;const void* view=nullptr;~Mapping(){if(view)UnmapViewOfFile(view);if(map)CloseHandle(map);if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);}} m;
    psd::canceled(cancel);m.file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    LARGE_INTEGER size{};if(m.file==INVALID_HANDLE_VALUE||!GetFileSizeEx(m.file,&size)||size.QuadPart<26||uint64_t(size.QuadPart)>0x80000000ULL)throw std::runtime_error("Cannot read PSD/PSB file (maximum encoded size: 2 GiB).");
    m.map=CreateFileMappingW(m.file,nullptr,PAGE_READONLY,0,0,nullptr);if(m.map)m.view=MapViewOfFile(m.map,FILE_MAP_READ,0,0,0);if(!m.view)throw std::runtime_error("Cannot map PSD/PSB file.");
    return decodePSDImpl(static_cast<const uint8_t*>(m.view),size_t(size.QuadPart),remainingPixels,cancel,conversions);
}
Document loadPSD(const std::filesystem::path& path,uint64_t remainingPixels,const std::atomic<bool>* cancel){return loadPSDImpl(path,remainingPixels,cancel,nullptr);}
PSDReadResult loadPSDWithConversions(const std::filesystem::path& path,uint64_t remainingPixels,const std::atomic<bool>* cancel){PSDReadResult result;result.document=loadPSDImpl(path,remainingPixels,cancel,&result.conversions);return result;}
Document insertPSD(const Document& destination,Document imported,const std::wstring& name,std::optional<std::pair<double,double>> point){
    validate(imported);Document result=destination;if(result.layers.size()+imported.layers.size()+1>256)throw std::runtime_error("PSD contains too many layers for this preview.");
    // EditorSession.insertPhotoshop centers the incoming non-folder bounds at
    // a canvas drop point; move explicit mask placements with their owners.
    if(point){if(!std::isfinite(point->first)||!std::isfinite(point->second))throw std::runtime_error("Invalid import position.");bool found=false;double left=0,top=0,right=0,bottom=0;for(const auto& l:imported.layers)if(!l.isGroup){if(!found){left=l.x;top=l.y;right=l.x+l.width;bottom=l.y+l.height;found=true;}else{left=std::min(left,l.x);top=std::min(top,l.y);right=std::max(right,l.x+l.width);bottom=std::max(bottom,l.y+l.height);}}if(found&&right>left&&bottom>top){double dx=point->first-(left+right)/2,dy=point->second-(top+bottom)/2;for(auto& l:imported.layers){l.x+=dx;l.y+=dy;if(l.maskPlacement){l.maskPlacement->x+=dx;l.maskPlacement->y+=dy;}}}}
    // Fresh identities allow repeated imports, including nested and clipped layers.
    std::map<std::string,std::string> ids;for(auto& l:imported.layers)ids[l.id]=newID();Layer group;group.id=newID();group.name=name;group.isGroup=true;group.width=result.width;group.height=result.height;
    if(result.active>=0&&result.active<int(result.layers.size())){const auto& active=result.layers[result.active];group.parentID=active.isGroup?active.id:active.parentID;}
    auto groupID=group.id;result.active=int(result.layers.size());result.layers.push_back(std::move(group));
    for(auto& l:imported.layers){l.id=ids.at(l.id);l.parentID=l.parentID.empty()?groupID:ids.at(l.parentID);if(!l.maskSourceID.empty())l.maskSourceID=ids.at(l.maskSourceID);result.layers.push_back(std::move(l));}
    validate(result);return result;
}
} // namespace comp
