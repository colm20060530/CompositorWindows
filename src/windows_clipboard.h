#pragma once
#include "io.h"
#include <windows.h>
#include <cstring>
#include <climits>
#include <exception>
namespace comp {
struct ClipboardPacket {std::vector<uint8_t> png,dibV5,dib,marker;std::shared_ptr<const Image> bitmap;};
struct ClipboardSnapshot {uint64_t sequence=0;ClipboardPacket packet;};
inline std::optional<std::pair<int,int>> clipboardDIBDimensions(const uint8_t* bytes,size_t size){
    if(size<sizeof(BITMAPINFOHEADER))return {};BITMAPINFOHEADER info{};std::memcpy(&info,bytes,sizeof(info));
    if((info.biSize!=40&&info.biSize!=108&&info.biSize!=124)||size<info.biSize||info.biPlanes!=1||info.biWidth<=0||info.biHeight==0||info.biHeight==LONG_MIN||(info.biBitCount!=24&&info.biBitCount!=32))return {};
    if(info.biCompression!=BI_RGB&&info.biCompression!=BI_BITFIELDS&&info.biCompression!=6)return {};
    if(info.biBitCount!=32&&info.biCompression!=BI_RGB)return {};
    int64_t height=std::abs(int64_t(info.biHeight));if(info.biWidth>MaxSide||height>MaxSide||uint64_t(info.biWidth)*height>MaxPixels)return {};
    uint64_t offset=info.biSize+uint64_t(info.biClrUsed)*4;if(info.biSize==40&&info.biCompression!=BI_RGB)offset+=info.biCompression==6?16:12;
    uint64_t stride=((uint64_t(info.biWidth)*info.biBitCount+31)/32)*4;
    if(offset>size||stride*height>size-offset)return {};return std::pair<int,int>{info.biWidth,int(height)};
}
inline std::optional<std::pair<int,int>> clipboardPacketDimensions(const ClipboardPacket& packet){
    if(!packet.png.empty())if(auto result=imageByteDimensions(packet.png.data(),packet.png.size()))return result;
    for(const auto* data:{&packet.dibV5,&packet.dib})if(auto result=clipboardDIBDimensions(data->data(),data->size()))return result;
    if(packet.bitmap&&packet.bitmap->width>=1&&packet.bitmap->height>=1&&packet.bitmap->width<=MaxSide&&packet.bitmap->height<=MaxSide&&uint64_t(packet.bitmap->width)*packet.bitmap->height<=MaxPixels)return std::pair<int,int>{packet.bitmap->width,packet.bitmap->height};return {};
}
struct ClipboardChannel {
    virtual ~ClipboardChannel()=default;
    virtual uint64_t sequence()const=0;
    virtual bool hasImage()const=0;
    virtual uint64_t write(const ClipboardPacket&)=0;
    virtual ClipboardSnapshot read()=0;
    virtual std::optional<std::pair<int,int>> dimensions(){return clipboardPacketDimensions(read().packet);}
};
// UI tests use this channel; codec/native transfer tests have their OWN window
// station and clipboard. Never overwrite the user's interactive clipboard.
struct MemoryClipboard final:ClipboardChannel {
    ClipboardPacket packet;uint64_t serial=1;bool fail=false;
    uint64_t sequence()const override{return serial;}
    bool hasImage()const override{return !packet.png.empty()||!packet.dibV5.empty()||!packet.dib.empty()||bool(packet.bitmap);}
    uint64_t write(const ClipboardPacket& p)override{if(fail)throw std::runtime_error("Could not write the clipboard. Original pixels were retained.");packet=p;return ++serial;}
    ClipboardSnapshot read()override{return {serial,packet};}
};
inline std::vector<uint8_t> clipboardDIBV5(const Image& image){
    checkSize(image.width,image.height);if(image.pixels.size()!=size_t(image.width)*image.height)throw std::runtime_error("Invalid clipboard image.");
    BITMAPV5HEADER header{};header.bV5Size=sizeof(header);header.bV5Width=image.width;header.bV5Height=-image.height;header.bV5Planes=1;header.bV5BitCount=32;header.bV5Compression=BI_BITFIELDS;header.bV5SizeImage=DWORD(image.pixels.size()*4);
    header.bV5RedMask=0xff0000;header.bV5GreenMask=0xff00;header.bV5BlueMask=0xff;header.bV5AlphaMask=0xff000000;header.bV5CSType=LCS_sRGB;header.bV5Intent=LCS_GM_IMAGES;
    std::vector<uint8_t> output(sizeof(header)+image.pixels.size()*4);std::memcpy(output.data(),&header,sizeof(header));
    for(size_t i=0;i<image.pixels.size();++i){auto p=image.pixels[i];for(int c=0;c<3;++c)(&p.b)[c]=p.a?uint8_t(std::min(255,(int((&p.b)[c])*255+p.a/2)/p.a)):0;std::memcpy(output.data()+sizeof(header)+i*4,&p,4);}return output;
}
// Opaque 24-bit fallback for consumers that do not understand alpha/PNG.
inline std::vector<uint8_t> clipboardDIB(const Image& image){
    checkSize(image.width,image.height);if(image.pixels.size()!=size_t(image.width)*image.height)throw std::runtime_error("Invalid clipboard image.");size_t stride=(size_t(image.width)*3+3)&~size_t(3);BITMAPINFOHEADER header{};header.biSize=sizeof(header);header.biWidth=image.width;header.biHeight=-image.height;header.biPlanes=1;header.biBitCount=24;header.biSizeImage=DWORD(stride*image.height);
    std::vector<uint8_t> output(sizeof(header)+stride*image.height);std::memcpy(output.data(),&header,sizeof(header));
    for(int y=0;y<image.height;++y)for(int x=0;x<image.width;++x){auto p=image.at(x,y);for(int c=0;c<3;++c)output[sizeof(header)+size_t(y)*stride+x*3+c]=uint8_t(std::min(255,int((&p.b)[c])+255-p.a));}return output;
}
inline Image decodeClipboardDIB(const std::vector<uint8_t>& data){
    auto bad=[](){throw std::runtime_error("Invalid or unsupported clipboard bitmap.");};if(data.size()<sizeof(BITMAPINFOHEADER))bad();BITMAPINFOHEADER info{};std::memcpy(&info,data.data(),sizeof(info));
    if((info.biSize!=40&&info.biSize!=108&&info.biSize!=124)||data.size()<info.biSize||info.biPlanes!=1||info.biWidth<=0||info.biHeight==0||info.biHeight==LONG_MIN|| (info.biBitCount!=24&&info.biBitCount!=32))bad();
    if(info.biCompression!=BI_RGB&&info.biCompression!=BI_BITFIELDS&&info.biCompression!=6)bad();if(info.biBitCount!=32&&info.biCompression!=BI_RGB)bad();
    int width=info.biWidth,height=int(std::abs(int64_t(info.biHeight)));checkSize(width,height);if(info.biClrUsed>256)bad();
    size_t offset=info.biSize;uint32_t masks[4]={0xff0000,0xff00,0xff,0};
    if(info.biCompression!=BI_RGB){if(info.biSize>=108)std::memcpy(masks,data.data()+40,16);else {size_t bytes=info.biCompression==6?16:12;if(data.size()<offset+bytes)bad();std::memcpy(masks,data.data()+offset,bytes);offset+=bytes;}}
    offset+=size_t(info.biClrUsed)*4;uint64_t stride=((uint64_t(width)*info.biBitCount+31)/32)*4,required=stride*height;
    if(offset>data.size()||required>data.size()-offset)bad();
    if(info.biSize==124){BITMAPV5HEADER v{};std::memcpy(&v,data.data(),sizeof(v));if(v.bV5ProfileData||v.bV5ProfileSize)bad();}
    int shifts[4]={},counts[4]={};if(info.biCompression!=BI_RGB){uint32_t used=0;for(int k=0;k<4;++k){uint32_t m=masks[k];if(k<3&&!m)bad();if(m&used)bad();used|=m;if(!m)continue;while(!(m&1)){++shifts[k];m>>=1;}while(m&1){++counts[k];m>>=1;}if(m||counts[k]>16)bad();}}
    bool alpha=masks[3]!=0;
    if(info.biCompression==BI_RGB&&info.biBitCount==32){for(int y=0;y<height&&!alpha;++y)for(int x=0;x<width;++x)if(data[offset+size_t(y)*size_t(stride)+size_t(x)*4+3]){alpha=true;break;}}
    Image output(width,height);for(int y=0;y<height;++y){size_t row=offset+size_t(info.biHeight<0?y:height-1-y)*size_t(stride);
        for(int x=0;x<width;++x){Pixel p{};const auto* bytes=data.data()+row+size_t(x)*(info.biBitCount/8);
            if(info.biCompression==BI_RGB){p={bytes[0],bytes[1],bytes[2],uint8_t(info.biBitCount==32&&alpha?bytes[3]:255)};}
            else {uint32_t word=0;std::memcpy(&word,bytes,4);uint8_t values[4]={0,0,0,255};for(int k=0;k<4;++k)if(masks[k]){uint32_t max=(1u<<counts[k])-1;values[k]=uint8_t((((word&masks[k])>>shifts[k])*255ull+max/2)/max);}p={values[2],values[1],values[0],values[3]};}
            for(int c=0;c<3;++c)(&p.b)[c]=uint8_t((int((&p.b)[c])*p.a+127)/255);output.at(x,y)=p;}}
    return output;
}
inline std::optional<Image> decodeClipboardPacket(const ClipboardPacket& packet){
    std::exception_ptr failure;
    if(!packet.png.empty())try{return decodeImageBytes(packet.png);}catch(...){failure=std::current_exception();}
    for(const auto* bytes:{&packet.dibV5,&packet.dib})if(!bytes->empty())try{return decodeClipboardDIB(*bytes);}catch(...){failure=std::current_exception();}
    if(packet.bitmap)return *packet.bitmap;if(failure)std::rethrow_exception(failure);return {};
}
struct NativeClipboard final:ClipboardChannel {
    HWND owner=nullptr;UINT png=RegisterClipboardFormat(L"PNG"),marker=RegisterClipboardFormat(L"Compositor.Windows.CopiedLayers");
    explicit NativeClipboard(HWND window):owner(window){if(!png||!marker)throw std::runtime_error("Could not initialize the clipboard.");}
    uint64_t sequence()const override{return GetClipboardSequenceNumber();}
    bool hasImage()const override{return IsClipboardFormatAvailable(png)||IsClipboardFormatAvailable(CF_DIBV5)||IsClipboardFormatAvailable(CF_DIB)||IsClipboardFormatAvailable(CF_BITMAP);}
    struct Open {Open(HWND w){if(!OpenClipboard(w))throw std::runtime_error("The clipboard is busy. Try again.");}~Open(){CloseClipboard();}};
    std::optional<std::pair<int,int>> dimensions()override{
        Open opened(owner);
        for(UINT format:{png,UINT(CF_DIBV5),UINT(CF_DIB)}){
            if(!IsClipboardFormatAvailable(format))continue;auto handle=GetClipboardData(format);if(!handle)continue;SIZE_T size=GlobalSize(handle);if(!size||size>512ull*1024*1024)continue;
            auto bytes=static_cast<const uint8_t*>(GlobalLock(handle));if(!bytes)continue;std::optional<std::pair<int,int>> result;
            try{result=format==png?imageByteDimensions(bytes,size):clipboardDIBDimensions(bytes,size);}catch(...){GlobalUnlock(handle);throw;}GlobalUnlock(handle);if(result)return result;
        }
        if(IsClipboardFormatAvailable(CF_BITMAP)){BITMAP bitmap{};auto handle=GetClipboardData(CF_BITMAP);if(handle&&GetObject(handle,sizeof(bitmap),&bitmap)&&bitmap.bmWidth>0&&bitmap.bmHeight>0&&bitmap.bmWidth<=MaxSide&&bitmap.bmHeight<=MaxSide&&uint64_t(bitmap.bmWidth)*bitmap.bmHeight<=MaxPixels)return std::pair<int,int>{bitmap.bmWidth,bitmap.bmHeight};}return {};
    }
    uint64_t write(const ClipboardPacket& packet)override{
        struct Blocks{std::vector<std::pair<UINT,HGLOBAL>> data;~Blocks(){for(auto& item:data)if(item.second)GlobalFree(item.second);}} blocks;
        auto add=[&](UINT format,const std::vector<uint8_t>& bytes){if(bytes.empty())return;HGLOBAL value=GlobalAlloc(GMEM_MOVEABLE,bytes.size());if(!value)throw std::bad_alloc();auto p=GlobalLock(value);if(!p){GlobalFree(value);throw std::bad_alloc();}std::memcpy(p,bytes.data(),bytes.size());GlobalUnlock(value);try{blocks.data.push_back({format,value});}catch(...){GlobalFree(value);throw;}};
        add(png,packet.png);add(marker,packet.marker);add(CF_DIBV5,packet.dibV5);add(CF_DIB,packet.dib);if(blocks.data.empty())throw std::runtime_error("Invalid clipboard image.");
        {Open opened(owner);if(!EmptyClipboard())throw std::runtime_error("Could not write the clipboard. Original pixels were retained.");
        bool primary=false;for(auto& item:blocks.data){bool ok=SetClipboardData(item.first,item.second)!=nullptr;if(ok){item.second=nullptr;if(item.first==png||item.first==marker)primary=true;}}
        if(!primary)throw std::runtime_error("Could not write the clipboard. Original pixels were retained.");}
        // Closing can increment the sequence (including Windows synthesized
        // formats). Cache the committed clipboard, not its still-open state.
        return sequence();
    }
    ClipboardSnapshot read()override{
        Open opened(owner);ClipboardSnapshot result;result.sequence=sequence();
        auto copy=[&](UINT format,std::vector<uint8_t>& bytes){if(!IsClipboardFormatAvailable(format))return;HANDLE value=GetClipboardData(format);if(!value)return;SIZE_T size=GlobalSize(value);if(!size||size>512ull*1024*1024)throw std::runtime_error("Invalid clipboard image.");auto data=static_cast<const uint8_t*>(GlobalLock(value));if(!data)return;try{bytes.assign(data,data+size);}catch(...){GlobalUnlock(value);throw;}GlobalUnlock(value);};
        copy(png,result.packet.png);copy(CF_DIBV5,result.packet.dibV5);copy(CF_DIB,result.packet.dib);
        if(result.packet.png.empty()&&result.packet.dibV5.empty()&&result.packet.dib.empty()&&IsClipboardFormatAvailable(CF_BITMAP)){
            HBITMAP handle=HBITMAP(GetClipboardData(CF_BITMAP));BITMAP bitmap{};if(handle&&GetObject(handle,sizeof(bitmap),&bitmap)){checkSize(bitmap.bmWidth,bitmap.bmHeight);auto image=std::make_shared<Image>(bitmap.bmWidth,bitmap.bmHeight);
                BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=bitmap.bmWidth;info.bmiHeader.biHeight=-bitmap.bmHeight;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;HDC dc=CreateCompatibleDC(nullptr);if(!dc)throw std::runtime_error("Invalid clipboard image.");int rows=GetDIBits(dc,handle,0,bitmap.bmHeight,image->pixels.data(),&info,DIB_RGB_COLORS);DeleteDC(dc);if(rows!=bitmap.bmHeight)throw std::runtime_error("Invalid clipboard image.");for(auto& p:image->pixels)p.a=255;result.packet.bitmap=image;}}
        return result;
    }
};
}
