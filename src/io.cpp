#include "shape_ops.h"
#include "adjustment_ops.h"
#include "text_model.h"
#include "layer_effects.h"
#include "io.h"
#include "pixel_premultiply.h"
#include "svg_import.h"
#include "project_digest.h"
#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <fstream>
#include <set>
#include "../vendor/json.hpp"
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
using json=nlohmann::json;
namespace comp {
// WIC does not consistently honor the process longPathAware manifest. Use an
// absolute extended-length path for both the codec and project filesystem I/O.
static fs::path filePath(const fs::path& input){
    auto value=fs::absolute(input).lexically_normal().make_preferred().wstring();
    if(value.compare(0,4,L"\\\\?\\")==0)return value;
    if(value.compare(0,2,L"\\\\")==0)return L"\\\\?\\UNC\\"+value.substr(2);
    return L"\\\\?\\"+value;
}
static void hr(HRESULT v) {if(FAILED(v))throw std::runtime_error("Windows image operation failed ("+std::to_string(uint32_t(v))+").");}
std::string utf8(const std::wstring& s) {
    if(s.empty())return {};int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    if(!n)throw std::runtime_error("Invalid Unicode text.");std::string r(n,0);WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),r.data(),n,nullptr,nullptr);return r;
}
std::wstring wide(const std::string& s) {
    if(s.empty())return {};int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),int(s.size()),nullptr,0);
    if(!n)throw std::runtime_error("Invalid UTF-8 text.");std::wstring r(n,0);MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),r.data(),n);return r;
}
static ComPtr<IWICImagingFactory> factory() {
    ComPtr<IWICImagingFactory> f;hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f)));return f;
}
#include "image_decode.h"
Image loadImage(const fs::path& input,const std::atomic<bool>* cancel,uint64_t remainingPixels) {
    if(isSVG(input))return loadSVG(filePath(input),{},remainingPixels,cancel);
    auto path=filePath(input);if(fs::file_size(path)>1024ull*1024*1024)throw std::runtime_error("Encoded file exceeds 1 GiB.");
    auto f=factory();ComPtr<IWICBitmapDecoder> decoder;auto result=f->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder);
    auto extension=path.extension().wstring();bool heic=_wcsicmp(extension.c_str(),L".heic")==0||_wcsicmp(extension.c_str(),L".heif")==0;
    auto codecError=[](){throw std::runtime_error("Cannot decode HEIC/HEIF. Check the image and install compatible Windows HEIF/HEVC codecs if needed.");};
    if(FAILED(result)&&heic)codecError();hr(result);
    try{return imageio::decode(f.Get(),decoder.Get(),cancel,remainingPixels);}catch(const std::runtime_error& e){if(heic&&std::string(e.what()).rfind("Windows image operation failed (",0)==0)codecError();throw;}
}
void savePNG(const Image& image,const fs::path& input,double dpi,const std::atomic<bool>* cancel) {
    auto checkpoint=[&]{if(cancel&&cancel->load())throw std::runtime_error("PNG export canceled.");};
    checkSize(image.width,image.height);if(image.pixels.size()!=size_t(image.width)*image.height||!std::isfinite(dpi)||dpi<1||dpi>9600)throw std::runtime_error("Invalid PNG resolution or pixels.");checkpoint();
    auto path=filePath(input);
    auto f=factory();ComPtr<IWICStream> stream;hr(f->CreateStream(&stream));hr(stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> encoder;hr(f->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));hr(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;ComPtr<IPropertyBag2> props;hr(encoder->CreateNewFrame(&frame,&props));hr(frame->Initialize(props.Get()));
    hr(frame->SetSize(image.width,image.height));hr(frame->SetResolution(dpi,dpi));
    WICPixelFormatGUID fmt=GUID_WICPixelFormat32bppBGRA;hr(frame->SetPixelFormat(&fmt));
    if(!IsEqualGUID(fmt,GUID_WICPixelFormat32bppBGRA))throw std::runtime_error("PNG encoder did not accept BGRA pixels.");
    constexpr int rows=128;std::vector<Pixel> straight(size_t(image.width)*std::min(rows,image.height));
    for(int top=0;top<image.height;top+=rows){checkpoint();int count=std::min(rows,image.height-top);size_t pixels=size_t(image.width)*count;std::copy_n(image.pixels.data()+size_t(top)*image.width,pixels,straight.data());
        for(size_t i=0;i<pixels;++i){auto& p=straight[i];for(int c=0;c<3;++c)(&p.b)[c]=p.a?uint8_t(std::min(255,(int((&p.b)[c])*255+p.a/2)/p.a)):0;}
        hr(frame->WritePixels(count,image.width*4,UINT(pixels*4),reinterpret_cast<BYTE*>(straight.data())));
    }
    checkpoint();hr(frame->Commit());hr(encoder->Commit());checkpoint();
}
std::vector<uint8_t> encodePNG(const Image& image,const std::atomic<bool>* cancel){
    auto checkpoint=[&]{if(cancel&&cancel->load())throw std::runtime_error("Operation canceled.");};checkpoint();
    checkSize(image.width,image.height);if(image.pixels.size()!=size_t(image.width)*image.height)throw std::runtime_error("Invalid clipboard image.");
    auto f=factory();ComPtr<IStream> stream;hr(CreateStreamOnHGlobal(nullptr,TRUE,&stream));
    ComPtr<IWICBitmapEncoder> encoder;hr(f->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));hr(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;ComPtr<IPropertyBag2> props;hr(encoder->CreateNewFrame(&frame,&props));hr(frame->Initialize(props.Get()));hr(frame->SetSize(image.width,image.height));
    WICPixelFormatGUID fmt=GUID_WICPixelFormat32bppBGRA;hr(frame->SetPixelFormat(&fmt));if(fmt!=GUID_WICPixelFormat32bppBGRA)throw std::runtime_error("PNG encoder did not accept BGRA pixels.");
    std::vector<Pixel> pixels(size_t(image.width)*std::min(64,image.height));
    for(int y=0;y<image.height;y+=64){checkpoint();int rows=std::min(64,image.height-y);size_t count=size_t(rows)*image.width;std::copy_n(image.pixels.data()+size_t(y)*image.width,count,pixels.data());for(size_t i=0;i<count;++i){auto& p=pixels[i];for(int c=0;c<3;++c)(&p.b)[c]=p.a?uint8_t(std::min(255,(int((&p.b)[c])*255+p.a/2)/p.a)):0;}hr(frame->WritePixels(rows,image.width*4,UINT(count*4),reinterpret_cast<BYTE*>(pixels.data())));}
    checkpoint();hr(frame->Commit());hr(encoder->Commit());checkpoint();
    STATSTG info{};hr(stream->Stat(&info,STATFLAG_NONAME));if(!info.cbSize.QuadPart||info.cbSize.QuadPart>512ull*1024*1024)throw std::runtime_error("Encoded image exceeds 512 MB.");
    HGLOBAL global=nullptr;hr(GetHGlobalFromStream(stream.Get(),&global));auto data=static_cast<const uint8_t*>(GlobalLock(global));if(!data)throw std::runtime_error("Could not encode clipboard image.");
    std::vector<uint8_t> bytes;try{bytes.assign(data,data+size_t(info.cbSize.QuadPart));}catch(...){GlobalUnlock(global);throw;}GlobalUnlock(global);return bytes;
}
Image decodeImageBytes(const std::vector<uint8_t>& bytes,const std::atomic<bool>* cancel,uint64_t remainingPixels){
    if(bytes.empty()||bytes.size()>512ull*1024*1024)throw std::runtime_error("Invalid clipboard image.");
    auto f=factory();ComPtr<IWICStream> stream;hr(f->CreateStream(&stream));hr(stream->InitializeFromMemory(const_cast<BYTE*>(bytes.data()),DWORD(bytes.size())));
    ComPtr<IWICBitmapDecoder> decoder;hr(f->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder));return imageio::decode(f.Get(),decoder.Get(),cancel,remainingPixels);
}
std::optional<std::pair<int,int>> imageByteDimensions(const uint8_t* data,size_t size){
    if(!data||!size||size>512ull*1024*1024)return {};
    auto f=factory();ComPtr<IWICStream> stream;if(FAILED(f->CreateStream(&stream))||FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(data),DWORD(size))))return {};
    ComPtr<IWICBitmapDecoder> decoder;if(FAILED(f->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&decoder)))return {};
    ComPtr<IWICBitmapFrameDecode> frame;UINT w=0,h=0;if(FAILED(decoder->GetFrame(0,&frame))||FAILED(frame->GetSize(&w,&h)))return {};
    if(w<1||h<1||w>MaxSide||h>MaxSide||uint64_t(w)*h>MaxPixels)return {};
    if(imageio::orientation(frame.Get())>=5)std::swap(w,h);return std::pair<int,int>{int(w),int(h)};
}
static void jpegCancelled(const std::atomic<bool>* cancel){if(cancel&&cancel->load())throw std::runtime_error("JPEG export cancelled.");}
static std::array<int,3> jpegMatte(const Image& source,const JPEGOptions& options){
    checkSize(source.width,source.height);
    if(source.pixels.size()!=size_t(source.width)*source.height||!options.valid())
        throw std::runtime_error("Invalid JPEG options or pixels.");
    return {int(std::lround(options.matte[2]*255)),int(std::lround(options.matte[1]*255)),
        int(std::lround(options.matte[0]*255))};
}
static Pixel flattenJPEGPixel(Pixel p,const std::array<int,3>& matte){
    Pixel out;
    out.a=255;
    for(int c=0;c<3;++c)(&out.b)[c]=uint8_t(std::min(255,int((&p.b)[c])+(matte[c]*(255-p.a)+127)/255));
    return out;
}
Image flattenJPEG(const Image& source,const JPEGOptions& options,const std::atomic<bool>* cancel){
    const auto matte=jpegMatte(source,options);
    jpegCancelled(cancel);
    Image out(source.width,source.height);
    for(int y=0;y<source.height;++y){
        jpegCancelled(cancel);
        for(int x=0;x<source.width;++x)out.at(x,y)=flattenJPEGPixel(source.at(x,y),matte);
    }
    return out;
}
static std::vector<uint8_t> encodeJPEGBytes(const Image& source,const JPEGOptions& options,double dpi,const std::atomic<bool>* cancel){
    if(!std::isfinite(dpi)||dpi<1||dpi>9600)throw std::runtime_error("Invalid JPEG resolution.");
    const auto matte=jpegMatte(source,options);
    jpegCancelled(cancel);
    auto f=factory();ComPtr<IStream> stream;hr(CreateStreamOnHGlobal(nullptr,TRUE,&stream));ComPtr<IWICBitmapEncoder> encoder;hr(f->CreateEncoder(GUID_ContainerFormatJpeg,nullptr,&encoder));hr(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));ComPtr<IWICBitmapFrameEncode> frame;ComPtr<IPropertyBag2> props;hr(encoder->CreateNewFrame(&frame,&props));PROPBAG2 property{};property.pstrName=const_cast<wchar_t*>(L"ImageQuality");VARIANT value{};value.vt=VT_R4;value.fltVal=float(options.quality);hr(props->Write(1,&property,&value));hr(frame->Initialize(props.Get()));hr(frame->SetSize(source.width,source.height));hr(frame->SetResolution(dpi,dpi));WICPixelFormatGUID format=GUID_WICPixelFormat24bppBGR;hr(frame->SetPixelFormat(&format));if(format!=GUID_WICPixelFormat24bppBGR)throw std::runtime_error("JPEG encoder did not accept BGR pixels.");
    const int bandRows=64;
    const UINT stride=UINT(source.width)*3;
    std::vector<uint8_t> bgr(size_t(stride)*std::min(bandRows,source.height));
    for(int y=0;y<source.height;y+=bandRows){
        jpegCancelled(cancel);
        const int rows=std::min(bandRows,source.height-y);
        auto* dest=bgr.data();
        for(int row=y;row<y+rows;++row){
            jpegCancelled(cancel);
            for(int x=0;x<source.width;++x){
                const auto pixel=flattenJPEGPixel(source.at(x,row),matte);
                *dest++=pixel.b;
                *dest++=pixel.g;
                *dest++=pixel.r;
            }
        }
        hr(frame->WritePixels(UINT(rows),stride,stride*UINT(rows),bgr.data()));
    }
    jpegCancelled(cancel);
    hr(frame->Commit());hr(encoder->Commit());jpegCancelled(cancel);STATSTG info{};hr(stream->Stat(&info,STATFLAG_NONAME));if(!info.cbSize.QuadPart||info.cbSize.QuadPart>512ull*1024*1024)throw std::runtime_error("Encoded image exceeds 512 MB.");HGLOBAL global=nullptr;hr(GetHGlobalFromStream(stream.Get(),&global));auto data=static_cast<const uint8_t*>(GlobalLock(global));if(!data)throw std::runtime_error("Could not encode JPEG image.");std::vector<uint8_t> bytes;try{bytes.assign(data,data+size_t(info.cbSize.QuadPart));}catch(...){GlobalUnlock(global);throw;}GlobalUnlock(global);return bytes;
}
JPEGResult encodeJPEG(const Image& source,const JPEGOptions& options,double dpi,const std::atomic<bool>* cancel){
    auto bytes=encodeJPEGBytes(source,options,dpi,cancel);
    jpegCancelled(cancel);
    auto preview=decodeImageBytes(bytes);
    jpegCancelled(cancel);
    return {std::move(bytes),std::move(preview)};
}
void writeImageBytesAtomic(const std::vector<uint8_t>& bytes,const fs::path& input){
    if(bytes.empty()||bytes.size()>512ull*1024*1024)throw std::runtime_error("Invalid export data.");auto destination=filePath(input),temporary=destination;temporary+=L".saving-"+wide(newID());try{std::ofstream out(temporary,std::ios::binary|std::ios::trunc);if(!out)throw std::runtime_error("Could not write export file.");out.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));out.flush();if(!out)throw std::runtime_error("Could not write export file.");out.close();if(!out||!MoveFileExW(temporary.c_str(),destination.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Could not replace export file.");}catch(...){std::error_code ignored;fs::remove(temporary,ignored);throw;}
}
void replaceExportFile(const fs::path& staged,const fs::path& destination){
    auto source=filePath(staged),target=filePath(destination);
    if(!MoveFileExW(source.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("Could not replace export file.");
}
ImportSize loadImportSize(const fs::path& path){
    try{auto file=filePath(path);if(fs::file_size(file)>32)return ImportSize::FitCanvas;std::ifstream in(file);std::string value;if(!(in>>value))return ImportSize::FitCanvas;in>>std::ws;if(in.eof()&&!in.bad()&&value=="original")return ImportSize::Original;}catch(...){}return ImportSize::FitCanvas;
}
bool saveImportSize(const fs::path& path,ImportSize mode){
    if(!validImportSize(mode))return false;
    try{std::string value=mode==ImportSize::Original?"original\n":"fit\n";writeImageBytesAtomic(std::vector<uint8_t>(value.begin(),value.end()),path);return true;}catch(...){return false;}
}
double loadJPEGQuality(const fs::path& path){try{auto file=filePath(path);if(fs::file_size(file)>64)return .85;std::ifstream in(file);double quality=.85;if(!(in>>quality))return .85;in>>std::ws;if(in.eof()&&!in.bad()&&std::isfinite(quality))return std::clamp(quality,0.,1.);}catch(...){}return .85;}
bool saveJPEGQuality(const fs::path& path,double quality){if(!std::isfinite(quality)||quality<0||quality>1)return false;try{auto value=std::to_string(quality);writeImageBytesAtomic(std::vector<uint8_t>(value.begin(),value.end()),path);return true;}catch(...){return false;}}
GrayImage loadMaskPNG(const fs::path& input,uint64_t remainingPixels){
    auto path=filePath(input);if(fs::file_size(path)>1024ull*1024*1024)throw std::runtime_error("Encoded file exceeds 1 GiB.");
    auto f=factory();ComPtr<IWICBitmapDecoder> decoder;hr(f->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&decoder));
    GUID container;hr(decoder->GetContainerFormat(&container));ComPtr<IWICBitmapFrameDecode> frame;hr(decoder->GetFrame(0,&frame));WICPixelFormatGUID format;hr(frame->GetPixelFormat(&format));
    if(container!=GUID_ContainerFormatPng||format!=GUID_WICPixelFormat8bppGray)throw std::runtime_error("Mask asset must be an opaque Gray8 PNG.");
    UINT w,h;hr(frame->GetSize(&w,&h));checkSize(int(w),int(h));if(uint64_t(w)*h>remainingPixels)throw std::runtime_error("Source images exceed this computer's document pixel budget.");GrayImage out{int(w),int(h)};hr(frame->CopyPixels(nullptr,w,UINT(out.pixels.size()),out.pixels.data()));return out;
}
void saveMaskPNG(const GrayImage& image,const fs::path& input){
    auto f=factory();ComPtr<IWICStream> stream;hr(f->CreateStream(&stream));hr(stream->InitializeFromFilename(filePath(input).c_str(),GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> encoder;hr(f->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder));hr(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;ComPtr<IPropertyBag2> props;hr(encoder->CreateNewFrame(&frame,&props));hr(frame->Initialize(props.Get()));hr(frame->SetSize(image.width,image.height));
    WICPixelFormatGUID format=GUID_WICPixelFormat8bppGray;hr(frame->SetPixelFormat(&format));if(format!=GUID_WICPixelFormat8bppGray)throw std::runtime_error("Mask asset must be an opaque Gray8 PNG.");
    hr(frame->WritePixels(image.height,image.width,UINT(image.pixels.size()),const_cast<BYTE*>(image.pixels.data())));hr(frame->Commit());hr(encoder->Commit());
}
static bool validID(const std::string& id) {
    if(id.size()!=36)return false;for(size_t i=0;i<id.size();++i) {
        if(i==8||i==13||i==18||i==23){if(id[i]!='-')return false;}
        else if(!((id[i]>='0'&&id[i]<='9')||(id[i]>='A'&&id[i]<='F')||(id[i]>='a'&&id[i]<='f')))return false;
    }return true;
}
static void keys(const json& o,const std::set<std::string>& allowed,const char* subject) {
    if(!o.is_object())throw std::runtime_error(std::string("Invalid ")+subject);
    for(auto it=o.begin();it!=o.end();++it)if(!allowed.count(it.key())&&!it.value().is_null())
        throw std::runtime_error(std::string("This preview cannot preserve ")+subject+" field: "+it.key()+". Original file was not changed.");
}
#include "adjustment_io.h"
#include "mac_adjustment_io.h"
#include "effects_io.h"
#include "text_io.h"
static Placement readPlacement(const json& t){
    Placement l;keys(t,{"origin","size","rotation","flipX","flipY","sampling"},"transform");
    if(!t.at("origin").is_array()||t["origin"].size()!=2||!t.at("size").is_array()||t["size"].size()!=2)throw std::runtime_error("Invalid transform coordinates.");
    l.x=t["origin"][0].get<double>();l.y=t["origin"][1].get<double>();l.width=t["size"][0].get<double>();l.height=t["size"][1].get<double>();
    l.rotation=t.value("rotation",0.);l.flipX=t.value("flipX",false);l.flipY=t.value("flipY",false);
    auto sampling=t.value("sampling",std::string("High quality"));if(sampling!="High quality"&&sampling!="Smooth"&&sampling!="Nearest")throw std::runtime_error("Unsupported resampling mode.");l.sampling=sampling=="Nearest"?LayerSampling::Nearest:sampling=="Smooth"?LayerSampling::Smooth:LayerSampling::High;
    validatePlacement(l);return l;
}
static json writePlacement(const Placement& p){return {{"origin",{p.x,p.y}},{"size",{p.width,p.height}},{"rotation",p.rotation},{"flipX",p.flipX},{"flipY",p.flipY},{"sampling",p.sampling==LayerSampling::Nearest?"Nearest":p.sampling==LayerSampling::Smooth?"Smooth":"High quality"}};}
Document loadProject(fs::path path) {
    path=filePath(path);
    if(path.filename()==L"manifest.json")path=path.parent_path();
    auto file=path/L"manifest.json";if(fs::file_size(file)>4*1024*1024)throw std::runtime_error("Project manifest exceeds 4 MB.");
    std::ifstream in(file);json j=json::parse(in,[](int depth,json::parse_event_t,json&){if(depth>64)throw std::runtime_error("Project JSON nesting is too deep.");return true;});keys(j,{"format","version","colorSpace","documentID","width","height","resolution","activeLayerID","layers","guides"},"document");
    if(j.at("format")!="com.compositor.project"||j.at("colorSpace")!="sRGB"||!j.at("version").is_number_integer()||j.at("version").get<int64_t>()<1||j.at("version").get<int64_t>()>15)
        throw std::runtime_error("Unsupported Compositor format, version or color space.");
    if(!j.at("width").is_number_integer()||!j.at("height").is_number_integer())throw std::runtime_error("Canvas dimensions must be whole pixels.");
    int64_t width=j.at("width").get<int64_t>(),height=j.at("height").get<int64_t>();if(width<1||width>MaxSide||height<1||height>MaxSide)throw std::runtime_error("Canvas dimensions exceed supported limits.");
    Document d;d.width=int(width);d.height=int(height);checkSize(d.width,d.height);
    if(j.contains("guides")&&!j["guides"].is_null()){
        auto& guides=j["guides"];if(!guides.is_array()||guides.size()>1000||(!guides.empty()&&j["version"].get<int>()<8))throw std::runtime_error("Invalid guide format version or count.");
        for(const auto& item:guides){keys(item,{"id","axis","position"},"guide");CanvasGuide guide;guide.id=item.at("id").get<std::string>();auto axis=item.at("axis").get<std::string>();if(axis!="vertical"&&axis!="horizontal")throw std::runtime_error("Invalid guide identity, axis or position.");guide.axis=axis=="vertical"?GuideAxis::Vertical:GuideAxis::Horizontal;guide.position=item.at("position").get<double>();for(char& c:guide.id)if(c>='a'&&c<='f')c=char(c-'a'+'A');d.guides.push_back(std::move(guide));}
        validateGuides(d.guides);
    }
    d.id=j.at("documentID").get<std::string>();if(!validID(d.id))throw std::runtime_error("Invalid document UUID.");
    d.resolution=j.value("resolution",72.);auto active=j.value("activeLayerID",json());
    auto& layers=j.at("layers");if(!layers.is_array()||layers.size()>256)throw std::runtime_error("Invalid layers or more than 256 layers.");
    std::set<std::string> ids;uint64_t pixels=0;
    for(const auto& item:layers) {
        keys(item,{"id","name","imageFile","isVisible","isGroup","parentID","opacity","blendMode","transform","maskFile","maskEnabled","maskLinked","maskPlacement","maskSourceID","shape","adjustment","effects","text"},"layer");
        Layer l;l.id=item.at("id").get<std::string>();auto canonical=l.id;for(char& c:canonical)if(c>='a'&&c<='f')c=char(c-'a'+'A');if(!validID(l.id)||!ids.insert(canonical).second)throw std::runtime_error("Invalid or repeated layer UUID.");
        l.isGroup=item.value("isGroup",false);
        if(item.contains("maskSourceID")&&!item["maskSourceID"].is_null()){l.maskSourceID=item["maskSourceID"].get<std::string>();if(!validID(l.maskSourceID)||j["version"].get<int>()<5)throw std::runtime_error("Invalid clipping mask graph.");for(char& c:l.maskSourceID)if(c>='a'&&c<='f')c=char(c-'a'+'A');}
        if(item.contains("parentID")&&!item["parentID"].is_null()){l.parentID=item["parentID"].get<std::string>();if(!validID(l.parentID))throw std::runtime_error("Invalid layer hierarchy.");for(char& c:l.parentID)if(c>='a'&&c<='f')c=char(c-'a'+'A');}
        if((l.isGroup||!l.parentID.empty())&&j["version"].get<int>()<2)throw std::runtime_error("Invalid group format version.");
        l.name=wide(item.at("name").get<std::string>());l.visible=item.value("isVisible",true);l.opacity=item.value("opacity",1.);
        std::string mode=item.value("blendMode",std::string("Normal"));int b=0;for(;b<BlendCount;++b)if(mode==BlendNames[b])break;
        if(b==BlendCount)throw std::runtime_error("Unsupported blend mode: "+mode);l.blend=Blend(b);
        if(l.isGroup&&(l.blend!=Blend::Normal||(l.opacity!=1&&j["version"].get<int>()<8)||(item.contains("imageFile")&&!item["imageFile"].is_null())))throw std::runtime_error("Invalid group appearance or image.");
        static_cast<Placement&>(l)=readPlacement(item.at("transform"));
        if(item.contains("imageFile")&&!item["imageFile"].is_null()) {
            auto name=item["imageFile"].get<std::string>();if(name!=l.id+".png")throw std::runtime_error("Unsafe or invalid image asset filename.");
            auto img=path/L"images"/wide(name);
            if(fs::is_symlink(img)||fs::is_symlink(path/L"images"))throw std::runtime_error("Symbolic image links are not accepted.");
            auto image=std::make_shared<Image>(loadImage(img,nullptr,MaxSourcePixels-pixels));pixels+=image->pixels.size();l.image=std::move(image);
        }
        if(item.contains("shape")&&!item["shape"].is_null()){
            const auto& sh=item["shape"];keys(sh,{"kind","red","green","blue","cornerRadius","lineWidth","start","end"},"shape");ShapeStyle style;
            auto kind=sh.at("kind").get<std::string>();if(kind!="Rectangle"&&kind!="Ellipse"&&kind!="Line")throw std::runtime_error("Invalid shape size or style.");style.kind=kind=="Rectangle"?ShapeKind::Rectangle:kind=="Ellipse"?ShapeKind::Ellipse:ShapeKind::Line;
            style.color={sh.at("red").get<double>(),sh.at("green").get<double>(),sh.at("blue").get<double>()};style.cornerRadius=sh.at("cornerRadius").get<double>();
            if(sh.contains("lineWidth")&&!sh["lineWidth"].is_null())style.lineWidth=sh["lineWidth"].get<double>();
            auto point=[&](const char* name)->std::optional<ShapePoint>{if(!sh.contains(name)||sh[name].is_null())return {};const auto& q=sh[name];if(!q.is_array()||q.size()!=2)throw std::runtime_error("Invalid shape size or style.");return ShapePoint{q[0].get<double>(),q[1].get<double>()};};style.start=point("start");style.end=point("end");
            if(!validShapeStyle(style)||!l.image||l.isGroup)throw std::runtime_error("Invalid shape size or style.");l.shape=LayerShape{style,l.image};
        }
        if(item.contains("text")&&!item["text"].is_null())l.text=readText(item["text"],l.image,j["version"].get<int>());
        int formatVersion=j["version"].get<int>();
        if(item.contains("effects")&&!item["effects"].is_null()){if(formatVersion>11&&formatVersion<15)throw std::runtime_error("Invalid layer effects format version.");l.effects=readEffects(item["effects"]);}
        if(item.contains("adjustment")&&!item["adjustment"].is_null()){
            if(formatVersion<=11){if(formatVersion<7)throw std::runtime_error("Invalid adjustment format version.");l.adjustment=readMacAdjustment(item["adjustment"]);if((l.adjustment->kind==AdjustmentKind::GaussianBlur||l.adjustment->kind==AdjustmentKind::MotionBlur||l.adjustment->kind==AdjustmentKind::AddNoise)&&formatVersion<9)throw std::runtime_error("Invalid adjustment format version.");}
            else{l.adjustment=readAdjustment(item["adjustment"]);if(l.adjustment->kind>=AdjustmentKind::Grain&&formatVersion<14)throw std::runtime_error("Invalid adjustment format version.");if(l.adjustment->kind>=AdjustmentKind::Exposure&&formatVersion<13)throw std::runtime_error("Invalid adjustment format version.");}
        }
        bool hasMask=item.contains("maskFile")&&!item["maskFile"].is_null();
        bool placed=item.contains("maskPlacement")&&!item["maskPlacement"].is_null();
        bool maskMetadata=placed||(item.contains("maskEnabled")&&!item["maskEnabled"].is_null())||(item.contains("maskLinked")&&!item["maskLinked"].is_null());
        if((hasMask||maskMetadata)&&j["version"].get<int>()<(l.isGroup?6:4))throw std::runtime_error("Invalid mask format version.");
        if(maskMetadata&&!hasMask)throw std::runtime_error("Mask metadata requires a mask asset.");
        if(item.contains("maskLinked")&&!item["maskLinked"].is_null())l.maskLinked=item["maskLinked"].get<bool>();
        if(placed){l.maskPlacement=readPlacement(item["maskPlacement"]);}
        if(hasMask){auto name=item["maskFile"].get<std::string>();if(name!=l.id+".mask.png")throw std::runtime_error("Unsafe or invalid mask asset filename.");
            auto asset=path/L"images"/wide(name);if(fs::is_symlink(asset)||fs::is_symlink(path/L"images"))throw std::runtime_error("Symbolic image links are not accepted.");
            l.mask=std::make_shared<GrayImage>(loadMaskPNG(asset,MaxSourcePixels-pixels));pixels+=l.mask->pixels.size();
            if(item.contains("maskEnabled")&&!item["maskEnabled"].is_null())l.maskEnabled=item["maskEnabled"].get<bool>();
        }
        l.id=canonical;
        if(active.is_string()){auto selected=active.get<std::string>();for(char& c:selected)if(c>='a'&&c<='f')c=char(c-'a'+'A');if(selected==l.id)d.active=int(d.layers.size());}
        d.layers.push_back(std::move(l));
    }
    if(!active.is_null()&&d.active<0)throw std::runtime_error("Active layer is missing.");
    validate(d);return d;
}
// IO/ImageExporter.swift and ProjectStore.swift (MIT): a white-matted JPEG
// of the captured save snapshot. This file is derived, outside the manifest.
static constexpr int projectPreviewSide=1024;
static constexpr uint64_t projectPreviewFileLimit=4*1024*1024;

static void writeSavedProjectPreview(const Document& document,const fs::path& stage){
    // Keep extra rendering bounded on the CPU and skip oversized snapshots.
    const uint64_t canvasPixels=uint64_t(document.width)*document.height;
    if(canvasPixels>8000000||documentSourcePixels(document)>32000000)return;
    const auto visible=std::count_if(document.layers.begin(),document.layers.end(),
                                    [](const Layer& layer){return layer.visible&&!layer.isGroup;});
    if(canvasPixels*visible>64000000)return;

    const auto directory=stage/L"QuickLook";
    bool created=false;
    try{
        auto image=composite(document);
        const int longest=std::max(image.width,image.height);
        if(longest>projectPreviewSide){
            const double scale=double(projectPreviewSide)/longest;
            Image scaled(std::max(1,int(std::lround(image.width*scale))),
                         std::max(1,int(std::lround(image.height*scale))));
            auto wic=factory();
            ComPtr<IWICBitmap> input;
            hr(wic->CreateBitmapFromMemory(image.width,image.height,GUID_WICPixelFormat32bppPBGRA,
                                           image.width*4,UINT(image.pixels.size()*4),
                                           reinterpret_cast<BYTE*>(image.pixels.data()),&input));
            ComPtr<IWICBitmapScaler> scaler;
            hr(wic->CreateBitmapScaler(&scaler));
            hr(scaler->Initialize(input.Get(),scaled.width,scaled.height,WICBitmapInterpolationModeFant));
            hr(scaler->CopyPixels(nullptr,scaled.width*4,UINT(scaled.pixels.size()*4),
                                  reinterpret_cast<BYTE*>(scaled.pixels.data())));
            image=std::move(scaled);
        }
        const auto bytes=encodeJPEGBytes(image,JPEGOptions{.8,{1,1,1}},document.resolution,nullptr);
        if(bytes.size()>projectPreviewFileLimit)return;
        created=fs::create_directory(directory);
        if(created)writeImageBytesAtomic(bytes,directory/L"Preview.jpg");
    }catch(...){
        // An optional preview cannot invalidate a successfully staged project.
        if(created){std::error_code ignored;fs::remove(directory,ignored);}
    }
}

std::optional<Image> loadSavedProjectPreview(const fs::path& input){
    const auto manifest=filePath(input);
    if(manifest.filename()!=L"manifest.json"||_wcsicmp(manifest.parent_path().extension().c_str(),L".comp")!=0||
       !fs::is_regular_file(manifest))
        throw std::runtime_error("Select manifest.json inside a .comp folder.");
    const auto preview=manifest.parent_path()/L"QuickLook"/L"Preview.jpg";
    std::error_code error;
    const auto size=fs::file_size(preview,error);
    if(error==std::errc::no_such_file_or_directory)return {};
    if(error||size<3||size>projectPreviewFileLimit)
        throw std::runtime_error("Could not read the saved project preview.");
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    std::ifstream stream(preview,std::ios::binary);
    if(!stream.read(reinterpret_cast<char*>(bytes.data()),std::streamsize(bytes.size()))||
       bytes[0]!=0xff||bytes[1]!=0xd8||bytes[2]!=0xff)
        throw std::runtime_error("Could not read the saved project preview.");
    const auto dimensions=imageByteDimensions(bytes.data(),bytes.size());
    if(!dimensions||std::max(dimensions->first,dimensions->second)>projectPreviewSide)
        throw std::runtime_error("Could not read the saved project preview.");
    return decodeImageBytes(bytes,nullptr,uint64_t(projectPreviewSide)*projectPreviewSide);
}

void saveProject(const Document& d,const fs::path& input,ProjectDigest* writtenDigest) {
    auto path=filePath(input);
    validate(d);if(path.extension()!=L".comp")throw std::runtime_error("Project folder must end in .comp.");
    if(path.parent_path().empty()||!fs::is_directory(path.parent_path()))throw std::runtime_error("Save location does not exist.");
    if(fs::exists(path)&&(!fs::is_directory(path)||!fs::exists(path/L"manifest.json")))throw std::runtime_error("Destination is not an existing Compositor project.");
    if(fs::exists(path)){
        loadProject(path); // Refuse to overwrite an unsupported or damaged document.
        // Windows currently writes a different representation/version for
        // adjustments and effects. Preserve upstream packages in place.
        std::ifstream existing(path/L"manifest.json");json original=json::parse(existing);if(original.at("version").get<int>()<=11)for(const auto& layer:original.at("layers"))if((layer.contains("adjustment")&&!layer["adjustment"].is_null())||(layer.contains("effects")&&!layer["effects"].is_null()))throw std::runtime_error("Use Save As to preserve the original upstream project.");
    }
    auto stage=path;stage+=L".saving-"+wide(newID());auto backup=path;backup+=L".backup-"+wide(newID());
    bool moved=false,created=false;
    try {
        if(!fs::create_directory(stage))throw std::runtime_error("Save staging directory already exists.");created=true;fs::create_directory(stage/L"images");
        int version=std::any_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return l.isGroup;})?8:3;
        if(version<4&&std::any_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return bool(l.mask);}))version=4;
        if(std::any_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return !l.maskSourceID.empty();}))version=std::max(version,5);
        if(!d.guides.empty())version=std::max(version,8);
        if(std::any_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return liveText(l);}))version=std::max(version,11);
        if(std::any_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return bool(l.adjustment);}))version=12;
        if(std::any_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return l.adjustment&&l.adjustment->kind>=AdjustmentKind::Exposure;}))version=13;
        if(std::any_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return l.adjustment&&l.adjustment->kind>=AdjustmentKind::Grain;}))version=14;
        if(std::any_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return bool(l.effects);}))version=15;
        json j={{"format","com.compositor.project"},{"version",version},{"colorSpace","sRGB"},{"documentID",d.id},{"width",d.width},{"height",d.height},{"resolution",d.resolution},{"layers",json::array()}};
        if(d.active>=0&&d.active<int(d.layers.size()))j["activeLayerID"]=d.layers[d.active].id;
        if(!d.guides.empty()){j["guides"]=json::array();for(const auto& g:d.guides)j["guides"].push_back({{"id",g.id},{"axis",g.axis==GuideAxis::Vertical?"vertical":"horizontal"},{"position",g.position}});}
        for(const auto& l:d.layers) {
            json item={{"id",l.id},{"name",utf8(l.name)},{"isVisible",l.visible},{"isGroup",l.isGroup},{"opacity",l.opacity},{"blendMode",BlendNames[int(l.blend)]},
                {"transform",{{"origin",{l.x,l.y}},{"size",{l.width,l.height}},{"rotation",l.rotation},{"flipX",l.flipX},{"flipY",l.flipY},{"sampling",l.sampling==LayerSampling::Nearest?"Nearest":l.sampling==LayerSampling::Smooth?"Smooth":"High quality"}}}};
            if(!l.maskSourceID.empty())item["maskSourceID"]=l.maskSourceID;
            if(!l.parentID.empty())item["parentID"]=l.parentID;
            if(liveText(l))item["text"]=writeText(l.text->style);
            if(liveShape(l)){const auto& sh=l.shape->style;json style={{"kind",sh.kind==ShapeKind::Rectangle?"Rectangle":sh.kind==ShapeKind::Ellipse?"Ellipse":"Line"},{"red",sh.color[0]},{"green",sh.color[1]},{"blue",sh.color[2]},{"cornerRadius",sh.cornerRadius}};if(sh.lineWidth)style["lineWidth"]=*sh.lineWidth;if(sh.start)style["start"]=json::array({sh.start->x,sh.start->y});if(sh.end)style["end"]=json::array({sh.end->x,sh.end->y});item["shape"]=std::move(style);}
            if(l.effects)item["effects"]=writeEffects(*l.effects);
            if(l.adjustment)item["adjustment"]=writeAdjustment(*l.adjustment);
            if(l.image) {std::string name=l.id+".png";savePNG(*l.image,stage/L"images"/wide(name),d.resolution);item["imageFile"]=name;}
            if(l.mask){std::string name=l.id+".mask.png";saveMaskPNG(*l.mask,stage/L"images"/wide(name));item["maskFile"]=name;item["maskEnabled"]=l.maskEnabled;item["maskLinked"]=l.maskLinked;if(l.maskPlacement)item["maskPlacement"]=writePlacement(*l.maskPlacement);}
            j["layers"].push_back(item);
        }
        std::ofstream out(stage/L"manifest.json",std::ios::binary);out<<j.dump(2);out.flush();if(!out)throw std::runtime_error("Project manifest could not be written.");out.close();
        writeSavedProjectPreview(d,stage);
        if(writtenDigest)*writtenDigest=projectDigest(stage);
        if(fs::exists(path)) {fs::rename(path,backup);moved=true;}
        fs::rename(stage,path);
        // Keep the previous package intact as a recovery copy; never delete user-owned package contents.
    } catch(...) {
        if(moved&&!fs::exists(path)) {std::error_code e;fs::rename(backup,path,e);}
        // Only the unique staging directory created by this operation is eligible for cleanup.
        if(created){std::error_code e;fs::remove_all(stage,e);}throw;
    }
}
}
