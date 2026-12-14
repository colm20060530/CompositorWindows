#pragma once
#include "../src/io.h"
#include <wincodec.h>
#include <wrl/client.h>
#include <cstring>
namespace decodefixture {
using Microsoft::WRL::ComPtr;
inline void require(HRESULT value){if(FAILED(value))throw std::runtime_error("Cannot create image decoding fixture: "+std::to_string(uint32_t(value)));}
inline bool equal(const comp::Image& a,const comp::Image& b){return a.width==b.width&&a.height==b.height&&!memcmp(a.pixels.data(),b.pixels.data(),a.pixels.size()*4);}
inline void be32(std::vector<uint8_t>& b,size_t offset,uint32_t value){for(int i=0;i<4;++i)b.at(offset+i)=uint8_t(value>>(24-i*8));}
inline std::vector<uint8_t> linearProfile(){
    // Synthetic RGB matrix/TRC profile, not copied from a system/vendor ICC.
    // D50-adapted sRGB colorimetric matrix; linear transfer gives an independent
    // 128 -> approximately 188 sRGB test, rather than comparing WIC to itself.
    std::vector<uint8_t> profile(128);be32(profile,8,0x02100000);memcpy(profile.data()+12,"mntrRGB XYZ ",12);memcpy(profile.data()+36,"acsp",4);
    be32(profile,24,0x07ea000a);be32(profile,28,0x00170000);be32(profile,32,0);
    be32(profile,68,0xf6d6);be32(profile,72,0x10000);be32(profile,76,0xd32d);memcpy(profile.data()+80,"CMPR",4);
    std::vector<std::pair<std::string,std::vector<uint8_t>>> tags;
    auto xyz=[&](const char* name,double x,double y,double z){std::vector<uint8_t> data(20);memcpy(data.data(),"XYZ ",4);int i=8;for(double value:{x,y,z}){be32(data,i,uint32_t(std::lround(value*65536)));i+=4;}tags.push_back({name,std::move(data)});};
    xyz("wtpt",.9642,1,.8249);xyz("rXYZ",.4360747,.2225045,.0139322);xyz("gXYZ",.3850649,.7168786,.0971045);xyz("bXYZ",.1430804,.0606169,.7141733);
    for(auto name:{"rTRC","gTRC","bTRC"}){std::vector<uint8_t> data(16);memcpy(data.data(),"curv",4);be32(data,8,1);data[12]=1;tags.push_back({name,std::move(data)});}
    std::string name="Compositor linear RGB fixture";std::vector<uint8_t> description(12+name.size()+1+78);memcpy(description.data(),"desc",4);be32(description,8,uint32_t(name.size()+1));memcpy(description.data()+12,name.c_str(),name.size()+1);tags.push_back({"desc",std::move(description)});
    std::string copyright="Copyright Compositor Windows test fixture.";std::vector<uint8_t> text(8+copyright.size()+1);memcpy(text.data(),"text",4);memcpy(text.data()+8,copyright.c_str(),copyright.size()+1);tags.push_back({"cprt",std::move(text)});
    profile.resize(132+12*tags.size());be32(profile,128,uint32_t(tags.size()));size_t table=132;
    for(const auto& tag:tags){while(profile.size()%4)profile.push_back(0);auto offset=profile.size();profile.insert(profile.end(),tag.second.begin(),tag.second.end());memcpy(profile.data()+table,tag.first.data(),4);be32(profile,table+4,uint32_t(offset));be32(profile,table+8,uint32_t(tag.second.size()));table+=12;}
    while(profile.size()%4)profile.push_back(0);be32(profile,0,uint32_t(profile.size()));return profile;
}
inline std::vector<uint8_t> encoded(const comp::Image& image,REFGUID container,unsigned pose=1,const std::vector<uint8_t>& profile={}){
    ComPtr<IWICImagingFactory> factory;require(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)));
    ComPtr<IStream> stream;require(CreateStreamOnHGlobal(nullptr,TRUE,&stream));ComPtr<IWICBitmapEncoder> encoder;require(factory->CreateEncoder(container,nullptr,&encoder));require(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;ComPtr<IPropertyBag2> properties;require(encoder->CreateNewFrame(&frame,&properties));
    if(container==GUID_ContainerFormatJpeg){PROPBAG2 property{};property.pstrName=const_cast<wchar_t*>(L"ImageQuality");VARIANT value{};value.vt=VT_R4;value.fltVal=1;require(properties->Write(1,&property,&value));}
    require(frame->Initialize(properties.Get()));require(frame->SetSize(image.width,image.height));require(frame->SetResolution(72,72));
    WICPixelFormatGUID format=container==GUID_ContainerFormatJpeg?GUID_WICPixelFormat24bppBGR:GUID_WICPixelFormat32bppBGRA;require(frame->SetPixelFormat(&format));
    if(container==GUID_ContainerFormatJpeg||container==GUID_ContainerFormatTiff){ComPtr<IWICMetadataQueryWriter> metadata;require(frame->GetMetadataQueryWriter(&metadata));PROPVARIANT value{};value.vt=VT_UI2;value.uiVal=USHORT(pose);require(metadata->SetMetadataByName(container==GUID_ContainerFormatJpeg?L"/app1/ifd/{ushort=274}":L"/ifd/{ushort=274}",&value));}
    if(!profile.empty()){ComPtr<IWICColorContext> context;require(factory->CreateColorContext(&context));require(context->InitializeFromMemory(profile.data(),UINT(profile.size())));IWICColorContext* pointer=context.Get();require(frame->SetColorContexts(1,&pointer));}
    auto pixels=image.pixels;for(auto& pixel:pixels)for(int channel=0;channel<3;++channel)(&pixel.b)[channel]=pixel.a?uint8_t(std::min(255,(int((&pixel.b)[channel])*255+pixel.a/2)/pixel.a)):0;
    ComPtr<IWICBitmap> bitmap;require(factory->CreateBitmapFromMemory(image.width,image.height,GUID_WICPixelFormat32bppBGRA,image.width*4,UINT(pixels.size()*4),reinterpret_cast<BYTE*>(pixels.data()),&bitmap));
    ComPtr<IWICFormatConverter> convert;require(factory->CreateFormatConverter(&convert));require(convert->Initialize(bitmap.Get(),format,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));require(frame->WriteSource(convert.Get(),nullptr));require(frame->Commit());require(encoder->Commit());
    STATSTG stats{};require(stream->Stat(&stats,STATFLAG_NONAME));HGLOBAL memory=nullptr;require(GetHGlobalFromStream(stream.Get(),&memory));auto data=static_cast<const uint8_t*>(GlobalLock(memory));if(!data)throw std::runtime_error("Fixture memory unavailable");std::vector<uint8_t> bytes(data,data+size_t(stats.cbSize.QuadPart));GlobalUnlock(memory);return bytes;
}
inline comp::Image markers(){comp::Image image(3,2);for(int i=0;i<6;++i)image.pixels[i]=comp::solid(uint8_t(25+i*35),uint8_t(210-i*25),uint8_t(i*37));return image;}
inline comp::Image expected(const comp::Image& source,unsigned pose){
    // Explicit labelled 2x3 layouts, independent of the implementation's WIC
    // operations: source ABC / DEF.
    static const int rows[8][6]={{0,1,2,3,4,5},{2,1,0,5,4,3},{5,4,3,2,1,0},{3,4,5,0,1,2},{0,3,1,4,2,5},{3,0,4,1,5,2},{5,2,4,1,3,0},{2,5,1,4,0,3}};
    if(pose<1||pose>8)pose=1;comp::Image result(pose>=5?2:3,pose>=5?3:2);for(int i=0;i<6;++i)result.pixels[i]=source.pixels[rows[pose-1][i]];return result;
}
}
