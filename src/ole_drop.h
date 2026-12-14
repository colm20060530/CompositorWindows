#pragma once
#include "windows_clipboard.h"
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <array>
#include <cstddef>
#include <atomic>
#include <functional>
#include <filesystem>

namespace comp {
// Windows IDataObject substitute for upstream ImageFileDrop image providers.
// The source retains ownership of each STGMEDIUM; copy before ReleaseStgMedium.
struct VirtualDropFile {std::wstring name;std::vector<uint8_t> bytes;std::string failure;};
struct OleDropPayload {POINT point{};bool shift=false;std::vector<std::filesystem::path> files;std::vector<VirtualDropFile> virtualFiles;ClipboardPacket image;std::string failure;};
class OleDropTarget final : public IDropTarget {
    std::atomic<ULONG> refs_{1};bool acceptable_=false;UINT png_=RegisterClipboardFormatW(L"PNG"),fileGroupW_=RegisterClipboardFormatW(L"FileGroupDescriptorW"),fileGroupA_=RegisterClipboardFormatW(L"FileGroupDescriptor"),fileContent_=RegisterClipboardFormatW(L"FileContents");
    std::function<bool(POINT)> canDrop_;std::function<void(POINT,bool)> hover_;std::function<bool(OleDropPayload&&)> deliver_;
    static FORMATETC format(CLIPFORMAT f,DWORD tymed=TYMED_HGLOBAL,LONG index=-1){return FORMATETC{f,nullptr,DVASPECT_CONTENT,index,tymed};}
    static bool available(IDataObject* data,CLIPFORMAT f,DWORD tymed=TYMED_HGLOBAL){auto q=format(f,tymed);return data&&SUCCEEDED(data->QueryGetData(&q));}
    static std::vector<uint8_t> bytes(IDataObject* data,CLIPFORMAT f,size_t remaining){
        auto q=format(f);STGMEDIUM m{};if(FAILED(data->GetData(&q,&m)))return {};struct Release{STGMEDIUM* p;~Release(){ReleaseStgMedium(p);}} release{&m};
        if(m.tymed!=TYMED_HGLOBAL||!m.hGlobal)throw std::runtime_error("Invalid dropped image data.");SIZE_T n=GlobalSize(m.hGlobal);if(!n||n>remaining)throw std::runtime_error("Dropped image data is too large or invalid.");
        auto p=static_cast<const uint8_t*>(GlobalLock(m.hGlobal));if(!p)throw std::runtime_error("Could not read dropped image data.");std::vector<uint8_t> out;try{out.assign(p,p+n);}catch(...){GlobalUnlock(m.hGlobal);throw;}GlobalUnlock(m.hGlobal);return out;
    }
    static std::vector<std::filesystem::path> files(IDataObject* data){
        auto q=format(CF_HDROP);STGMEDIUM m{};if(FAILED(data->GetData(&q,&m)))throw std::runtime_error("Could not read dropped files.");struct Release{STGMEDIUM* p;~Release(){ReleaseStgMedium(p);}} release{&m};
        if(m.tymed!=TYMED_HGLOBAL||!m.hGlobal||GlobalSize(m.hGlobal)<sizeof(DROPFILES))throw std::runtime_error("Invalid dropped file list.");HDROP h=HDROP(m.hGlobal);UINT count=DragQueryFileW(h,0xffffffff,nullptr,0);if(!count||count>256)throw std::runtime_error("Too many files selected for import.");std::vector<std::filesystem::path> out;out.reserve(count);
        for(UINT i=0;i<count;++i){UINT n=DragQueryFileW(h,i,nullptr,0);if(!n||n>=32768)throw std::runtime_error("Invalid dropped file path.");std::wstring s(size_t(n)+1,L'\0');if(DragQueryFileW(h,i,s.data(),n+1)!=n)throw std::runtime_error("Invalid dropped file path.");s.resize(n);out.emplace_back(std::move(s));}return out;
    }
    static std::shared_ptr<Image> bitmap(IDataObject* data){
        auto q=format(CF_BITMAP,TYMED_GDI);STGMEDIUM m{};if(FAILED(data->GetData(&q,&m)))return {};struct Release{STGMEDIUM* p;~Release(){ReleaseStgMedium(p);}} release{&m};
        if(m.tymed!=TYMED_GDI||!m.hBitmap)throw std::runtime_error("Invalid dropped bitmap.");BITMAP b{};if(!GetObject(m.hBitmap,sizeof(b),&b))throw std::runtime_error("Invalid dropped bitmap.");checkSize(b.bmWidth,b.bmHeight);auto out=std::make_shared<Image>(b.bmWidth,b.bmHeight);BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=b.bmWidth;info.bmiHeader.biHeight=-b.bmHeight;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;HDC dc=CreateCompatibleDC(nullptr);if(!dc)throw std::runtime_error("Could not read dropped bitmap.");int rows=GetDIBits(dc,m.hBitmap,0,b.bmHeight,out->pixels.data(),&info,DIB_RGB_COLORS);DeleteDC(dc);if(rows!=b.bmHeight)throw std::runtime_error("Could not read dropped bitmap.");for(auto& p:out->pixels)p.a=255;return out;
    }
    static std::vector<uint8_t> virtualContent(IDataObject* data,CLIPFORMAT content,LONG index,size_t remaining){
        STGMEDIUM medium{};auto query=format(content,TYMED_ISTREAM,index);HRESULT hr=data->GetData(&query,&medium);
        if(FAILED(hr)){query.tymed=TYMED_HGLOBAL;hr=data->GetData(&query,&medium);}if(FAILED(hr))throw std::runtime_error("Could not read a virtual dropped file.");
        struct Release{STGMEDIUM* p;~Release(){ReleaseStgMedium(p);}} release{&medium};std::vector<uint8_t> out;
        if(medium.tymed==TYMED_HGLOBAL){SIZE_T n=medium.hGlobal?GlobalSize(medium.hGlobal):0;if(!n||n>remaining)throw std::runtime_error("Dropped image data is too large or invalid.");auto p=static_cast<const uint8_t*>(GlobalLock(medium.hGlobal));if(!p)throw std::runtime_error("Could not read a virtual dropped file.");try{out.assign(p,p+n);}catch(...){GlobalUnlock(medium.hGlobal);throw;}GlobalUnlock(medium.hGlobal);}
        else if(medium.tymed==TYMED_ISTREAM&&medium.pstm){std::array<uint8_t,65536> block{};for(;;){ULONG received=0;HRESULT read=medium.pstm->Read(block.data(),ULONG(block.size()),&received);if(FAILED(read))throw std::runtime_error("Could not read a virtual dropped file.");if(received>block.size()||size_t(received)>remaining-out.size())throw std::runtime_error("Dropped image data is too large or invalid.");if(received){size_t need=out.size()+received;if(need>out.capacity())out.reserve(std::min(remaining,std::max(need,std::max<size_t>(65536,out.capacity()*2))));out.insert(out.end(),block.data(),block.data()+received);}if(read==S_FALSE||!received)break;}}
        else throw std::runtime_error("Unsupported virtual file transfer.");if(out.empty())throw std::runtime_error("Could not read a virtual dropped file.");return out;
    }
    static std::vector<VirtualDropFile> virtualFiles(IDataObject* data,CLIPFORMAT group,CLIPFORMAT content,bool unicode){
        auto query=format(group);STGMEDIUM medium{};if(FAILED(data->GetData(&query,&medium)))throw std::runtime_error("Could not read virtual file names.");struct Release{STGMEDIUM* p;~Release(){ReleaseStgMedium(p);}} release{&medium};
        if(medium.tymed!=TYMED_HGLOBAL||!medium.hGlobal)throw std::runtime_error("Invalid virtual file list.");SIZE_T size=GlobalSize(medium.hGlobal);auto raw=static_cast<const uint8_t*>(GlobalLock(medium.hGlobal));if(!raw)throw std::runtime_error("Invalid virtual file list.");
        struct Unlock{HGLOBAL h;~Unlock(){if(h)GlobalUnlock(h);}} unlock{medium.hGlobal};UINT count=0;if(size<sizeof(count))throw std::runtime_error("Invalid virtual file list.");std::memcpy(&count,raw,sizeof(count));size_t offset=unicode?offsetof(FILEGROUPDESCRIPTORW,fgd):offsetof(FILEGROUPDESCRIPTORA,fgd),stride=unicode?sizeof(FILEDESCRIPTORW):sizeof(FILEDESCRIPTORA);if(!count||count>256||size<offset||count>(size-offset)/stride)throw std::runtime_error("Invalid virtual file list.");
        struct Descriptor{std::wstring name;DWORD flags=0,attributes=0;uint64_t size=0;std::string failure;};std::vector<Descriptor> descriptors;descriptors.reserve(count);
        for(UINT i=0;i<count;++i){Descriptor d;if(unicode){FILEDESCRIPTORW f{};std::memcpy(&f,raw+offset+size_t(i)*stride,sizeof(f));auto end=std::find(std::begin(f.cFileName),std::end(f.cFileName),L'\0');if(end==std::end(f.cFileName))d.failure="Invalid virtual file name.";else d.name.assign(f.cFileName,end);d.flags=f.dwFlags;d.attributes=f.dwFileAttributes;d.size=(uint64_t(f.nFileSizeHigh)<<32)|f.nFileSizeLow;}
            else{FILEDESCRIPTORA f{};std::memcpy(&f,raw+offset+size_t(i)*stride,sizeof(f));auto end=std::find(std::begin(f.cFileName),std::end(f.cFileName),'\0');if(end==std::end(f.cFileName))d.failure="Invalid virtual file name.";else{int n=int(end-f.cFileName);int w=MultiByteToWideChar(CP_ACP,0,f.cFileName,n,nullptr,0);if(n&&w<=0)d.failure="Invalid virtual file name.";else if(w){d.name.resize(size_t(w));MultiByteToWideChar(CP_ACP,0,f.cFileName,n,d.name.data(),w);}}d.flags=f.dwFlags;d.attributes=f.dwFileAttributes;d.size=(uint64_t(f.nFileSizeHigh)<<32)|f.nFileSizeLow;}
            if(d.name.empty())d.name=L"Dropped image";for(auto& ch:d.name)if(ch<32||ch==L'/'||ch==L'\\'||ch==L':'||ch==L'*'||ch==L'?'||ch==L'"'||ch==L'<'||ch==L'>'||ch==L'|')ch=L'_';if((d.flags&FD_ATTRIBUTES)&&(d.attributes&FILE_ATTRIBUTE_DIRECTORY))d.failure="Virtual folders cannot be imported as images.";descriptors.push_back(std::move(d));}
        GlobalUnlock(unlock.h);unlock.h=nullptr;std::vector<VirtualDropFile> out;out.reserve(count);size_t total=0;for(UINT i=0;i<count;++i){auto& d=descriptors[i];VirtualDropFile item;item.name=std::move(d.name);item.failure=std::move(d.failure);if(item.failure.empty())try{size_t remaining=512ull*1024*1024-total;if((d.flags&FD_FILESIZE)&&d.size>remaining)throw std::runtime_error("Dropped image data is too large or invalid.");item.bytes=virtualContent(data,content,LONG(i),remaining);total+=item.bytes.size();}catch(const std::exception& e){item.failure=e.what();}out.push_back(std::move(item));}return out;
    }
    DWORD effect(POINT p,DWORD requested){return acceptable_&&(requested&DROPEFFECT_COPY)&&canDrop_(p)?DROPEFFECT_COPY:DROPEFFECT_NONE;}
public:
    OleDropTarget(std::function<bool(POINT)> canDrop,std::function<void(POINT,bool)> hover,std::function<bool(OleDropPayload&&)> deliver):canDrop_(std::move(canDrop)),hover_(std::move(hover)),deliver_(std::move(deliver)){}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{if(!out)return E_POINTER;*out=nullptr;if(id==IID_IUnknown||id==IID_IDropTarget){*out=static_cast<IDropTarget*>(this);AddRef();return S_OK;}return E_NOINTERFACE;}
    ULONG STDMETHODCALLTYPE AddRef()override{return ++refs_;}ULONG STDMETHODCALLTYPE Release()override{ULONG n=--refs_;if(!n)delete this;return n;}
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data,DWORD,POINTL pt,DWORD* result)override{if(!result)return E_POINTER;try{acceptable_=available(data,CF_HDROP)||(fileContent_&&((fileGroupW_&&available(data,CLIPFORMAT(fileGroupW_)))||(fileGroupA_&&available(data,CLIPFORMAT(fileGroupA_)))))||png_&&available(data,CLIPFORMAT(png_))||available(data,CF_DIBV5)||available(data,CF_DIB)||available(data,CF_BITMAP,TYMED_GDI);POINT p{pt.x,pt.y};*result=effect(p,*result);hover_(p,*result==DROPEFFECT_COPY);return S_OK;}catch(...){acceptable_=false;*result=DROPEFFECT_NONE;return E_FAIL;}}
    HRESULT STDMETHODCALLTYPE DragOver(DWORD,POINTL pt,DWORD* result)override{if(!result)return E_POINTER;try{POINT p{pt.x,pt.y};*result=effect(p,*result);hover_(p,*result==DROPEFFECT_COPY);return S_OK;}catch(...){*result=DROPEFFECT_NONE;return E_FAIL;}}
    HRESULT STDMETHODCALLTYPE DragLeave()override{acceptable_=false;try{hover_({},false);}catch(...){}return S_OK;}
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* data,DWORD keys,POINTL pt,DWORD* result)override{
        if(!result)return E_POINTER;POINT p{pt.x,pt.y};try{DWORD allowed=effect(p,*result);hover_({},false);acceptable_=false;if(!allowed){*result=DROPEFFECT_NONE;return S_OK;}
            OleDropPayload payload;payload.point=p;payload.shift=(keys&MK_SHIFT)!=0;
            try{if(available(data,CF_HDROP))payload.files=files(data);else if(fileContent_&&fileGroupW_&&available(data,CLIPFORMAT(fileGroupW_)))payload.virtualFiles=virtualFiles(data,CLIPFORMAT(fileGroupW_),CLIPFORMAT(fileContent_),true);else if(fileContent_&&fileGroupA_&&available(data,CLIPFORMAT(fileGroupA_)))payload.virtualFiles=virtualFiles(data,CLIPFORMAT(fileGroupA_),CLIPFORMAT(fileContent_),false);else{size_t total=0;auto take=[&](CLIPFORMAT format,std::vector<uint8_t>& out){if(!available(data,format))return;out=bytes(data,format,512ull*1024*1024-total);total+=out.size();};if(png_)take(CLIPFORMAT(png_),payload.image.png);take(CF_DIBV5,payload.image.dibV5);take(CF_DIB,payload.image.dib);if(payload.image.png.empty()&&payload.image.dibV5.empty()&&payload.image.dib.empty()&&available(data,CF_BITMAP,TYMED_GDI))payload.image.bitmap=bitmap(data);}}
            catch(const std::exception& e){payload.failure=e.what();}
            // A source may advertise both a virtual file and a ready image (for
            // example a shortcut plus PNG). Preserve the older image route as
            // a fallback, without replacing multi-file or protected formats.
            if(payload.failure.empty()&&payload.virtualFiles.size()==1){try{size_t used=payload.virtualFiles[0].bytes.size();size_t remaining=512ull*1024*1024-used;auto take=[&](CLIPFORMAT f,std::vector<uint8_t>& out){if(available(data,f)){out=bytes(data,f,remaining);remaining-=out.size();}};if(png_)take(CLIPFORMAT(png_),payload.image.png);take(CF_DIBV5,payload.image.dibV5);take(CF_DIB,payload.image.dib);if(payload.image.png.empty()&&payload.image.dibV5.empty()&&payload.image.dib.empty()&&available(data,CF_BITMAP,TYMED_GDI))payload.image.bitmap=bitmap(data);}catch(const std::exception&){}}
            *result=deliver_(std::move(payload))?DROPEFFECT_COPY:DROPEFFECT_NONE;return S_OK;
        }catch(...){acceptable_=false;*result=DROPEFFECT_NONE;return E_FAIL;}
    }
};
}
