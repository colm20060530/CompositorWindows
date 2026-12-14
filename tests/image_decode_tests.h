#pragma once
#include "image_decode_fixtures.h"
static void imageDecodeTests(const fs::path& root){
    // WIC selects the decoder from image content. These PNG bytes only test
    // suffix routing, not HEIC decoding or availability of a system codec.
    Image suffixFixture(2,1);suffixFixture.at(0,0)=solid(20,80,160);suffixFixture.at(1,0)=solid(200,30,70,128);
    for(const auto* ext:{L".heic",L".HEIF"}){auto path=root/(std::wstring(L"codec-probe")+ext);savePNG(suffixFixture,path);auto decoded=loadImage(path);check(decodefixture::equal(decoded,suffixFixture),"HEIC and HEIF suffixes reach the content-based Windows image decoder");}
    auto corruptHEIC=root/L"corrupt.HEIC";{std::ofstream stream(corruptHEIC,std::ios::binary);stream<<"invalid image";}
    bool clearError=false;try{loadImage(corruptHEIC);}catch(const std::exception& e){clearError=std::string(e.what()).find("Cannot decode HEIC/HEIF")!=std::string::npos;}check(clearError,"failed HEIC decode reports image damage or missing system codecs clearly");
    std::array<wchar_t,32768> heicPath{};DWORD heicLength=GetEnvironmentVariableW(L"COMPOSITOR_HEIC_TEST",heicPath.data(),DWORD(heicPath.size()));
    if(heicLength>0&&heicLength<heicPath.size()){std::optional<Image> decoded;try{decoded=loadImage(fs::path(heicPath.data()));}catch(const std::exception& e){std::cout<<"HEIC codec probe unavailable: "<<e.what()<<"\n";}if(decoded){check(decoded->width>1&&decoded->height>1,"real HEIC decodes through installed Windows codec");std::cout<<"HEIC codec probe: decoded "<<decoded->width<<"x"<<decoded->height<<"\n";}}
    const auto markers=decodefixture::markers();
    for(auto container:{GUID_ContainerFormatTiff,GUID_ContainerFormatJpeg}){
        auto baseline=decodeImageBytes(decodefixture::encoded(markers,container,1));
        for(unsigned pose=1;pose<=8;++pose){
            auto bytes=decodefixture::encoded(markers,container,pose);auto expected=decodefixture::expected(baseline,pose);
            auto path=root/(L"方向-"+std::to_wstring(container==GUID_ContainerFormatTiff?0:1)+L"-"+std::to_wstring(pose)+L".image");writeImageBytesAtomic(bytes,path);
            auto file=loadImage(path),memory=decodeImageBytes(bytes);
            check(decodefixture::equal(file,expected),"JPEG TIFF EXIF eight poses have independently labelled pixel layout including mirrors");
            check(decodefixture::equal(memory,file),"file and memory decoders normalize EXIF identically independent of filename extension");
            check(file.width==(pose>=5?2:3)&&file.height==(pose>=5?3:2),"EXIF rotated source dimensions swap before creating canvas or fitting layer");
            Document d;d.id=newID();d.width=file.width;d.height=file.height;auto layer=importedImageLayer(std::make_shared<Image>(file),L"Oriented",d.width,d.height,ImportSize::Original);insertLayer(d,layer);auto package=root/(L"orientation-"+std::to_wstring(container==GUID_ContainerFormatTiff?0:1)+L"-"+std::to_wstring(pose)+L".comp");saveProject(d,package);auto reloaded=loadProject(package);
            check(decodefixture::equal(*reloaded.layers[0].image,file),"normalized photo project reopen does not apply EXIF twice or lose edge pixels");
        }
    }
    for(unsigned pose:{0u,9u})check(decodefixture::equal(decodeImageBytes(decodefixture::encoded(markers,GUID_ContainerFormatTiff,pose)),markers),"out-of-range orientation tags safely retain physical pixel layout");
    auto profile=decodefixture::linearProfile();Image colors(4,1);colors.pixels={solid(128,128,128),solid(64,128,192),solid(128,128,128,128),Pixel{}};
    auto toSRGB=[](int linear){double value=linear/255.;return int(std::lround(255*(value<=.0031308?12.92*value:1.055*std::pow(value,1/2.4)-.055)));};
    for(auto container:{GUID_ContainerFormatPng,GUID_ContainerFormatTiff}){
        auto bytes=decodefixture::encoded(colors,container,1,profile);auto path=root/(container==GUID_ContainerFormatPng?L"linear-profile.png":L"linear-profile.tif");writeImageBytesAtomic(bytes,path);auto result=loadImage(path);
        check(std::abs(result.at(0,0).r-toSRGB(128))<=2&&std::abs(result.at(0,0).g-toSRGB(128))<=2&&std::abs(result.at(0,0).b-toSRGB(128))<=2,"embedded linear ICC is transformed to expected nonlinear sRGB mid gray rather than ignored");
        auto color=result.at(1,0);check(std::abs(color.r-toSRGB(64))<=2&&std::abs(color.g-toSRGB(128))<=2&&std::abs(color.b-toSRGB(192))<=2,"embedded ICC converts colored channels against independent sRGB transfer reference");
        check(result.at(2,0).a==128&&std::abs(int(result.at(2,0).r)-94)<=2&&result.at(3,0).a==0&&result.at(3,0).r==0,"color management retains partial alpha and exact transparent premultiplication");
        check(decodefixture::equal(result,decodeImageBytes(bytes)),"embedded profile file and clipboard-memory decoding match every pixel");
        auto normalized=root/(container==GUID_ContainerFormatPng?L"normalized-png.png":L"normalized-tif.png");savePNG(result,normalized);check(decodefixture::equal(result,loadImage(normalized)),"normalized PNG reopen does not apply original color profile twice");
    }
    auto badBytes=decodefixture::encoded(colors,GUID_ContainerFormatTiff,1,profile);auto embedded=std::search(badBytes.begin(),badBytes.end(),profile.begin(),profile.end());check(embedded!=badBytes.end(),"negative ICC fixture contains actual embedded profile bytes");memcpy(&*(embedded+16),"BAD!",4);
    rejects([&]{decodeImageBytes(badBytes);},"unsupported embedded color profile is rejected rather than silently importing wrong colors");
    std::atomic<bool> stop{true};rejects([&]{loadImage(root/L"linear-profile.png",&stop);},"file decoder honors cancellation before pixel conversion");rejects([&]{decodeImageBytes(decodefixture::encoded(colors,GUID_ContainerFormatPng),&stop);},"memory decoder honors cancellation before pixel conversion");stop=false;
    Image bands(257,301);for(int y=0;y<301;++y)for(int x=0;x<257;++x)bands.at(x,y)=solid(uint8_t(x),uint8_t(y),uint8_t(x+y),uint8_t(10+(x+y)%246));auto bandBytes=decodefixture::encoded(bands,GUID_ContainerFormatPng,1,profile);
    check(decodefixture::equal(decodeImageBytes(bandBytes),decodeImageBytes(bandBytes,&stop)),"cancellable band decoding keeps exact ICC color and alpha across band boundaries");
    auto streamed=root/L"banded-export.png";savePNG(bands,streamed,144,&stop);auto reference=decodeImageBytes(encodePNG(bands));
    check(decodefixture::equal(loadImage(streamed),reference),"banded PNG export matches single-buffer PNG pixels and alpha across multiple bands");
    stop=true;auto canceledPath=root/L"canceled-export.png";rejects([&]{savePNG(bands,canceledPath,144,&stop);},"PNG export observes cancellation before creating output");check(!fs::exists(canceledPath),"pre-canceled PNG encoding leaves no file");stop=false;
    auto combined=decodefixture::encoded(markers,GUID_ContainerFormatTiff,6,profile);auto converted=decodeImageBytes(decodefixture::encoded(markers,GUID_ContainerFormatTiff,1,profile));check(decodefixture::equal(decodeImageBytes(combined),decodefixture::expected(converted,6)),"ICC conversion and EXIF orientation compose without changing channel identity");
    auto image=std::make_shared<Image>(decodeImageBytes(combined));auto fitted=importedImageLayer(image,L"fit",1,2,ImportSize::FitCanvas);check(fitted.width==1&&fitted.height==1.5&&fitted.image->width==2&&fitted.image->height==3,"import fit uses normalized portrait dimensions and keeps all decoded pixels");
}
