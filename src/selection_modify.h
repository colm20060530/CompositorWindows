#pragma once
#include "selection_outline.h"
#include <d2d1.h>
#include <wincodec.h>
#include <wrl/client.h>
#pragma comment(lib,"d2d1.lib")
namespace comp {
// Selection.swift resizeSelection: round stroke band, union/subtraction,
// canvas intersection for Expand only. D2D replaces CoreGraphics path APIs.
inline PixelSelectionPtr resizePixelSelection(PixelSelectionPtr original,int delta,int width,int height,const std::atomic<bool>* cancel=nullptr){
    if(delta==0||std::abs(int64_t(delta))>500)throw std::runtime_error("Expand or Contract must be between 1 and 500 pixels.");
    checkSize(width,height);selectionModifyCanceled(cancel);if(!original||original->empty())return original;
    using Microsoft::WRL::ComPtr;
    auto hr=[](HRESULT value){if(FAILED(value))throw std::runtime_error("Could not modify the selection geometry.");};
    struct COMScope{HRESULT value=CoInitializeEx(nullptr,COINIT_MULTITHREADED);~COMScope(){if(SUCCEEDED(value))CoUninitialize();}} com;
    if(FAILED(com.value)&&com.value!=RPC_E_CHANGED_MODE)hr(com.value);
    ComPtr<ID2D1Factory> factory;hr(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
    ComPtr<ID2D1PathGeometry> path,band,result;ComPtr<ID2D1GeometrySink> sink;
    hr(factory->CreatePathGeometry(&path));hr(path->Open(&sink));sink->SetFillMode(D2D1_FILL_MODE_WINDING);
    auto contours=selectionOutlines(*original->mask,4,cancel);
    for(const auto& contour:contours){selectionModifyCanceled(cancel);auto point=[&](const OutlinePoint& p){return D2D1::Point2F(p.first/4.f+original->offsetX,p.second/4.f+original->offsetY);};
        sink->BeginFigure(point(contour.front()),D2D1_FIGURE_BEGIN_FILLED);for(size_t i=1;i<contour.size();++i)sink->AddLine(point(contour[i]));sink->EndFigure(D2D1_FIGURE_END_CLOSED);}
    hr(sink->Close());sink.Reset();contours.clear();
    ComPtr<ID2D1StrokeStyle> style;auto properties=D2D1::StrokeStyleProperties();properties.startCap=properties.endCap=properties.dashCap=D2D1_CAP_STYLE_ROUND;properties.lineJoin=D2D1_LINE_JOIN_ROUND;properties.miterLimit=10;hr(factory->CreateStrokeStyle(properties,nullptr,0,&style));
    hr(factory->CreatePathGeometry(&band));hr(band->Open(&sink));hr(path->Widen(float(std::abs(delta)*2),style.Get(),nullptr,.025f,sink.Get()));hr(sink->Close());sink.Reset();selectionModifyCanceled(cancel);
    hr(factory->CreatePathGeometry(&result));hr(result->Open(&sink));hr(path->CombineWithGeometry(band.Get(),delta>0?D2D1_COMBINE_MODE_UNION:D2D1_COMBINE_MODE_EXCLUDE,nullptr,.025f,sink.Get()));hr(sink->Close());sink.Reset();
    D2D1_RECT_F bounds{};hr(result->GetBounds(nullptr,&bounds));auto mask=std::make_shared<SelectionMask>();
    // Expand intersects the canvas; Contract preserves off-canvas geometry.
    int l=0,t=0,r=0,b=0;if(bounds.left<bounds.right&&bounds.top<bounds.bottom){l=int(std::floor(bounds.left));t=int(std::floor(bounds.top));r=int(std::ceil(bounds.right));b=int(std::ceil(bounds.bottom));}
    if(delta>0){l=std::max(0,l);t=std::max(0,t);r=std::min(width,r);b=std::min(height,b);}
    if(l<r&&t<b){
        if(uint64_t(r-l)*(b-t)>MaxPixels)throw std::runtime_error("Selection exceeds the preview memory budget.");
        ComPtr<IWICImagingFactory> wic;hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
        // A 64 document-pixel tile uses only 256x256 BGRA scratch pixels.
        ComPtr<IWICBitmap> bitmap;hr(wic->CreateBitmap(256,256,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bitmap));
        ComPtr<ID2D1RenderTarget> target;hr(factory->CreateWicBitmapRenderTarget(bitmap.Get(),D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96),&target));
        target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);ComPtr<ID2D1SolidColorBrush> brush;hr(target->CreateSolidColorBrush(D2D1::ColorF(1.f,1.f,1.f,1.f),&brush));
        for(int ty=SelectionMask::tileCoord(t);ty<=SelectionMask::tileCoord(b-1);++ty)for(int tx=SelectionMask::tileCoord(l);tx<=SelectionMask::tileCoord(r-1);++tx){
            selectionModifyCanceled(cancel);target->BeginDraw();target->SetTransform(D2D1::Matrix3x2F::Translation(float(-tx*64),float(-ty*64))*D2D1::Matrix3x2F::Scale(4,4));target->Clear(D2D1::ColorF(0,0.f));target->FillGeometry(result.Get(),brush.Get());hr(target->EndDraw());
            ComPtr<IWICBitmapLock> lock;WICRect area{0,0,256,256};hr(bitmap->Lock(&area,WICBitmapLockRead,&lock));UINT stride=0,size=0;BYTE* data=nullptr;hr(lock->GetStride(&stride));hr(lock->GetDataPointer(&size,&data));
            auto tile=std::make_shared<std::array<uint16_t,4096>>();for(int y=0;y<64;++y)for(int x=0;x<64;++x){int dx=tx*64+x,dy=ty*64+y;if(dx<l||dy<t||dx>=r||dy>=b)continue;uint16_t bits=0;
                for(int sy=0;sy<4;++sy)for(int sx=0;sx<4;++sx)if(data[size_t(y*4+sy)*stride+(x*4+sx)*4+3]>=128)bits|=uint16_t(1<<(sy*4+sx));(*tile)[size_t(y)*64+x]=bits;}
            lock.Reset();storeSelectionTile(*mask,tx,ty,std::move(tile));}
    }
    auto output=std::make_shared<PixelSelection>();output->mask=mask;output->feather=original->feather;return rebuildFeather(output,width,height,cancel);
}
}
