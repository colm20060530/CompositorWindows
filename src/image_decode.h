#pragma once
// ImageImporter.swift: oriented(forExifOrientation:), then sRGB RGBA8.
// WIC replaces ImageIO/Core Image. Orthogonal orientation never resamples.
namespace imageio {
inline unsigned orientation(IWICBitmapFrameDecode* frame){
    ComPtr<IWICMetadataQueryReader> metadata;if(FAILED(frame->GetMetadataQueryReader(&metadata)))return 1;
    for(auto query:{L"/app1/ifd/{ushort=274}",L"/ifd/{ushort=274}"}){
        PROPVARIANT value{};auto result=metadata->GetMetadataByName(query,&value);unsigned number=1;
        if(SUCCEEDED(result)){if(value.vt==VT_UI2)number=value.uiVal;else if(value.vt==VT_UI4)number=value.ulVal;}
        PropVariantClear(&value);if(SUCCEEDED(result))return number>=1&&number<=8?number:1;
    }return 1;
}
inline ComPtr<IWICColorContext> colorContext(IWICImagingFactory* factory,IWICBitmapFrameDecode* frame){
    auto fail=[] {throw std::runtime_error("Embedded color profile cannot be converted to sRGB.");};
    UINT count=0;auto result=frame->GetColorContexts(0,nullptr,&count);
    if(result==WINCODEC_ERR_UNSUPPORTEDOPERATION||result==E_NOTIMPL)return {};
    if(FAILED(result)||count>16)fail();if(!count)return {};
    std::vector<ComPtr<IWICColorContext>> contexts(count);std::vector<IWICColorContext*> raw(count);
    for(UINT i=0;i<count;++i){hr(factory->CreateColorContext(&contexts[i]));raw[i]=contexts[i].Get();}
    UINT actual=0;if(FAILED(frame->GetColorContexts(count,raw.data(),&actual))||actual>count)fail();
    ComPtr<IWICColorContext> exif;
    for(UINT i=0;i<actual;++i){WICColorContextType type;if(FAILED(contexts[i]->GetType(&type)))fail();
        if(type==WICColorContextProfile){UINT bytes=0;if(FAILED(contexts[i]->GetProfileBytes(0,nullptr,&bytes))||bytes<128||bytes>16*1024*1024)fail();return contexts[i];}
        if(type==WICColorContextExifColorSpace){UINT space=0;if(FAILED(contexts[i]->GetExifColorSpace(&space)))fail();if(space==2)exif=contexts[i];}
    }return exif; // Explicit sRGB or uncalibrated/missing metadata needs no conversion.
}
inline Image decode(IWICImagingFactory* factory,IWICBitmapDecoder* decoder,const std::atomic<bool>* cancel=nullptr,uint64_t remainingPixels=MaxSourcePixels){
    auto checkpoint=[&]{if(cancel&&cancel->load())throw std::runtime_error("Image decoding canceled.");};checkpoint();
    ComPtr<IWICBitmapFrameDecode> frame;hr(decoder->GetFrame(0,&frame));UINT w=0,h=0;hr(frame->GetSize(&w,&h));checkSize(int(w),int(h));if(uint64_t(w)*h>remainingPixels)throw std::runtime_error("Source images exceed this computer's document pixel budget.");
    const unsigned pose=orientation(frame.Get());auto profile=colorContext(factory,frame.Get());checkpoint();
    ComPtr<IWICBitmapSource> source=frame;
    if(profile){
        ComPtr<IWICColorContext> destination;hr(factory->CreateColorContext(&destination));hr(destination->InitializeFromExifColorSpace(1));
        WICPixelFormatGUID format;hr(source->GetPixelFormat(&format));
        if(format==GUID_WICPixelFormat1bppIndexed||format==GUID_WICPixelFormat2bppIndexed||format==GUID_WICPixelFormat4bppIndexed||format==GUID_WICPixelFormat8bppIndexed){
            ComPtr<IWICFormatConverter> palette;hr(factory->CreateFormatConverter(&palette));hr(palette->Initialize(source.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));source=palette;
        }
        ComPtr<IWICColorTransform> transform;hr(factory->CreateColorTransformer(&transform));
        if(FAILED(transform->Initialize(source.Get(),profile.Get(),destination.Get(),GUID_WICPixelFormat32bppBGRA)))throw std::runtime_error("Embedded color profile cannot be converted to sRGB.");source=transform;
    }
    auto turn=[&](WICBitmapTransformOptions option){ComPtr<IWICBitmapFlipRotator> rotator;hr(factory->CreateBitmapFlipRotator(&rotator));hr(rotator->Initialize(source.Get(),option));source=rotator;};
    switch(pose){case 2:turn(WICBitmapTransformFlipHorizontal);break;case 3:turn(WICBitmapTransformRotate180);break;case 4:turn(WICBitmapTransformFlipVertical);break;
        case 5:turn(WICBitmapTransformRotate90);turn(WICBitmapTransformFlipHorizontal);break;case 6:turn(WICBitmapTransformRotate90);break;
        case 7:turn(WICBitmapTransformRotate90);turn(WICBitmapTransformFlipVertical);break;case 8:turn(WICBitmapTransformRotate270);break;default:break;}
    hr(source->GetSize(&w,&h));checkSize(int(w),int(h));
    ComPtr<IWICFormatConverter> converter;hr(factory->CreateFormatConverter(&converter));hr(converter->Initialize(source.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
    Image image{int(w),int(h)};const UINT band=cancel?128:h;
    for(UINT top=0;top<h;top+=band){
        checkpoint();UINT rows=std::min(band,h-top);WICRect area{0,int(top),int(w),int(rows)};auto first=image.pixels.data()+size_t(top)*w;
        auto result=converter->CopyPixels(&area,w*4,rows*w*4,reinterpret_cast<BYTE*>(first));
        if(FAILED(result)&&profile)throw std::runtime_error("Embedded color profile cannot be converted to sRGB.");hr(result);
        premultiplyDecodedPixels(first,size_t(rows)*w);
    }checkpoint();
    return image;
}
}
