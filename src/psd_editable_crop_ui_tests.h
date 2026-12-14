#include "../tests/psd_crop_fixture.h"

template<class Check> static void smokePSDEditableCrop(Check& check,std::ofstream& log){
    using namespace psdFixture;
    const auto root=app.smokePath.parent_path();
    const auto psd=root/L"psd-text-vector-crop-demo.psd";
    const auto psb=root/L"psb-text-vector-crop-demo.psb";
    const auto source=make(oversizedEditableDemo(),false,512,320);
    write(psd,source);
    write(psb,make(oversizedEditableDemo(),true,512,320));
    workspacePark();
    auto originalTabs=std::move(projectTabs);
    const auto originalActive=workspaceActive;
    projectTabs.clear();
    ProjectTab first;
    first.parked=std::make_unique<EditorSessionState>();
    first.parked->doc.id=newID();
    projectTabs.push_back(std::move(first));
    workspaceRestore(0);
    const auto before=app.doc.id;
    const auto beforeRevision=app.doc.revision;
    auto canvasReady=[&]{
        const auto deadline=GetTickCount64()+5000;
        while(app.displaySerial!=app.renderSerial&&GetTickCount64()<deadline){
            MsgWaitForMultipleObjects(0,nullptr,FALSE,20,QS_ALLINPUT);
            MSG msg{};
            while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE))dispatchEditorMessage(msg);
        }
        return app.display&&app.displaySerial==app.renderSerial;
    };
    struct ResetReport {~ResetReport(){psdConversionInspector={};}} resetReport;
    bool reportVisible=false;
    psdConversionInspector=[&](PSDConversionDialog& dialog){
        auto report=text(GetDlgItem(dialog.window,10));
        reportVisible=IsWindowVisible(dialog.window)&&dialog.read->conversions.size()==4;
        for(auto kind:{PSDConversionKind::CropToCanvas,PSDConversionKind::CroppedTextPixels,PSDConversionKind::CroppedVectorPixels})
            reportVisible=reportVisible&&report.find(tr(psdConversionMessage(kind)))!=std::wstring::npos;
        SendMessage(dialog.window,WM_COMMAND,IDCANCEL,0);
    };
    check(!openPath(psd,false)&&reportVisible&&app.doc.id==before&&app.doc.revision==beforeRevision&&projectTabs.size()==1,
        "native PSD report explains both pixel conversions and cancellation preserves the live editor");
    psdConversionInspector=[](PSDConversionDialog& dialog){SendMessage(dialog.window,WM_COMMAND,IDOK,0);};
    check(openPath(psd,false)&&app.doc.width==512&&app.doc.height==320&&app.doc.layers.size()==2&&canvasReady(),
        "native PSD Open installs and displays the approved cropped layers");
    const auto& type=app.doc.layers[0];
    const auto& shape=app.doc.layers[1];
    const Pixel textSample=solid(200,65,35,192),vectorSample=solid(40,130,210);
    check(type.image&&type.image->width==120&&type.image->height==280&&type.x==0&&type.y==40&&!type.text&&
        !std::memcmp(&type.image->at(0,0),&textSample,sizeof(Pixel))&&type.mask&&!type.maskLinked&&
        type.mask->at(20,35)==0&&type.mask->at(1,1)==255,
        "cropped text keeps its saved alpha and independent mask in canvas coordinates");
    check(shape.image&&shape.image->width==342&&shape.image->height==100&&shape.x==170&&shape.y==0&&!shape.shape&&
        !std::memcmp(&shape.image->at(0,0),&vectorSample,sizeof(Pixel)),
        "cropped vector keeps the saved pixels and placement");
    const auto project=root/L"psd-editable-crop.comp";
    saveProject(app.doc,project);
    auto restored=loadProject(project);
    auto beforePixels=composite(app.doc);
    auto afterPixels=composite(restored);
    check(restored.layers.size()==2&&restored.layers.front().mask&&
        !std::memcmp(beforePixels.pixels.data(),afterPixels.pixels.data(),beforePixels.pixels.size()*sizeof(Pixel)),
        "approved cropped Photoshop project saves and reopens with identical pixels");
    const auto revision=app.doc.revision;
    check(openPath(psb,true,ImportSize::Original)&&app.doc.layers.size()==5&&app.active()->isGroup,
        "native PSB Import preserves the two cropped layers together in their own group");
    command(Undo);
    check(app.doc.layers.size()==2&&app.doc.revision==revision,"cropped PSB import is one undo step");
    command(Redo);
    check(app.doc.layers.size()==5,"redo restores both cropped PSB layers");
    std::ifstream input(psd,std::ios::binary);
    const Bytes after((std::istreambuf_iterator<char>(input)),{});
    check(after==source,"Photoshop source bytes stay intact through approval, save, and undo");
    log<<"PSD_CROPPED_OBJECTS canvas=512x320 text=120x280 vector=342x100\n";
    projectTabs=std::move(originalTabs);
    workspaceRestore(originalActive);
}
