#include "../src/core.h"
#include "../src/io.h"
#include "../src/localization.h"
#include "../vendor/json.hpp"
#include <windows.h>
#include <objbase.h>
#include <iostream>
#include <fstream>
#include <chrono>
extern "C" {
#include "../vendor/BrushPixels.h"
}
namespace fs=std::filesystem;
using namespace comp;
int passed=0;
void check(bool v,const char* name){if(!v)throw std::runtime_error(std::string("FAIL: ")+name);++passed;std::cout<<"PASS "<<name<<"\n";}
template<class F>void rejects(F f,const char* name){bool rejected=false;try{f();}catch(const std::exception&){rejected=true;}check(rejected,name);}
bool closeTo(int a,int b,int tolerance=1){return std::abs(a-b)<=tolerance;}
Layer layer(int w,int h,Pixel p){Layer l;l.id=newID();l.name=L"Test layer";l.width=w;l.height=h;l.image=std::make_shared<Image>(w,h);std::fill(l.image->pixels.begin(),l.image->pixels.end(),p);return l;}
#include "groups_tests.h"
#include "masks_tests.h"
#include "mask_placement_tests.h"
#include "render_cache_tests.h"
#include "clipping_tests.h"
#include "merge_tests.h"
#include "selection_tests.h"
#include "batch_tests.h"
#include "drop_tests.h"
#include "../src/shortcuts.h"
#include "next_batch_tests.h"
#include "appearance_input_tests.h"
#include "color_palette_tests.h"
#include "color_workflow_tests.h"
#include "brush_input_tests.h"
#include "brush_tip_tests.h"
#include "brush_controls_tests.h"
#include "canvas_ops_tests.h"
#include "image_ops_tests.h"
#include "crop_ops_tests.h"
#include "crop_window_tests.h"
#include "pixel_selection_tests.h"
#include "lasso_tests.h"
#include "color_selection_tests.h"
#include "selection_mask_tests.h"
#include "mask_view_copy_tests.h"
#include "selection_modify_tests.h"
#include "clipboard_tests.h"
#include "pixel_move_tests.h"
#include "transform_handles_tests.h"
#include "floating_transform_tests.h"
#include "floating_preview_tests.h"
#include "extended_transform_tests.h"
#include "distort_tests.h"
#include "floating_distort_tests.h"
#include "drag_quality_tests.h"
#include "duplicate_drag_tests.h"
#include "move_auto_select_tests.h"
#include "transform_snap_tests.h"
#include "guides_tests.h"
#include "grid_ops_tests.h"
#include "selection_snap_tests.h"
#include "levels_tests.h"
#include "curves_tests.h"
#include "hue_tests.h"
#include "tonal_tests.h"
#include "camera_raw_tests.h"
#include "camera_raw_scope_tests.h"
#include "camera_raw_effects_tests.h"
#include "camera_raw_color_tests.h"
#include "camera_raw_curve_mixer_tests.h"
#include "camera_raw_detail_tests.h"
#include "camera_raw_optics_tests.h"
#include "camera_raw_geometry_tests.h"
#include "camera_raw_fast_tests.h"
#include "texture_tests.h"
#include "finishing_tests.h"
#include "spatial_tests.h"
#include "dither_tests.h"
#include "bloom_jpeg_tests.h"
#include "import_size_tests.h"
#include "image_decode_tests.h"
#include "new_canvas_tests.h"
#include "text_tests.h"
#include "svg_tests.h"
#include "svg_image_tests.h"
#include "subject_tests.h"
#include "psd_tests.h"
#include "psd_adjustment_tests.h"
#include "psd_zip_tests.h"
#include "psd_conversion_tests.h"
#include "psd_aux_channels_tests.h"
#include "psd_text_tests.h"
#include "psd_vector_tests.h"
#include "psd_fallback_tests.h"
#include "psd_editable_crop_tests.h"
#include "gradient_tests.h"
#include "selection_fill_tests.h"
#include "brush_canvas_tests.h"
#include "clone_tests.h"
#include "retouch_tests.h"
#include "shape_tests.h"
#include "mask_transfer_tests.h"
#include "workspace_tests.h"
#include "navigation_tests.h"
#include "picker_workflow_tests.h"
#include "inspector_tests.h"
#include "sampling_tests.h"
#include "mask_canvas_tests.h"
#include "content_fill_tests.h"
#include "adjustment_tests.h"
#include "mac_project_tests.h"
#include "adjustment_tonal_tests.h"
#include "adjustment_spatial_tests.h"
#include "effects_tests.h"
#include "effect_list_tests.h"
#include "interactive_preview_tests.h"
#include "marquee_autoscroll_tests.h"
#include "layer_name_tests.h"
#include "recent_projects_tests.h"
#include "project_workspace_tests.h"
#include "project_write_tests.h"
#include "project_external_tests.h"
#include "canvas_thumbnail_tests.h"
#include "document_limits_tests.h"
#include "history_accounting_tests.h"
int wmain(int argc,wchar_t** argv){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    try{
        if(argc!=2&&!(argc==3&&(std::wstring(argv[2])==L"--image-decode-only"||std::wstring(argv[2])==L"--svg-only"||std::wstring(argv[2])==L"--subject-only")))throw std::runtime_error("Provide test output directory.");fs::path root=fs::absolute(argv[1]);if(fs::exists(root))throw std::runtime_error("Test output directory already exists; use a fresh directory.");fs::create_directories(root);
        if(argc==3){if(std::wstring(argv[2])==L"--subject-only")subjectTests(root);else if(std::wstring(argv[2])==L"--svg-only"){svgTests(root);svgImageTests(root);}else imageDecodeTests(root);std::cout<<"TOTAL "<<passed<<" focused checks passed\n";CoUninitialize();return 0;}
        documentLimitsTests(root);historyAccountingTests();subjectTests(root);psdTests(root);psdZipTests(root);psdAdjustmentTests(root);psdConversionTests(root);psdAuxChannelsTests(root);psdTextTests(root);psdVectorTests(root);psdFallbackTests(root);psdEditableCropTests();svgTests(root);svgImageTests(root);textTests(root);imageDecodeTests(root);newCanvasTests(root);importSizeTests(root);effectsTests(root);effectListTests(root);interactivePreviewTests();marqueeAutoscrollTests();layerNameTests(root);recentProjectsTests(root);projectWorkspaceTests(root);projectWriteTests(root);projectExternalTests(root);
        canvasThumbnailTests();selectionFillTests(root);brushCanvasTests(root);clipboardTests(root);
        pixelMoveTests(root);
        transformHandleTests(root);floatingTransformTests(root);floatingPreviewTests();
        extendedTransformTests(root);distortTests(root);floatingDistortTests(root);dragQualityTests();
        duplicateDragTests(root);
        moveAutoSelectTests();
        transformSnapTests();
        guidesTests(root);
        gridOpsTests();
        selectionSnapTests();
        levelsTests(root);curvesTests(root);hueTests(root);tonalTests(root);cameraRawTests(root);cameraRawScopeTests();cameraRawEffectsTests(root);cameraRawColorTests(root);cameraRawCurveMixerTests(root);cameraRawDetailTests(root);cameraRawOpticsTests(root);cameraRawGeometryTests(root);cameraRawFastTests();textureTests(root);finishingTests(root);spatialTests(root);ditherTests(root);bloomJPEGTests(root);gradientTests(root);cloneTests(root);retouchTests(root);shapeTests(root);
        samplingTests(root);maskCanvasTests(root);contentFillTests(root);adjustmentTests(root);macProjectTests(root);adjustmentTonalTests(root);adjustmentSpatialTests(root);inspectorTests();pickerWorkflowTests();navigationTests(root);workspaceTests(root);maskTransferTests(root);maskViewCopyTests(root);
        selectionModifyTests(root);
        maskTests(root);
        placementTests(root);
        renderCacheTests();
        clippingTests(root);
        mergeTests(root);
        selectionTests(root);
        batchTests(root);
        dropTests(root);
        nextBatchTests(root);
        appearanceInputTests(root);
        colorPaletteTests(root);
        colorWorkflowTests(root);
        brushInputTests();
        brushTipTests(root);
        brushControlsTests();
        canvasOpsTests(root);
        imageOpsTests(root);cropOpsTests(root);cropWindowTests(root);pixelSelectionTests(root);lassoTests(root);colorSelectionTests(root);selectionMaskTests(root);
        check(validTranslations(),"translation catalog has unique keys and nonempty translations");
        setLanguage(Language::SimplifiedChinese);check(std::wstring(tr(L"Open"))==L"打开","Chinese toolbar translation");
        check(std::wstring(tr(L"Normal"))==L"正常"&&std::string(BlendNames[0])=="Normal","localized blend names do not alter project identifiers");
        check(translatedError("Invalid layer transform or opacity.").find(L"图层")!=std::wstring::npos,"known validation errors are localized");
        check(translatedError("Unsupported blend mode: Soft Light").find(L"不支持")!=std::wstring::npos,"dynamic error reason is localized");
        check(translatedError("[json.exception.parse_error] test").find(L"工程清单")!=std::wstring::npos,"JSON diagnostic includes readable Chinese reason");
        check(std::wstring(tr(L"Unregistered text"))==L"Unregistered text","unknown translation falls back without losing text");
        setLanguage(Language::English);check(std::wstring(tr(L"Open"))==L"Open","English language restores source text");
        auto preferences=root/L"中文设置.language";check(saveLanguage(preferences,Language::SimplifiedChinese)&&loadLanguage(preferences,Language::English)==Language::SimplifiedChinese,"language preference survives disk reload");
        check(saveLanguage(preferences,Language::English)&&loadLanguage(preferences,Language::SimplifiedChinese)==Language::English,"language preference can be changed and reloaded");
        {std::ofstream out(preferences);out<<"unsupported-language\n";}check(loadLanguage(preferences,Language::SimplifiedChinese)==Language::SimplifiedChinese,"invalid preference falls back safely");
        check(loadLanguage(root/L"missing",Language::English)==Language::English,"missing preference uses supplied system default");
        check(!saveLanguage(root/L"missing-folder"/L"settings",Language::English),"unwritable settings reports failure without changing documents");
        Language parsed=Language::English;check(parseLanguage("zh-CN",parsed)&&parsed==Language::SimplifiedChinese&&!parseLanguage("fr",parsed),"language codes reject unsupported values");
        auto transparent=Pixel{};auto red=solid(255,0,0);auto blue=solid(0,0,255);
        check(over(blue,transparent,1,Blend::Normal).b==255,"transparent source preserves background");
        auto p=over(blue,red,.5,Blend::Normal);check(closeTo(p.r,128)&&closeTo(p.b,128)&&p.a==255,"50 percent source-over on opaque background");
        p=over(transparent,solid(255,0,0,128),1,Blend::Multiply);check(p.r==128&&p.a==128,"blend on transparency preserves source color");
        p=over(solid(128,128,128),solid(128,128,128),1,Blend::Multiply);check(closeTo(p.r,64),"multiply reference value");
        p=over(solid(128,128,128),solid(128,128,128),1,Blend::Screen);check(closeTo(p.r,192),"screen reference value");
        p=over(solid(102,102,102),solid(204,204,204),1,Blend::Dodge);check(p.r==255,"upstream documented sRGB dodge reference");
        p=over(solid(102,102,102),solid(204,204,204),1,Blend::Burn);check(closeTo(p.r,64),"upstream documented sRGB burn reference");
        p=over(solid(255,255,255),solid(0,0,0),1,Blend::Difference);check(p.r==255,"difference reference value");
        const int blendExpected[BlendCount]={192,64,48,1,1,192,208,255,255,96,96,161,129,193,129,255,128,160,0,85,64,64,64,192};bool allModes=true;
        for(int m=0;m<BlendCount;++m){p=over(solid(64,64,64),solid(192,192,192),1,Blend(m));allModes&=closeTo(p.r,blendExpected[m]);}check(allModes,"all 24 modes match independently calculated opaque reference values");
        bool invariant=true;for(int m=0;m<BlendCount;++m)for(int a=0;a<=255;a+=17){p=over(solid(41,83,153,128),solid(192,64,32,uint8_t(a)),.37,Blend(m));invariant&=p.r<=p.a&&p.g<=p.a&&p.b<=p.a;}check(invariant,"premultiplied blend invariant across 384 alpha/mode combinations");
        Document d;d.id=newID();d.width=8;d.height=6;d.layers.push_back(layer(8,6,blue));d.layers.push_back(layer(2,2,red));d.layers[1].x=2;d.layers[1].y=1;d.active=1;
        // Numerical fixtures translated from upstream LayerAppearanceTests.swift.
        const Blend upstreamModes[]={Blend::Normal,Blend::Multiply,Blend::Screen,Blend::Overlay,Blend::Darken,Blend::Lighten,Blend::Difference,Blend::Dodge,Blend::Burn};
        const double upstreamExpected[]={.8,.32,.88,.64,.4,.8,.4,1,.25};bool sourceFixtures=true;
        for(int i=0;i<9;++i){auto q=over(solid(102,102,102),solid(204,204,204),1,upstreamModes[i]);sourceFixtures&=std::abs(q.r/255.-upstreamExpected[i])<.02&&q.a==255;}
        check(sourceFixtures,"upstream LayerAppearanceTests nine known-pixel fixtures");
        p=over(solid(51,51,51),solid(204,204,204),1,Blend::SoftLight);check(closeTo(p.r,89),"W3C soft-light cubic branch reference (0.2,0.8 -> 0.3488)");
        p=over(blue,red,1,Blend::Hue);check(closeTo(p.r,94)&&p.g==0&&p.b==0,"nonseparable hue retains blue backdrop luminosity with red source hue");
        p=over(blue,red,1,Blend::Saturation);check(p.b==255&&p.r==0&&p.g==0,"nonseparable saturation retains backdrop hue");
        p=over(blue,red,1,Blend::Color);check(closeTo(p.r,94)&&p.b==0&&p.g==0,"nonseparable color clips gamut while retaining backdrop luminosity");
        p=over(blue,red,1,Blend::Luminosity);check(closeTo(p.r,54)&&closeTo(p.g,54)&&p.b==255,"nonseparable luminosity clips gamut using weighted RGB");
        bool edges=true;for(int m=0;m<BlendCount;++m)for(auto c:{Pixel{},solid(0,0,0),solid(255,255,255),solid(255,0,0,128)}){
            auto q=over(c,Pixel{},1,Blend(m));edges&=memcmp(&q,&c,4)==0;q=over(Pixel{},c,1,Blend(m));edges&=memcmp(&q,&c,4)==0;
        }check(edges,"all modes handle transparent foreground and background exactly");
        check(over(solid(0,0,0),solid(0,0,0),1,Blend::Divide).r==0&&over(red,solid(0,0,0),1,Blend::Divide).r==255,"division zero boundary values");
        Document invalid=d;invalid.layers[0].blend=Blend::Count;rejects([&]{validate(invalid);},"reject invalid blend enum before serialization");
        bool roundtripModes=true;for(int i=0;i<BlendCount;++i){Document fixture=d;fixture.layers[1].blend=Blend(i);auto target=root/(L"blend-"+std::to_wstring(i)+L".comp");saveProject(fixture,target);auto reopened=loadProject(target);auto a=composite(fixture),b=composite(reopened);roundtripModes&=reopened.layers[1].blend==Blend(i)&&memcmp(a.pixels.data(),b.pixels.data(),a.pixels.size()*4)==0;}
        check(roundtripModes,"24 named blend modes retain pixels through project save and reopen");
        groupTests(root);
        auto longFolder=root;while(longFolder.wstring().size()<280)longFolder/=L"long-path-regression";
        fs::create_directories(fs::path(L"\\\\?\\"+longFolder.wstring()));
        auto longPackage=longFolder/L"long.comp";saveProject(d,longPackage);auto longRead=loadProject(longPackage);
        saveProject(longRead,longPackage);auto longImage=longFolder/L"export.png";savePNG(*d.layers[0].image,longImage);
        check(longRead.layers.size()==d.layers.size()&&loadImage(longImage).at(0,0).b==255,"project save overwrite reopen and PNG export work beyond MAX_PATH");
        auto result=composite(d);check(result.at(2,1).r==255&&result.at(0,0).b==255,"layer order and translation");
        d.layers[1].visible=false;result=composite(d);check(result.at(2,1).b==255,"hidden layer excluded");d.layers[1].visible=true;
        d.layers[1].image->at(0,0)=solid(0,255,0);d.layers[1].flipX=true;result=composite(d);check(result.at(3,1).g==255,"horizontal flip maps image pixels");d.layers[1].flipX=false;
        d.layers[1].rotation=90;result=composite(d);check(result.at(3,1).g==255,"clockwise rotation around center");d.layers[1].rotation=0;
        d.layers[1].x=1000000;result=composite(d);check(result.at(0,0).b==255,"fully off-canvas layer is safely clipped");d.layers[1].x=2;
        History history;history.push(d);makeEditable(d.layers[1]);d.layers[1].image->at(0,0)=red;check(history.undo(d)&&d.layers[1].image->at(0,0).g==255,"undo retains copy-on-write pixels");check(history.redo(d)&&d.layers[1].image->at(0,0).r==255,"redo restores changed pixels");
        history.undo(d);history.push(d);check(!history.canRedo(),"new edit clears redo branch");
        auto paint=layer(10,10,transparent);stroke(paint,2,5,7,5,1,red,false);check(paint.image->at(4,5).r>0&&paint.image->at(0,0).a==0,"continuous brush coverage");stroke(paint,2,5,7,5,2,red,true);check(paint.image->at(4,5).a==0,"eraser removes alpha");
        auto tiny=layer(2,2,transparent);tiny.width=.01;tiny.height=.01;tiny.x=1000000;stroke(tiny,-1000000,-1000000,-999999,-999999,1,red,false);check(tiny.image->at(0,0).a==0,"brush outside a tiny distant layer is safely bounded");
        bool regionExact=true,opacityExact=true,copyOnce=true;
        for(int mode=0;mode<BlendCount;++mode)for(int transform=0;transform<5;++transform){
            Document q;q.width=96;q.height=80;q.active=1;
            q.layers={layer(96,80,solid(36,94,157,197)),layer(48,40,solid(180,120,40,160)),layer(96,80,solid(81,20,96,37))};
            auto& target=q.layers[1];target.x=12.25;target.y=8.75;target.width=64;target.height=56;target.rotation=transform*37.;target.flipX=(transform&1)!=0;target.flipY=(transform&2)!=0;target.sampling=transform==4?LayerSampling::Nearest:LayerSampling::Smooth;target.opacity=.63;target.blend=Blend(mode);q.layers[2].blend=Blend::Screen;
            Document original=q;auto incremental=composite(q);const Image* editable=nullptr;
            for(int step=0;step<12;++step){
                auto dirty=stroke(target,14+step*4,24+step*2,18+step*4,26+step*2,5,red,step>=6);
                if(!editable)editable=target.image.get();else copyOnce&=editable==target.image.get();
                compositeRegion(q,incremental,canvasRegion(target,dirty,q.width,q.height));auto full=composite(q);
                regionExact&=memcmp(full.pixels.data(),incremental.pixels.data(),full.pixels.size()*4)==0;
            }
            copyOnce&=original.layers[1].image.get()!=target.image.get()&&original.layers[1].image->at(0,0).a==160;
        }
        check(regionExact,"1440 brush/eraser regions equal full composite with rotation, scaling, flips and all blend modes");
        check(copyOnce,"continuous stroke detaches pixels once and preserves undo snapshot");
        for(int opacity=0;opacity<=100;++opacity){
            Document q;q.width=256;q.height=1;q.layers={layer(256,1,solid(51,123,211,173)),layer(256,1,transparent)};q.layers[1].opacity=opacity/100.;
            for(int a=0;a<256;++a)q.layers[1].image->at(a,0)=solid(239,97,21,uint8_t(a));auto fast=composite(q);
            for(int a=0;a<256;++a){auto reference=over(q.layers[0].image->at(a,0),q.layers[1].image->at(a,0),opacity/100.,Blend::Normal);opacityExact&=memcmp(&reference,&fast.at(a,0),4)==0;}
        }
        check(opacityExact,"opacity lookup matches reference for 25856 alpha/opacity combinations");
        Document protectedPhoto;protectedPhoto.width=32;protectedPhoto.height=32;protectedPhoto.layers={layer(32,32,blue),layer(32,32,transparent)};
        stroke(protectedPhoto.layers[1],8,16,24,16,3,red,false);stroke(protectedPhoto.layers[1],8,16,24,16,5,red,true);
        auto erased=composite(protectedPhoto);check(erased.at(16,16).b==255&&protectedPhoto.layers[0].image->at(16,16).b==255,"erasing separate paint layer reveals and preserves original photo");
        Image partial(32,32);std::fill(partial.pixels.begin(),partial.pixels.end(),red);compositeRegion(protectedPhoto,partial,{-20,-20,2,2});
        check(partial.at(0,0).b==255&&partial.at(2,2).r==255,"dirty region clips canvas and does not overwrite surrounding pixels");
        rejects([&]{Image wrong(1,1);compositeRegion(protectedPhoto,wrong,{0,0,1,1});},"reject mismatched partial composite target");
        auto semi=layer(1,1,solid(64,128,192,128));adjust(semi,0,true);p=semi.image->at(0,0);check(p.a==128&&closeTo(p.r,96)&&closeTo(p.g,64)&&closeTo(p.b,32),"upstream levels algorithm inverts premultiplied channels");
        size_t bounds[4];brush_alpha_bounds(reinterpret_cast<uint8_t*>(paint.image->pixels.data()),10,10,40,bounds);check(bounds[2]==0,"upstream alpha bounds on erased image");
        d.layers[1].name=L"中文图层 — α";d.layers[1].opacity=.75;d.layers[1].blend=Blend::Multiply;d.resolution=144;
        fs::path package=root/L"roundtrip.comp";saveProject(d,package);auto loaded=loadProject(package);check(loaded.layers.size()==2&&loaded.layers[1].name==d.layers[1].name,"Unicode project roundtrip");check(loaded.layers[1].opacity==.75&&loaded.layers[1].blend==Blend::Multiply&&loaded.resolution==144,"appearance and resolution roundtrip");
        auto expected=composite(d),actual=composite(loaded);check(memcmp(expected.pixels.data(),actual.pixels.data(),expected.pixels.size()*4)==0,"save reopen composite pixel identity");
        saveProject(loaded,package);bool backup=false;for(auto& e:fs::directory_iterator(root))if(e.path().filename().wstring().find(L".backup-")!=std::wstring::npos)backup=true;check(backup,"overwrite retains intact recovery package");
        Image alpha(2,1);alpha.at(0,0)=solid(31,131,223,100);alpha.at(1,0)=Pixel{};savePNG(alpha,root/L"alpha.png");auto alpha2=loadImage(root/L"alpha.png");check(alpha2.at(0,0).a==100&&closeTo(alpha2.at(0,0).b,alpha.at(0,0).b)&&alpha2.at(1,0).a==0,"WIC PNG alpha roundtrip");
        nlohmann::json j;{std::ifstream in(package/L"manifest.json");in>>j;}auto original=j;
        auto write=[&](const nlohmann::json& value){std::ofstream out(package/L"manifest.json");out<<value.dump(2);};
        j["layers"][0]["maskFile"]=j["layers"][0]["id"].get<std::string>()+".mask.png";write(j);rejects([&]{loadProject(package);},"reject mask in version three without changing live document");
        j=original;j["layers"][0]["imageFile"]="../../outside.png";write(j);rejects([&]{loadProject(package);},"reject path traversal in project asset");
        j=original;j["layers"][1]["id"]=j["layers"][0]["id"];write(j);rejects([&]{loadProject(package);},"reject duplicate layer IDs");
        j=original;j["version"]=16;write(j);rejects([&]{loadProject(package);},"reject future format version");
        j=original;j["layers"][0]["transform"]["size"]={0,2};write(j);rejects([&]{loadProject(package);},"reject zero transform extent");
        j=original;j["width"]=200000;write(j);rejects([&]{loadProject(package);},"reject oversized canvas before allocation");
        j=original;j["width"]=8.5;write(j);rejects([&]{loadProject(package);},"reject fractional canvas dimensions");
        j=original;j["width"]=4294967304ull;write(j);rejects([&]{loadProject(package);},"reject canvas dimension integer wraparound");
        j=original;j["layers"][0]["blendMode"]="Unsupported Test Mode";write(j);rejects([&]{loadProject(package);},"reject unsupported blend without silent substitution");
        rejects([&]{saveProject(d,package);},"refuse overwriting unsupported project");write(original);
        Document perf;perf.id=newID();perf.width=1280;perf.height=800;for(int i=0;i<4;++i)perf.layers.push_back(layer(1280,800,solid(uint8_t(i*40),uint8_t(180-i*20),200,160)));
        auto start=std::chrono::steady_clock::now();auto rendered=composite(perf);auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count();check(rendered.pixels.size()==1024000,"four-layer render completes");std::cout<<"BENCHMARK 1280x800 / 4 full-frame layers: "<<ms<<" ms\n";
        std::cout<<"TOTAL "<<passed<<" checks passed\n";CoUninitialize();return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<"\n";CoUninitialize();return 1;}
}
