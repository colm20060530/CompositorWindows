// ImageImporter.swift decodeSVG (MIT): one raster asset, intrinsic Open size,
// proportional Import size. Direct2D replaces AppKit, with explicit subset checks.
#include "svg_import.h"
#include "io.h"
#include <windows.h>
#include <d3d11.h>
#include <d2d1_3.h>
#include <d2d1helper.h>
#include <dxgi.h>
#include <xmllite.h>
#include <shlwapi.h>
#include <wrl/client.h>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <cwctype>
#include <cstring>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"d2d1.lib")
#pragma comment(lib,"xmllite.lib")
#pragma comment(lib,"shlwapi.lib")
using Microsoft::WRL::ComPtr;
namespace comp {namespace {
void need(HRESULT hr){if(FAILED(hr))throw std::runtime_error("Cannot read or render SVG image. HRESULT="+std::to_string(uint32_t(hr)));}
void canceled(const std::atomic<bool>* c){if(c&&c->load())throw std::runtime_error("Operation canceled.");}
[[noreturn]] void unsupported(){throw std::runtime_error("SVG contains unsupported content. Convert text to outlines and remove filters, unsupported CSS and external resources before importing.");}
std::wstring trim(std::wstring s){auto a=s.find_first_not_of(L" \t\r\n"),b=s.find_last_not_of(L" \t\r\n");return a==s.npos?L"":s.substr(a,b-a+1);}
ComPtr<IStream> stream(const std::vector<char>& bytes){ComPtr<IStream> s;s.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(bytes.data()),UINT(bytes.size())));if(!s)throw std::bad_alloc();return s;}
const std::set<std::wstring> presentation={L"clip-path",L"clip-rule",L"color",L"display",L"fill",L"fill-opacity",L"fill-rule",L"opacity",L"overflow",L"stop-color",L"stop-opacity",L"stroke",L"stroke-dasharray",L"stroke-dashoffset",L"stroke-linecap",L"stroke-linejoin",L"stroke-miterlimit",L"stroke-opacity",L"stroke-width",L"visibility"};
#include "svg_styles.h"
const std::map<std::wstring,std::set<std::wstring>> attributes={
 {L"svg",{L"x",L"y",L"width",L"height",L"viewBox",L"preserveAspectRatio",L"version"}},
 {L"image",{L"x",L"y",L"width",L"height",L"preserveAspectRatio",L"href"}},
 {L"g",{}},{L"defs",{}},{L"title",{}},{L"desc",{}},{L"metadata",{}},
 {L"circle",{L"cx",L"cy",L"r"}},{L"ellipse",{L"cx",L"cy",L"rx",L"ry"}},
 {L"rect",{L"x",L"y",L"width",L"height",L"rx",L"ry"}},{L"line",{L"x1",L"y1",L"x2",L"y2"}},
 {L"path",{L"d"}},{L"polygon",{L"points"}},{L"polyline",{L"points"}},
 {L"clipPath",{L"clipPathUnits"}},{L"use",{L"x",L"y",L"width",L"height",L"href"}},
 {L"linearGradient",{L"x1",L"y1",L"x2",L"y2",L"gradientUnits",L"gradientTransform",L"spreadMethod",L"href"}},
 {L"radialGradient",{L"cx",L"cy",L"r",L"fx",L"fy",L"gradientUnits",L"gradientTransform",L"spreadMethod",L"href"}},
 {L"stop",{L"offset"}}
};
struct SVGInfo {double width=0,height=0;bool svg2Href=false;uint32_t images=0;};
double length(std::wstring value){value=trim(value);if(value.empty()||value.back()==L'%')return 0;wchar_t* end=nullptr;double n=wcstod(value.c_str(),&end);if(end==value.c_str()||!std::isfinite(n)||n<=0||n>1e9)throw std::runtime_error("Invalid SVG dimensions.");auto unit=trim(end);double scale=1;if(unit==L"in")scale=96;else if(unit==L"cm")scale=96/2.54;else if(unit==L"mm")scale=96/25.4;else if(unit==L"pt")scale=96/72.;else if(unit==L"pc")scale=16;else if(!unit.empty()&&unit!=L"px")unsupported();return n*scale;}
#include "svg_images.h"
SVGInfo inspect(const std::vector<char>& bytes,const std::atomic<bool>* cancel){
 auto s=stream(bytes);ComPtr<IXmlReader> reader;need(CreateXmlReader(__uuidof(IXmlReader),reinterpret_cast<void**>(reader.GetAddressOf()),nullptr));need(reader->SetProperty(XmlReaderProperty_DtdProcessing,DtdProcessing_Prohibit));need(reader->SetProperty(XmlReaderProperty_MaxElementDepth,128));need(reader->SetInput(s.Get()));
 bool root=false;int metadata=-1;size_t nodes=0;SVGInfo info;double vbw=0,vbh=0;std::set<std::wstring> ids;std::vector<std::wstring> refs,owners;std::map<std::wstring,std::set<std::wstring>> edges;
 auto reference=[&](const std::wstring& value){if(value.size()<2||value[0]!=L'#')unsupported();auto id=value.substr(1);refs.push_back(id);for(auto& owner:owners)if(!owner.empty())edges[owner].insert(id);};
 auto paint=[&](std::wstring value){if(value.find(L"var(")!=value.npos||value.find(L"/*")!=value.npos||value.find(L"!important")!=value.npos)unsupported();auto at=value.find(L"url(");if(at!=value.npos){if(at!=0||value.back()!=L')')unsupported();auto target=trim(value.substr(4,value.size()-5));if(target.size()>1&&(target.front()==L'\''||target.front()==L'\"')){if(target.back()!=target.front())unsupported();target=target.substr(1,target.size()-2);}reference(target);}};
 XmlNodeType type;HRESULT result;
 while((result=reader->Read(&type))==S_OK){canceled(cancel);if(++nodes>100000)throw std::runtime_error("SVG is too complex.");UINT depth=0;need(reader->GetDepth(&depth));
  if(metadata>=0){if(type==XmlNodeType_EndElement&&int(depth)==metadata+1)metadata=-1;continue;}
  if(type==XmlNodeType_EndElement){if(owners.size()>depth)owners.resize(depth);continue;}
  if(type==XmlNodeType_ProcessingInstruction||type==XmlNodeType_DocumentType)unsupported();
  if(type==XmlNodeType_Text||type==XmlNodeType_CDATA){const wchar_t* v;need(reader->GetValue(&v,nullptr));if(!trim(v).empty()&&owners.empty())unsupported();continue;}
  if(type!=XmlNodeType_Element)continue;
  const wchar_t *n,*ns;need(reader->GetLocalName(&n,nullptr));std::wstring name=n;need(reader->GetNamespaceUri(&ns,nullptr));if(*ns&&std::wstring(ns)!=L"http://www.w3.org/2000/svg")unsupported();
  if(!root){if(name!=L"svg"||depth!=0)unsupported();root=true;}else if(name==L"svg")unsupported();
  if(name==L"metadata"){if(!reader->IsEmptyElement())metadata=int(depth);continue;}
  auto allowed=attributes.find(name);if(allowed==attributes.end())unsupported();std::map<std::wstring,std::wstring> attrs;
  if(reader->MoveToFirstAttribute()==S_OK){do{const wchar_t *key,*value,*uri;need(reader->GetLocalName(&key,nullptr));need(reader->GetNamespaceUri(&uri,nullptr));need(reader->GetValue(&value,nullptr));std::wstring k=key,u=uri;
    if(u==L"http://www.w3.org/2000/xmlns/")continue;if(k==L"href"&&u.empty())info.svg2Href=true;
    if(!u.empty()&&!(u==L"http://www.w3.org/1999/xlink"&&k==L"href")&&!(u==L"http://www.w3.org/XML/1998/namespace"&&(k==L"space"||k==L"lang")))unsupported();
    if(u==L"http://www.w3.org/XML/1998/namespace")continue;
    if(k!=L"id"&&k!=L"style"&&k!=L"transform"&&!presentation.count(k)&&!allowed->second.count(k))unsupported();if(k==L"href"&&attrs.count(k))unsupported();attrs[k]=value;
   }while(reader->MoveToNextAttribute()==S_OK);need(reader->MoveToElement());}
  owners.resize(depth+1);owners[depth]=attrs[L"id"];if(!owners[depth].empty()&&!ids.insert(owners[depth]).second)throw std::runtime_error("Duplicate SVG id.");
  for(const auto& a:attrs){if(a.first==L"href"){if(name!=L"image")reference(a.second);}else if(presentation.count(a.first))paint(a.second);else if(a.first==L"style"){
    size_t start=0;while(start<a.second.size()){auto end=a.second.find(L';',start);auto item=trim(a.second.substr(start,end==a.second.npos?a.second.size()-start:end-start));if(!item.empty()){auto colon=item.find(L':');if(colon==item.npos||!presentation.count(trim(item.substr(0,colon))))unsupported();paint(trim(item.substr(colon+1)));}if(end==a.second.npos)break;start=end+1;}
   }}
  if(name==L"image"){svgImageGeometry(attrs);if(++info.images>256)throw std::runtime_error("SVG embedded images exceed the decode budget.");}
  if(depth==0){info.width=length(attrs[L"width"]);info.height=length(attrs[L"height"]);auto vb=attrs[L"viewBox"];if(!vb.empty()){std::replace(vb.begin(),vb.end(),L',',L' ');std::wistringstream in(vb);double x,y;std::wstring extra;if(!(in>>x>>y>>vbw>>vbh)||!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(vbw)||!std::isfinite(vbh)||vbw<=0||vbh<=0||in>>extra)throw std::runtime_error("Invalid SVG viewBox.");}}
  if(reader->IsEmptyElement())owners.resize(depth);
 }
 need(result);if(!root)throw std::runtime_error("Invalid SVG document.");for(auto& ref:refs)if(!ids.count(ref))throw std::runtime_error("Missing SVG referenced element.");
 std::map<std::wstring,int> visited;std::function<void(const std::wstring&)> visit=[&](const std::wstring& id){if(visited[id]==1)throw std::runtime_error("Cyclic SVG references.");if(visited[id]==2)return;visited[id]=1;for(auto& to:edges[id])visit(to);visited[id]=2;};for(auto& id:ids)visit(id);
 if(!info.width)info.width=vbw?(info.height?info.height*vbw/vbh:vbw):300;if(!info.height)info.height=vbh?info.width*vbh/vbw:150;
 if(!std::isfinite(info.width)||!std::isfinite(info.height)||info.width<=0||info.height<=0)throw std::runtime_error("Invalid SVG dimensions.");return info;
}
// Direct2D handles SVG 1.1 xlink:href, but can silently ignore SVG 2 href.
// Re-emit the validated XML with the latter expressed as the former; never do
// textual substitution, which could alter comments, quoted values or UTF-16.
std::vector<char> normalizeHref(const std::vector<char>& bytes,const std::atomic<bool>* cancel){
 auto input=stream(bytes);ComPtr<IXmlReader> reader;need(CreateXmlReader(__uuidof(IXmlReader),reinterpret_cast<void**>(reader.GetAddressOf()),nullptr));need(reader->SetProperty(XmlReaderProperty_DtdProcessing,DtdProcessing_Prohibit));need(reader->SetProperty(XmlReaderProperty_MaxElementDepth,128));need(reader->SetInput(input.Get()));
 ComPtr<IStream> output;need(CreateStreamOnHGlobal(nullptr,TRUE,&output));ComPtr<IXmlWriter> writer;need(CreateXmlWriter(__uuidof(IXmlWriter),reinterpret_cast<void**>(writer.GetAddressOf()),nullptr));need(writer->SetOutput(output.Get()));
 XmlNodeType type;HRESULT result;while((result=reader->Read(&type))==S_OK){canceled(cancel);
  const wchar_t *prefix=nullptr,*name=nullptr,*uri=nullptr,*value=nullptr;
  if(type==XmlNodeType_Element){need(reader->GetPrefix(&prefix,nullptr));need(reader->GetLocalName(&name,nullptr));need(reader->GetNamespaceUri(&uri,nullptr));need(writer->WriteStartElement(prefix,name,uri));
   if(reader->MoveToFirstAttribute()==S_OK){do{need(reader->GetPrefix(&prefix,nullptr));need(reader->GetLocalName(&name,nullptr));need(reader->GetNamespaceUri(&uri,nullptr));need(reader->GetValue(&value,nullptr));
    if(std::wstring(uri)==L"http://www.w3.org/2000/xmlns/")continue;
    if(std::wstring(name)==L"href"&&!*uri)need(writer->WriteAttributeString(L"xlink",L"href",L"http://www.w3.org/1999/xlink",value));
    else need(writer->WriteAttributeString(prefix,name,uri,value));
   }while(reader->MoveToNextAttribute()==S_OK);need(reader->MoveToElement());}
   if(reader->IsEmptyElement())need(writer->WriteEndElement());
  }else if(type==XmlNodeType_EndElement)need(writer->WriteFullEndElement());
  else if(type==XmlNodeType_Text){need(reader->GetValue(&value,nullptr));need(writer->WriteString(value));}
  else if(type==XmlNodeType_Whitespace){need(reader->GetValue(&value,nullptr));need(writer->WriteWhitespace(value));}
  else if(type==XmlNodeType_CDATA){need(reader->GetValue(&value,nullptr));need(writer->WriteCData(value));}
  else if(type==XmlNodeType_Comment){need(reader->GetValue(&value,nullptr));need(writer->WriteComment(value));}
  else if(type!=XmlNodeType_XmlDeclaration)unsupported();
 }
 need(result);need(writer->Flush());STATSTG stat{};need(output->Stat(&stat,STATFLAG_NONAME));if(stat.cbSize.QuadPart>32ull*1024*1024)throw std::runtime_error("SVG is too complex.");
 std::vector<char> normalized(size_t(stat.cbSize.QuadPart));LARGE_INTEGER zero{};need(output->Seek(zero,STREAM_SEEK_SET,nullptr));ULONG read=0;need(output->Read(normalized.data(),ULONG(normalized.size()),&read));if(read!=normalized.size())throw std::runtime_error("Cannot read normalized SVG.");return normalized;
}
}
bool isSVG(const std::filesystem::path& p){return _wcsicmp(p.extension().c_str(),L".svg")==0;}
static Image decodeSVGData(std::vector<char> bytes,std::optional<std::pair<int,int>> fitting,uint64_t remainingPixels,const std::atomic<bool>* cancel){
 struct COMScope{HRESULT r=CoInitializeEx(nullptr,COINIT_MULTITHREADED);~COMScope(){if(SUCCEEDED(r))CoUninitialize();}} com;
 canceled(cancel);if(bytes.empty()||bytes.size()>16*1024*1024)throw std::runtime_error("SVG file must be at most 16 MB.");bytes=normalizeStyles(bytes,cancel);auto info=inspect(bytes,cancel);if(info.svg2Href)bytes=normalizeHref(bytes,cancel);
 double scale=1;if(fitting){if(fitting->first<=0||fitting->second<=0)throw std::runtime_error("Invalid SVG target size.");scale=std::min({1.,fitting->first/info.width,fitting->second/info.height});}
 // SVG still rasterizes into one WARP texture, separate from the tiled canvas.
 constexpr int svgTextureSide=16384;
 constexpr uint64_t svgRasterPixels=32000000;
 auto w=std::max(1.,std::round(info.width*scale)),h=std::max(1.,std::round(info.height*scale));if(w>svgTextureSide||h>svgTextureSide||w*h>svgRasterPixels||w*h>remainingPixels)throw std::runtime_error("SVG exceeds the image size or pixel budget.");int width=int(w),height=int(h);canceled(cancel);if(info.images)bytes=normalizeEmbeddedImages(bytes,cancel);
 ComPtr<ID3D11Device> d3d;ComPtr<ID3D11DeviceContext> d3dContext;need(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&d3d,nullptr,&d3dContext));ComPtr<IDXGIDevice> dxgi;need(d3d.As(&dxgi));ComPtr<ID2D1Factory1> factory;need(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));ComPtr<ID2D1Device> device;need(factory->CreateDevice(dxgi.Get(),&device));ComPtr<ID2D1DeviceContext> base;need(device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,&base));ComPtr<ID2D1DeviceContext5> dc;if(FAILED(base.As(&dc)))throw std::runtime_error("SVG requires Windows 10 Creators Update or newer.");
 D3D11_TEXTURE2D_DESC desc{};desc.Width=width;desc.Height=height;desc.MipLevels=desc.ArraySize=1;desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=1;desc.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;ComPtr<ID3D11Texture2D> texture;need(d3d->CreateTexture2D(&desc,nullptr,&texture));ComPtr<IDXGISurface> surface;need(texture.As(&surface));ComPtr<ID2D1Bitmap1> bitmap;auto properties=D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET,D2D1::PixelFormat(desc.Format,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);need(dc->CreateBitmapFromDxgiSurface(surface.Get(),&properties,&bitmap));
 auto s=stream(bytes);ComPtr<ID2D1SvgDocument> svg;need(dc->CreateSvgDocument(s.Get(),D2D1::SizeF(float(info.width),float(info.height)),&svg));canceled(cancel);dc->SetTarget(bitmap.Get());dc->SetTransform(D2D1::Matrix3x2F::Scale(float(width/info.width),float(height/info.height)));dc->BeginDraw();dc->Clear(D2D1::ColorF(0,0.f));dc->DrawSvgDocument(svg.Get());need(dc->EndDraw());dc->SetTarget(nullptr);canceled(cancel);
 desc.BindFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;ComPtr<ID3D11Texture2D> staging;need(d3d->CreateTexture2D(&desc,nullptr,&staging));d3dContext->CopyResource(staging.Get(),texture.Get());D3D11_MAPPED_SUBRESOURCE mapped{};need(d3dContext->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped));struct Unmap{ID3D11DeviceContext* dc;ID3D11Resource* resource;~Unmap(){dc->Unmap(resource,0);}} unmap{d3dContext.Get(),staging.Get()};Image image(width,height);for(int y=0;y<height;++y){canceled(cancel);memcpy(image.pixels.data()+size_t(y)*width,static_cast<const char*>(mapped.pData)+size_t(y)*mapped.RowPitch,size_t(width)*4);}return image;
}
Image decodeSVGBytes(const uint8_t* source,size_t size,std::optional<std::pair<int,int>> fitting,uint64_t remainingPixels,const std::atomic<bool>* cancel){
 canceled(cancel);if(!source||!size||size>16*1024*1024)throw std::runtime_error("SVG file must be at most 16 MB.");return decodeSVGData(std::vector<char>(reinterpret_cast<const char*>(source),reinterpret_cast<const char*>(source)+size),fitting,remainingPixels,cancel);
}
Image loadSVG(const std::filesystem::path& path,std::optional<std::pair<int,int>> fitting,uint64_t remainingPixels,const std::atomic<bool>* cancel){
 canceled(cancel);auto size=std::filesystem::file_size(path);if(!size||size>16*1024*1024)throw std::runtime_error("SVG file must be at most 16 MB.");std::ifstream input(path,std::ios::binary);std::vector<char> bytes(size);if(!input.read(bytes.data(),std::streamsize(size)))throw std::runtime_error("Cannot read SVG file.");return decodeSVGData(std::move(bytes),fitting,remainingPixels,cancel);
}
}
