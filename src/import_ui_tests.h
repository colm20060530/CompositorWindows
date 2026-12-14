{
    finishLayerRename(false,false);finishHandleEdit(true);finishDrag();cancelMarquee();crop.rect.reset();
    workspacePark();auto importOriginalTabs=std::move(projectTabs);auto importOriginalActive=workspaceActive;
    projectTabs.clear();ProjectTab importTab;importTab.parked=std::make_unique<EditorSessionState>();importTab.parked->doc.id=newID();projectTabs.push_back(std::move(importTab));workspaceRestore(0);
    BYTE importSavedKeys[256]{},importNeutral[256]{};GetKeyboardState(importSavedKeys);SetKeyboardState(importNeutral);
    auto importRoot=app.smokePath.parent_path()/L"import-fixtures";fs::create_directories(importRoot);
    auto largePath=importRoot/L"宽图 2400x1200.png",portraitPath=importRoot/L"portrait.png",tinyPath=importRoot/L"tiny.png";
    Image large(2400,1200),portrait(960,1600),tiny(120,80);
    for(int y=0;y<large.height;++y)for(int x=0;x<large.width;++x)large.at(x,y)=solid(uint8_t(x*255/2399),uint8_t(y*255/1199),uint8_t(((x/60+y/60)&1)?220:40));
    std::fill(portrait.pixels.begin(),portrait.pixels.end(),solid(80,190,130));std::fill(tiny.pixels.begin(),tiny.pixels.end(),solid(230,130,40));
    savePNG(large,largePath);savePNG(portrait,portraitPath);savePNG(tiny,tinyPath);
    #include "workspace_drop_ui_tests.h"
    #include "ole_drop_ui_tests.h"
    app.doc.width=640;app.doc.height=480;app.history.clear();app.importSize=ImportSize::FitCanvas;saveImportSize(importSizePath(),app.importSize);sync();fit();
    // Exercise the real native file chooser and the same command used by File /
    // toolbar / Ctrl+Shift+O. Timer drives its actual combo and Open/Cancel button.
    struct ImportDialogSmoke {
        ComPtr<IFileOpenDialog> picker;ComPtr<IFileDialogCustomize> custom;ImportSize desired=ImportSize::FitCanvas;
        fs::path capture;bool cancel=false,visible=false,nativeCombo=false,selected=false,ownerDisabled=false,timedOut=false;int ticks=0,stage=0;
        ~ImportDialogSmoke(){KillTimer(app.window,0x4910);RemoveProp(app.window,L"CompositorImportSmoke");}
        static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD){
            auto self=reinterpret_cast<ImportDialogSmoke*>(GetProp(owner,L"CompositorImportSmoke"));if(!self)return;if(self->stage==2){KillTimer(owner,0x4910);return;}
            if(++self->ticks>350){self->timedOut=true;KillTimer(owner,0x4910);self->picker->Close(HRESULT_FROM_WIN32(ERROR_CANCELLED));return;}
            ComPtr<IOleWindow> shell;HWND dialogWindow=nullptr;if(FAILED(self->picker->QueryInterface(IID_PPV_ARGS(&shell)))||FAILED(shell->GetWindow(&dialogWindow))||!IsWindowVisible(dialogWindow)||self->ticks<8)return;
            self->visible=true;self->ownerDisabled=!IsWindowEnabled(owner);
            if(self->stage==0){
                HWND combo=nullptr;EnumChildWindows(dialogWindow,[](HWND child,LPARAM value)->BOOL{
                    wchar_t cls[80]{};GetClassName(child,cls,80);if(wcscmp(cls,L"ComboBox"))return TRUE;
                    int count=int(SendMessage(child,CB_GETCOUNT,0,0));if(count!=2)return TRUE;
                    wchar_t label[256]{};if(SendMessage(child,CB_GETLBTEXTLEN,0,0)>=256)return TRUE;SendMessage(child,CB_GETLBTEXT,0,LPARAM(label));
                    if(wcscmp(label,tr(L"Fit canvas proportionally")))return TRUE;*reinterpret_cast<HWND*>(value)=child;return FALSE;
                },LPARAM(&combo));
                if(!combo)return;
                self->nativeCombo=true;SendMessage(combo,CB_SETCURSEL,WPARAM(self->desired),0);
                SendMessage(GetParent(combo),WM_COMMAND,MAKEWPARAM(GetDlgCtrlID(combo),CBN_SELCHANGE),LPARAM(combo));
                SendMessage(GetParent(combo),WM_COMMAND,MAKEWPARAM(GetDlgCtrlID(combo),CBN_SELENDOK),LPARAM(combo));
                DWORD selected=99;self->selected=SUCCEEDED(self->custom->GetSelectedControlItem(ImportSizeControl,&selected))&&selected==DWORD(self->desired);self->stage=1;self->ticks=8;return;
            }
            if(self->stage==1&&self->ticks>14){
                try{if(!self->capture.empty())smokeCapture(self->capture,dialogWindow,true);}catch(...){self->timedOut=true;self->picker->Close(HRESULT_FROM_WIN32(ERROR_CANCELLED));return;}
                self->stage=2;KillTimer(owner,0x4910);PostMessage(dialogWindow,WM_COMMAND,MAKEWPARAM(self->cancel?IDCANCEL:IDOK,BN_CLICKED),LPARAM(GetDlgItem(dialogWindow,self->cancel?IDCANCEL:IDOK)));
            }
        }
    };
    auto nativeImport=[&](const fs::path& path,ImportSize mode,bool cancel=false,bool capture=false){
        ImportDialogSmoke test;test.desired=mode;test.cancel=cancel;if(capture)test.capture=app.smokePath.wstring()+L".import-size.png";
        importCommand([&](IFileOpenDialog* picker,IFileDialogCustomize* custom){
            test.picker=picker;test.custom=custom;DWORD selected=99;CDCONTROLSTATEF state=CDCS_INACTIVE;
            check(SUCCEEDED(custom->GetSelectedControlItem(ImportSizeControl,&selected))&&selected==DWORD(app.importSize),"native import chooser initializes remembered size mode");
            check(SUCCEEDED(custom->GetControlState(ImportSizeControl,&state))&&(state&CDCS_VISIBLE)&&(state&CDCS_ENABLED),"native import chooser exposes enabled visible size control");
            ComPtr<IShellItem> folder;check(SUCCEEDED(SHCreateItemFromParsingName(path.parent_path().c_str(),nullptr,IID_PPV_ARGS(&folder)))&&SUCCEEDED(picker->SetFolder(folder.Get()))&&SUCCEEDED(picker->SetFileName(path.filename().c_str())),"native import chooser accepts Unicode fixture filename and D drive folder");
            check(SetProp(app.window,L"CompositorImportSmoke",HANDLE(&test))&&SetTimer(app.window,0x4910,30,ImportDialogSmoke::tick),"native import chooser automation timer starts");
        });
        check(!test.timedOut&&test.visible&&test.ownerDisabled,"native import chooser opens modal and completes without timeout");
        check(test.nativeCombo&&test.selected,"actual import size combo selection reaches IFileDialogCustomize model");
    };
    {ImportDialogSmoke test;test.desired=ImportSize::FitCanvas;
        importCommand([&](IFileOpenDialog* picker,IFileDialogCustomize* custom){test.picker=picker;test.custom=custom;DWORD flags=0;check(SUCCEEDED(picker->GetOptions(&flags))&&(flags&FOS_ALLOWMULTISELECT),"native import dialog enables selecting multiple files");ComPtr<IShellItem> folder;check(SUCCEEDED(SHCreateItemFromParsingName(importRoot.c_str(),nullptr,IID_PPV_ARGS(&folder)))&&SUCCEEDED(picker->SetFolder(folder.Get()))&&SUCCEEDED(picker->SetFileName(L"\"tiny.png\" \"portrait.png\"")),"native import chooser accepts two selected filenames");check(SetProp(app.window,L"CompositorImportSmoke",HANDLE(&test))&&SetTimer(app.window,0x4910,30,ImportDialogSmoke::tick),"multiple import chooser automation starts");});
        check(!test.timedOut&&test.visible&&app.doc.layers.size()==2&&app.history.canUndo(),"native multiple import inserts both image layers");command(Undo);check(app.doc.layers.empty()&&!app.history.canUndo(),"one undo removes the entire native multi-file import");command(Redo);check(app.doc.layers.size()==2,"one redo restores all imported images");command(Undo);app.history.clear();}
    {auto bad=importRoot/L"batch-corrupt.png";{std::ofstream out(bad);out<<"not an image";}auto batch=importBatch({tinyPath,bad,portraitPath},ImportSize::Original);check(batch.imported==2&&batch.failures.size()==1&&app.doc.layers.size()==2&&app.active()->image->width==960,"batch reports bad file and continues importing valid files");auto batchFile=importRoot/L"batch.comp";saveProject(app.doc,batchFile);auto restored=loadProject(batchFile);check(restored.layers.size()==2&&restored.layers[0].image->width==120&&restored.layers[1].image->width==960,"multi-image import saves and reopens both layers");command(Undo);check(app.doc.layers.empty()&&!app.history.canUndo(),"partially successful batch remains one undo step");app.history.clear();auto failed=importBatch({bad,bad},ImportSize::FitCanvas);check(failed.imported==0&&failed.failures.size()==2&&app.doc.layers.empty()&&!app.history.canUndo(),"all-failed batch leaves canvas and history untouched");}
    {auto psd=importRoot/L"batch-layered.psd";psdFixture::Spec layer;layer.name=L"批量 PSD 图层";auto bytes=psdFixture::make({layer});psdFixture::write(psd,bytes);auto batch=importBatch({tinyPath,psd},ImportSize::FitCanvas);check(batch.imported==2&&batch.failures.empty()&&app.doc.layers.size()==3&&app.doc.layers[1].isGroup&&app.doc.layers[2].parentID==app.doc.layers[1].id,"mixed PNG and PSD batch preserves layered Photoshop group");command(Undo);check(app.doc.layers.empty(),"mixed image and PSD batch undoes as one step");app.history.clear();
        auto inverse=importRoot/L"batch-inverted.psd";layer.mask=true;layer.maskFlags=4;auto inverseBytes=psdFixture::make({layer});psdFixture::write(inverse,inverseBytes);bool reviewed=false;psdConversionInspector=[&](PSDConversionDialog& f){reviewed=true;SendMessage(f.window,WM_COMMAND,IDCANCEL,0);};auto skipped=importBatch({inverse,tinyPath},ImportSize::FitCanvas);psdConversionInspector={};check(reviewed&&skipped.imported==1&&skipped.failures.empty()&&app.doc.layers.size()==1,"declined PSD conversion is skipped while another selected image imports");command(Undo);check(app.doc.layers.empty(),"declined conversion never changes original document");app.history.clear();
        psdConversionInspector=[&](PSDConversionDialog& f){SendMessage(f.window,WM_COMMAND,IDOK,0);};auto approved=importBatch({tinyPath,inverse},ImportSize::FitCanvas);psdConversionInspector={};std::ifstream source(inverse,std::ios::binary);psdFixture::Bytes after((std::istreambuf_iterator<char>(source)),{});check(approved.imported==2&&approved.failures.empty()&&app.doc.layers.size()==3&&app.doc.layers[2].mask&&after==inverseBytes,"approved mixed batch imports converted PSD mask without changing source bytes");command(Undo);check(app.doc.layers.empty(),"approved converted PSD and image undo together");app.history.clear();}
    {auto beforeDrop=app.doc;Layer seed;seed.id=newID();seed.name=L"Drop base";seed.width=640;seed.height=480;app.doc.layers.push_back(seed);app.doc.active=0;app.history.clear();sync();std::wstring names=tinyPath.wstring();names.push_back(L'\0');names+=portraitPath.wstring();names.push_back(L'\0');names.push_back(L'\0');auto memory=GlobalAlloc(GHND,sizeof(DROPFILES)+names.size()*sizeof(wchar_t));auto data=static_cast<DROPFILES*>(GlobalLock(memory));data->pFiles=sizeof(DROPFILES);data->fWide=TRUE;data->pt={app.u(150),app.u(230)};memcpy(reinterpret_cast<char*>(data)+sizeof(DROPFILES),names.data(),names.size()*sizeof(wchar_t));GlobalUnlock(memory);SendMessage(app.window,WM_DROPFILES,WPARAM(memory),0);check(app.doc.layers.size()==3&&app.history.canUndo(),"Explorer drop imports multiple images as one batch");command(Undo);check(app.doc.layers.size()==1&&!app.history.canUndo(),"one undo removes a multi-file Explorer drop");app.doc=beforeDrop;app.history.clear();sync();}
    nativeImport(largePath,ImportSize::FitCanvas,false,true);
    check(app.doc.width==640&&app.doc.height==480&&app.doc.layers.size()==1&&app.active()->width==640&&app.active()->height==320&&app.active()->x==0&&app.active()->y==80,"native default import centers fitted large image without resizing canvas");
    check(app.active()->image->width==2400&&app.active()->image->height==1200&&!memcmp(app.active()->image->pixels.data(),large.pixels.data(),large.pixels.size()*4),"native fitted import retains every full-resolution source pixel");
    auto fitted=app.doc;sync();fit();requestRender();check(waitForDisplay(),"fitted import renders complete preview");smokeCapture(app.smokePath.wstring()+L".import-fit.png");
    command(Undo);check(app.doc.layers.empty()&&app.doc.width==640&&app.doc.height==480,"native import undo restores empty unchanged canvas");command(Redo);check(app.doc.layers.size()==1&&samePlacement(*app.active(),fitted.layers[0]),"native import redo restores same fit transform");
    nativeImport(largePath,ImportSize::Original);
    check(app.doc.layers.size()==2&&app.active()->width==2400&&app.active()->height==1200&&app.active()->x==-880&&app.active()->y==-360,"native original size import centers oversized layer outside fixed canvas");
    check(app.importSize==ImportSize::Original&&loadImportSize(importSizePath())==ImportSize::Original,"successful native import persists selected original size");
    auto beforeCancel=app.doc;nativeImport(tinyPath,ImportSize::FitCanvas,true);
    check(app.doc.revision==beforeCancel.revision&&app.doc.layers.size()==beforeCancel.layers.size()&&app.importSize==ImportSize::Original&&loadImportSize(importSizePath())==ImportSize::Original,"cancel chooser does not import or change remembered mode");
    nativeImport(tinyPath,ImportSize::FitCanvas);
    check(app.active()->width==120&&app.active()->height==80&&app.active()->x==260&&app.active()->y==200,"native fit mode never enlarges small image");
    check(app.importSize==ImportSize::FitCanvas&&loadImportSize(importSizePath())==ImportSize::FitCanvas,"successful native fit import replaces remembered choice");
    auto dropFile=[&](const fs::path& path){
        auto value=path.wstring();auto memory=GlobalAlloc(GHND,sizeof(DROPFILES)+(value.size()+2)*sizeof(wchar_t));auto data=static_cast<DROPFILES*>(GlobalLock(memory));data->pFiles=sizeof(DROPFILES);data->fWide=TRUE;data->pt={0,0};memcpy(reinterpret_cast<char*>(data)+sizeof(DROPFILES),value.c_str(),(value.size()+1)*sizeof(wchar_t));GlobalUnlock(memory);SendMessage(app.window,WM_DROPFILES,WPARAM(memory),0);
    };
    auto tabCount=projectTabs.size();dropFile(portraitPath);
    check(projectTabs.size()==tabCount&&app.active()->width==288&&app.active()->height==480&&app.active()->x==176&&app.active()->y==0&&app.active()->image->height==1600,"real WM_DROPFILES import uses remembered fit mode and retains original portrait pixels");
    app.importSize=ImportSize::Original;dropFile(largePath);
    check(app.active()->width==2400&&app.active()->height==1200&&app.active()->x==-880&&app.active()->y==-360,"drag and drop original-size mode keeps oversized source extents");
    {double oldZoom=app.zoom,oldPanX=app.panX,oldPanY=app.panY;bool oldFit=app.autoFit;app.autoFit=false;app.zoom=.75;app.panX=31;app.panY=-17;double ox,oy;canvasOrigin(ox,oy);POINT canvasPoint{LONG(std::lround(ox+140*app.zoom)),LONG(std::lround(oy+190*app.zoom))};double dx,dy;documentPoint(canvasPoint.x,canvasPoint.y,dx,dy);POINT windowPoint=canvasPoint;MapWindowPoints(app.canvas,app.window,&windowPoint,1);
        auto dropAt=[&](std::vector<fs::path> paths){std::wstring names;for(const auto& p:paths){names+=p.wstring();names.push_back(L'\0');}names.push_back(L'\0');auto memory=GlobalAlloc(GHND,sizeof(DROPFILES)+names.size()*sizeof(wchar_t));auto data=static_cast<DROPFILES*>(GlobalLock(memory));data->pFiles=sizeof(DROPFILES);data->fWide=TRUE;data->pt=windowPoint;memcpy(reinterpret_cast<char*>(data)+sizeof(DROPFILES),names.data(),names.size()*sizeof(wchar_t));GlobalUnlock(memory);SendMessage(app.window,WM_DROPFILES,WPARAM(memory),0);};
        auto count=app.doc.layers.size();dropAt({tinyPath});check(app.doc.layers.size()==count+1&&app.active()->x==std::floor(dx-60)&&app.active()->y==std::floor(dy-40)&&app.active()->image->width==120,"single image drop uses canvas position after zoom and pan");command(Undo);check(app.doc.layers.size()==count,"positioned image drop undoes in one step");
        app.importSize=ImportSize::FitCanvas;dropAt({tinyPath,portraitPath});bool located=app.doc.layers.size()==count+2;for(size_t i=count;located&&i<app.doc.layers.size();++i)located&=app.doc.layers[i].x==std::floor(dx-app.doc.layers[i].width/2)&&app.doc.layers[i].y==std::floor(dy-app.doc.layers[i].height/2);check(located,"multiple dropped images use the same canvas position and chosen size mode");command(Undo);check(app.doc.layers.size()==count,"positioned multi-image drop remains one undo step");
        dropAt({importRoot/L"batch-layered.psd"});bool psdLocated=app.doc.layers.size()==count+2&&app.doc.layers[count].isGroup;auto& child=app.doc.layers.back();psdLocated&=std::abs(child.x+child.width/2-dx)<1e-8&&std::abs(child.y+child.height/2-dy)<1e-8;check(psdLocated,"PSD drop centers imported layer bounds at the canvas position");command(Undo);check(app.doc.layers.size()==count,"positioned PSD drop undoes as one group");
        auto beforeEmpty=app.doc;auto oldHistory=app.history;bool wasInitial=app.initialEmpty;auto tabCountEmpty=projectTabs.size();app.doc.layers.clear();app.doc.active=-1;app.initialEmpty=false;app.history.clear();sync();dropAt({tinyPath});check(projectTabs.size()==tabCountEmpty&&app.doc.width==640&&app.doc.height==480&&app.doc.layers.size()==1&&app.active()->x==std::floor(dx-60)&&app.active()->y==std::floor(dy-40),"drop on an established empty canvas inserts at pointer without opening another document");command(Undo);check(app.doc.layers.empty()&&app.doc.width==640&&app.doc.height==480,"empty canvas drop undo preserves the existing canvas");app.doc=beforeEmpty;app.history=oldHistory;app.initialEmpty=wasInitial;
        app.zoom=oldZoom;app.panX=oldPanX;app.panY=oldPanY;app.autoFit=oldFit;app.importSize=ImportSize::Original;sync();requestRender();}
    auto saved=app.doc;auto project=importRoot/L"导入 roundtrip.comp";saveProject(saved,project);auto read=loadProject(project);
    bool retained=read.width==saved.width&&read.height==saved.height&&read.layers.size()==saved.layers.size();for(size_t i=0;i<saved.layers.size();++i)retained&=samePlacement(read.layers[i],saved.layers[i])&&read.layers[i].image->width==saved.layers[i].image->width&&read.layers[i].image->height==saved.layers[i].image->height;
    check(retained,"native imported document save reopen retains all transforms and full source dimensions");
    auto a=composite(saved),b=composite(read);check(!memcmp(a.pixels.data(),b.pixels.data(),a.pixels.size()*4),"native imported document roundtrip composite is byte exact");
    auto corrupt=importRoot/L"corrupt.png";{std::ofstream out(corrupt);out<<"not an image";}bool rejected=false;auto prior=app.doc.revision;saveImportSize(importSizePath(),ImportSize::Original);
    try{openPath(corrupt,true,ImportSize::FitCanvas);}catch(const std::exception&){rejected=true;}
    check(rejected&&app.doc.revision==prior&&app.doc.layers.size()==saved.layers.size()&&app.importSize==ImportSize::Original&&loadImportSize(importSizePath())==ImportSize::Original,"decode failure changes neither live document nor saved import mode");
    auto brokenHEIC=importRoot/L"损坏照片.HEIC";{std::ofstream file(brokenHEIC,std::ios::binary);file<<"not a HEIC file";}
    bool heicError=false;try{openPath(brokenHEIC,true,ImportSize::FitCanvas);}catch(const std::exception& e){heicError=std::string(e.what()).find("Cannot decode HEIC/HEIF")!=std::string::npos;}
    check(heicError&&app.doc.revision==prior&&app.doc.layers.size()==saved.layers.size()&&app.importSize==ImportSize::Original,"failed HEIC import shows actionable reason and preserves live document and import preference");
    auto importSavedSettings=app.settingsPath;app.settingsPath=importRoot/L"missing-settings-folder"/L"preferences";
    auto failedPreferenceRevision=app.doc.revision;openPath(tinyPath,true,ImportSize::FitCanvas);app.settingsPath=importSavedSettings;
    check(app.doc.revision!=failedPreferenceRevision&&app.active()->width==120&&app.importSize==ImportSize::FitCanvas&&app.notice==L"Image imported; import size could not be saved for next time.","unwritable preference keeps successful import and reports failure only in status bar");
    check(loadImportSize(importSizePath())==ImportSize::Original,"failed preference write does not modify actual saved settings");
    // Fit preference must not affect Open, whose canvas matches the source.
    openPath(portraitPath,false);
    check(projectTabs.size()==tabCount+1&&app.doc.width==960&&app.doc.height==1600&&app.active()->width==960&&app.active()->height==1600&&app.active()->x==0&&app.active()->y==0,"Open image still creates independent image-sized document regardless of import mode");
    #include "svg_ui_tests.h"
    #include "psd_ui_tests.h"
    #include "psd_adjustment_ui_tests.h"
    #include "psd_conversion_ui_tests.h"
    #include "psd_text_ui_tests.h"
    #include "psd_vector_ui_tests.h"
    #include "psd_fallback_ui_tests.h"
    #include "psd_aux_channels_ui_tests.h"
    #include "mac_project_ui_tests.h"
    #include "document_limits_ui_tests.h"
    workspacePark();projectTabs=std::move(importOriginalTabs);workspaceRestore(importOriginalActive);SetKeyboardState(importSavedKeys);sync();requestRender();
    app.importSize=ImportSize::Original;check(saveImportSize(importSizePath(),app.importSize),"import size preference prepared for process restart");
}
