#include "psd_crop_fixture.h"

static void psdEditableCropTests(){
    using namespace psdFixture;
    auto decode=[](const Bytes& bytes,uint64_t remaining){
        return decodePSDWithConversions(bytes.data(),bytes.size(),remaining);
    };
    for(bool large:{false,true}){
        for(bool text:{true,false}){
            Spec layer;
            layer.name=text?L"文字缓存":L"矢量缓存";
            layer.x=-2;layer.y=1;layer.w=6;layer.h=3;layer.gradient=true;layer.a=128;
            layer.mask=true;layer.mx=1;layer.my=1;layer.mw=3;layer.mh=1;layer.maskFlags=1;layer.maskValue=70;
            layer.extras=text?std::vector<std::pair<std::string,Bytes>>{{"TySh",tySh()}}:vectorShape().extras;
            const auto expected=text?PSDConversionKind::CroppedTextPixels:PSDConversionKind::CroppedVectorPixels;
            for(int mode:{0,1,2,3}){
                layer.rle=mode==1;
                layer.zip=mode>=2?mode:0;
                auto bytes=make({layer},large,4,4);
                auto result=decode(bytes,24);
                const auto& out=result.document.layers.front();
                const auto& notes=result.conversions;
                check(notes.size()==2&&notes[0].kind==PSDConversionKind::CropToCanvas&&notes[1].kind==expected&&
                    notes[1].layerID==out.id&&notes[1].layerName==layer.name,
                    "editable PSD objects require explicit crop and pixel-conversion review");
                check(out.x==0&&out.y==1&&out.image&&out.image->width==4&&out.image->height==3&&!out.text&&!out.shape,
                    "cropped Photoshop cache stays aligned and cannot regenerate discarded pixels");
                Pixel pixel=solid(uint8_t(layer.r+3+2*13),layer.g,layer.b,layer.a);
                check(!std::memcmp(&out.image->at(1,2),&pixel,sizeof(Pixel))&&out.mask&&
                    out.mask->at(1,1)==70&&out.mask->at(2,1)==255&&!out.maskLinked,
                    "cropped premultiplied cache and unlinked user mask keep document coordinates under all compressions");
                rejects([&]{decodePSD(bytes.data(),bytes.size(),24);},"strict PSD reader requires confirmation for editable layer cache conversion");
                rejects([&]{decode(bytes,23);},"cropped object and its user mask must both fit the budget");
            }
            layer.zip=0;
            layer.x=30;layer.mx=-31;
            auto outside=decode(make({layer},large,4,4),16);
            const auto& empty=outside.document.layers.front();
            check(!empty.image&&!empty.shape&&!empty.text&&empty.mask&&empty.mask->at(1,2)==70&&
                outside.conversions.size()==2,"off-canvas object retains its empty layer and surviving mask");
            layer.omitBlue=true;
            rejects([&]{decode(make({layer},large,4,4),16);},"outside editable layer still requires complete RGB cache channels");

            layer.omitBlue=false;layer.x=1;layer.y=1;layer.w=4;layer.h=3;
            layer.mx=-29997;layer.my=1;layer.mw=30001;layer.mh=1;layer.rle=true;
            if(!text)layer.extras={{"vogk",vectorOrigin(1,{1,1,5,4})},{"SoCo",vectorColor()}};
            auto maskOnly=decode(make({layer},large,8,6),MaxSourcePixels);
            check((text?bool(maskOnly.document.layers.front().text):bool(maskOnly.document.layers.front().shape))&&
                maskOnly.conversions.size()==1&&maskOnly.conversions[0].kind==PSDConversionKind::CropToCanvas,
                "cropping only a user mask keeps supported text and vector layer types editable");
        }
        Spec derived;
        derived.x=-2;derived.w=6;derived.h=3;derived.mask=true;derived.maskFlags=8;derived.mx=0;derived.my=0;
        derived.extras=vectorShape().extras;
        const auto result=decode(make({derived},large,4,4),24);
        check(result.document.layers.front().image&&!result.document.layers.front().mask,
            "vector-rendered mask already present in saved pixels is not applied a second time");
        for(bool text:{true,false}){
            Spec replace;
            replace.extras=text?std::vector<std::pair<std::string,Bytes>>{{"TySh",tySh()}}:vectorShape().extras;
            auto bytes=make({replace},large,200,200);
            const auto baseline=decode(bytes,MaxSourcePixels);
            const auto exact=baseline.document.layers.front().image->pixels.size();
            const auto fitted=decode(bytes,exact);
            check(fitted.document.layers.front().image->pixels.size()==exact,
                "editable replacement charges its retained image once without double counting the discarded cache");
        }
    }
}
