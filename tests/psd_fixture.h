#pragma once
#include <vector>
#include <string>
#include <fstream>
#include <filesystem>
// Independent tiny binary fixtures, based on upstream PSDFixture.swift (MIT).
// This is test-only construction, not a PSD export feature.
namespace psdFixture {
using Bytes=std::vector<uint8_t>;
struct Writer {
    Bytes b;
    void n(uint64_t v,int bytes){for(int i=bytes-1;i>=0;--i)b.push_back(uint8_t(v>>(i*8)));}
    void key(const std::string& s){b.insert(b.end(),s.begin(),s.end());}
    void add(const Bytes& s){b.insert(b.end(),s.begin(),s.end());}
    void block(const Bytes& s,int bytes=4){n(s.size(),bytes);add(s);}
    void extra(const std::string& k,const Bytes& bytes){key("8BIM");key(k);block(bytes);if(bytes.size()%2)n(0,1);}
};
struct Spec {
    std::wstring name=L"Layer";int x=0,y=0,w=4,h=3,section=0;std::string blend="norm";
    uint8_t r=200,g=80,b=30,a=255,opacity=255,fill=255;bool hidden=false,clip=false,rle=false,mask=false,gradient=false,omitBlue=false;
    int mx=1,my=1,mw=2,mh=1;uint8_t maskDefault=255,maskValue=0,maskFlags=0;int zip=0;
    std::string unsupportedKey;
    std::vector<std::pair<int,Bytes>> extraChannels;
    std::vector<std::pair<std::string,Bytes>> extras;
};
inline Bytes storedZlib(Bytes bytes){Bytes out{0x78,0x01};size_t pos=0;do{size_t count=std::min<size_t>(65535,bytes.size()-pos);bool last=pos+count==bytes.size();out.push_back(last?1:0);unsigned n=unsigned(count),inverse=(~n)&65535;out.push_back(uint8_t(n));out.push_back(uint8_t(n>>8));out.push_back(uint8_t(inverse));out.push_back(uint8_t(inverse>>8));out.insert(out.end(),bytes.begin()+pos,bytes.begin()+pos+count);pos+=count;}while(pos<bytes.size());uint32_t a=1,b=0;for(auto v:bytes){a=(a+v)%65521;b=(b+a)%65521;}uint32_t sum=(b<<16)|a;for(int shift=24;shift>=0;shift-=8)out.push_back(uint8_t(sum>>shift));return out;}
inline Bytes zipChannel(int w,int h,uint8_t value,int mode,bool gradient=false){Bytes pixels(size_t(w)*h);for(int y=0;y<h;++y)for(int x=0;x<w;++x){uint8_t current=gradient?uint8_t(value+x+y*13):value;pixels[size_t(y)*w+x]=mode==3&&x?uint8_t(current-(gradient?uint8_t(current-1):value)):current;}auto compressed=storedZlib(std::move(pixels));if(mode==4&&w==8&&h==6&&value==255&&!gradient)compressed={0x78,0xda,0xfb,0xff,0x9f,0x34,0x00,0x00,0x93,0xd4,0x2f,0xd1};Bytes out{0,uint8_t(mode>=4?2:mode)};out.insert(out.end(),compressed.begin(),compressed.end());if(mode==5)out.push_back(0);return out;}
inline Bytes channel(int w,int h,uint8_t value,bool rle,bool large,int zip=0){
    if(zip)return zipChannel(w,h,value,zip);
    Writer result;result.n(rle?1:0,2);if(!rle){result.b.insert(result.b.end(),size_t(w)*h,value);return result.b;}
    Writer row;for(int x=0;x<w;){int run=std::min(128,w-x);row.n(257-run,1);row.n(value,1);x+=run;}
    for(int y=0;y<h;++y)result.n(row.b.size(),large?4:2);for(int y=0;y<h;++y)result.add(row.b);return result.b;
}
inline Bytes gradientChannel(int w,int h,uint8_t base,bool rle,bool large,int zip=0){if(zip)return zipChannel(w,h,base,zip,true);Writer result,rows;result.n(rle?1:0,2);for(int y=0;y<h;++y){Writer row;for(int x=0;x<w;){int n=std::min(128,w-x);if(rle)row.n(n-1,1);for(int j=0;j<n;++j)row.n(uint8_t(base+x+j+y*13),1);x+=n;}if(rle)result.n(row.b.size(),large?4:2);rows.add(row.b);}result.add(rows.b);return result.b;}
inline Bytes make(std::vector<Spec> specs,bool large=false,int width=8,int height=6,bool mergedRLE=false,const Bytes& globalExtra={},unsigned headerChannels=3,int mergedZIP=0){
    Writer records,payload;records.n(specs.size(),2);
    for(auto s:specs){
        if(s.section){s.w=s.h=0;}
        records.n(s.y,4);records.n(s.x,4);records.n(s.y+s.h,4);records.n(s.x+s.w,4);
        std::vector<std::pair<int,Bytes>> channels;
        for(auto c:std::vector<std::pair<int,uint8_t>>{{-1,s.a},{0,s.r},{1,s.g},{2,s.b}}){
            if(c.first==2&&s.omitBlue)continue;
            channels.push_back({c.first,s.gradient&&c.first==0?gradientChannel(s.w,s.h,c.second,s.rle,large,s.zip):channel(s.w,s.h,c.second,s.rle,large,s.zip)});
        }
        if(s.mask)channels.push_back({-2,channel(s.mw,s.mh,s.maskValue,s.rle,large,s.zip)});
        for(auto c:s.extraChannels)channels.push_back(c);
        records.n(channels.size(),2);for(const auto& c:channels){records.n(c.first,2);records.n(c.second.size(),large?8:4);payload.add(c.second);}
        records.key("8BIM");records.key(s.blend);records.n(s.opacity,1);records.n(s.clip?1:0,1);records.n(s.hidden?2:0,1);records.n(0,1);
        Writer extra,mask;if(s.mask){mask.n(s.my,4);mask.n(s.mx,4);mask.n(s.my+s.mh,4);mask.n(s.mx+s.mw,4);mask.n(s.maskDefault,1);mask.n(s.maskFlags,1);mask.n(0,2);}extra.block(mask.b);
        extra.n(8,4);extra.n(0x0000ffff,4);extra.n(0x0000ffff,4);extra.n(0,4); // default blend range + empty Pascal name
        Writer unicode;unicode.n(s.name.size(),4);for(auto c:s.name)unicode.n(uint16_t(c),2);extra.extra("luni",unicode.b);
        extra.extra("iOpa",{s.fill,0,0,0});if(s.section){Writer section;section.n(s.section,4);extra.extra("lsct",section.b);}
        if(!s.unsupportedKey.empty())extra.extra(s.unsupportedKey,{0,0,0,0});for(const auto& item:s.extras)extra.extra(item.first,item.second);records.block(extra.b);
    }
    records.add(payload.b);if(records.b.size()%2)records.n(0,1);
    Writer file;file.key("8BPS");file.n(large?2:1,2);file.n(0,6);file.n(headerChannels,2);file.n(height,4);file.n(width,4);file.n(8,2);file.n(3,2);file.n(0,4);
    Writer resources;resources.key("8BIM");resources.n(1005,2);resources.n(0,2);resources.n(16,4);resources.n(144*65536,4);resources.n(1,2);resources.n(1,2);resources.n(144*65536,4);resources.n(1,2);resources.n(1,2);file.block(resources.b);
    if(specs.empty())file.n(0,large?8:4);else {Writer section;section.block(records.b,large?8:4);section.n(0,4);section.add(globalExtra);file.block(section.b,large?8:4);}
    file.n(mergedZIP?mergedZIP:mergedRLE?1:0,2);
    if(mergedZIP){Bytes pixels;for(unsigned c=0;c<headerChannels;++c)for(int y=0;y<height;++y)for(int x=0;x<width;++x){uint8_t v=uint8_t(c==0?60:c==1?120:c==2?180:128);pixels.push_back(mergedZIP==3&&x?0:v);}file.add(storedZlib(std::move(pixels)));}
    else if(mergedRLE){for(unsigned c=0;c<headerChannels;++c)for(int y=0;y<height;++y)file.n(2,large?4:2);for(unsigned c=0;c<headerChannels;++c)for(int y=0;y<height;++y){file.n(257-width,1);file.n(c==0?60:c==1?120:c==2?180:128,1);}}
    else for(unsigned c=0;c<headerChannels;++c)file.b.insert(file.b.end(),size_t(width)*height,uint8_t(c==0?60:c==1?120:c==2?180:128));
    return file.b;
}
inline void write(const std::filesystem::path& path,const Bytes& bytes){std::ofstream file(path,std::ios::binary);file.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));if(!file)throw std::runtime_error("Cannot write PSD test fixture.");}
inline std::vector<Spec> grouped(){
    Spec base;base.name=L"背景";base.w=8;base.h=6;base.r=60;base.g=120;base.b=180;
    Spec divider;divider.section=3;
    Spec child;child.name=L"蒙版色块";child.x=2;child.y=1;child.mask=true;child.mx=3;child.my=2;child.rle=true;
    Spec clip;clip.name=L"剪贴高光";clip.clip=true;clip.x=2;clip.y=1;clip.opacity=128;clip.blend="scrn";
    Spec group;group.name=L"嵌套测试组";group.section=1;group.blend="pass";
    Spec hidden;hidden.name=L"隐藏层";hidden.hidden=true;
    return {base,divider,child,clip,group,hidden};
}
inline std::vector<Spec> demo(){
    auto s=grouped();s[0].w=800;s[0].h=500;s[0].r=32;s[0].g=45;s[0].b=65;s[0].rle=true;
    s[2].x=100;s[2].y=90;s[2].w=360;s[2].h=300;s[2].mx=200;s[2].my=170;s[2].mw=160;s[2].mh=140;s[2].r=40;s[2].g=150;s[2].b=230;
    s[3].x=300;s[3].y=40;s[3].w=400;s[3].h=400;s[3].r=230;s[3].g=180;s[3].b=60;s[3].rle=true;
    s[5].w=600;s[5].h=100;s[5].x=100;s[5].y=200;s[5].r=230;s[5].g=60;s[5].b=90;s[5].rle=true;return s;
}
inline Bytes levels(){
    Writer w;w.n(2,2);for(int i=0;i<29;++i){w.n(i==0?12:0,2);w.n(i==0?240:255,2);w.n(0,2);w.n(255,2);w.n(i==0?115:100,2);}return w.b;
}
inline Bytes curves(int version=4,unsigned selector=4,bool prefix=true){
    Writer w;if(prefix)w.n(0,1);w.n(version,2);w.n(selector,2);
    for(unsigned channel=0;channel<4;++channel)if(version==1?(selector&(1u<<channel))!=0:channel<selector){w.n(channel==0?3:2,2);w.n(0,2);w.n(0,2);if(channel==0){w.n(155,2);w.n(128,2);}w.n(255,2);w.n(255,2);}return w.b;
}
inline Bytes hue(bool colorize=false){
    Writer w;w.n(2,2);w.n(colorize?1:0,1);w.n(0,1);for(int v:{-30,25,0,5,4,0})w.n(v,2);
    for(int channel=0;channel<6;++channel){int start=channel*60;for(int delta:{-45,-15,15,45})w.n((start+delta+360)%360,2);w.n(0,2);w.n(channel==0?-30:0,2);w.n(channel==0?10:0,2);}return w.b;
}
inline std::vector<Spec> conversionDemo(){
    Spec base;base.name=L"背景 / Original";base.w=800;base.h=500;base.r=100;base.g=150;base.b=205;base.rle=true;
    Spec divider;divider.section=3;
    Spec cached;cached.name=L"智能对象 · 缓存像素";cached.x=100;cached.y=100;cached.w=280;cached.h=300;cached.r=210;cached.g=75;cached.b=55;cached.rle=true;cached.extras={{"SoLd",{0,0,0,0}},{"lfx2",{0,0,0,0}}};
    Spec blend=cached;blend.name=L"未知混合模式色块";blend.x=430;blend.w=240;blend.r=55;blend.g=175;blend.b=95;blend.extras.clear();blend.blend="diss";
    Spec group;group.name=L"隔离组转穿透";group.section=1;group.blend="norm";
    return {base,divider,cached,blend,group};
}
inline std::vector<Spec> adjustmentDemo(){
    Spec background;background.name=L"背景 / Original";background.w=800;background.h=500;background.r=100;background.g=150;background.b=205;background.rle=true;
    Spec red;red.name=L"红色色块";red.x=100;red.y=100;red.w=280;red.h=300;red.r=210;red.g=75;red.b=55;red.rle=true;
    Spec green=red;green.name=L"绿色色块";green.x=430;green.w=240;green.r=55;green.g=175;green.b=95;
    Spec l;l.name=L"PSD 色阶 · 局部蒙版";l.w=l.h=0;l.extras={{"levl",levels()}};l.mask=true;l.maskDefault=0;l.maskValue=255;l.mx=200;l.my=100;l.mw=400;l.mh=300;l.rle=true;
    Spec c;c.name=L"PSD 曲线";c.w=c.h=0;c.extras={{"curv",curves()}};
    Spec h;h.name=L"PSD 色相/饱和度";h.w=h.h=0;h.extras={{"hue2",hue()}};
    return {background,red,green,l,c,h};
}
} // namespace psdFixture
