{
    finishLayerRename(false,false);finishHandleEdit(true);finishDrag();cancelMarquee();crop.rect.reset();
    auto saveTestRecents=recentProjects;workspacePark();auto saveTestTabs=std::move(projectTabs);auto saveTestActive=workspaceActive;
    BYTE saveTestKeys[256]{},saveNeutralKeys[256]{};GetKeyboardState(saveTestKeys);SetKeyboardState(saveNeutralKeys);
    projectTabs.clear();ProjectTab firstSaveTab;firstSaveTab.parked=std::make_unique<EditorSessionState>();firstSaveTab.parked->doc.id=newID();projectTabs.push_back(std::move(firstSaveTab));workspaceRestore(0);
    auto saveTestRoot=app.smokePath.parent_path()/L"background-save";fs::create_directory(saveTestRoot);
    Document saveFixture;saveFixture.id=newID();saveFixture.width=40;saveFixture.height=30;Layer saveLayer;saveLayer.id=newID();saveLayer.name=L"Snapshot A";saveLayer.width=40;saveLayer.height=30;saveLayer.image=std::make_shared<Image>(40,30);std::fill(saveLayer.image->pixels.begin(),saveLayer.image->pixels.end(),solid(60,80,100));saveFixture.layers={saveLayer};saveFixture.active=0;
    workspaceInstall(saveFixture,saveTestRoot/L"A.comp",false,true);auto saveSessionA=app.sessionID;auto capturedRevision=app.doc.revision;
    auto saveRelease=std::make_shared<std::promise<void>>();auto saveGate=saveRelease->get_future().share();
    startProjectWrite(app,app.path,[saveGate]{if(saveGate.wait_for(std::chrono::seconds(5))!=std::future_status::ready)throw std::runtime_error("UI save test gate timeout.");});
    check(app.writing&&workspaceCanSwitch()&&IsWindowEnabled(ctl(NewLayer))&&projectSaveStatus()==tr(L"Saving project in background..."),"background save keeps editor controls and project switching available with status-only feedback");
    check(workspacePathIndex(app.path)==0,"writing destination is reserved by owning tab");
    command(BrushTool);app.color=RGB(240,20,30);app.brushDiameter=6;app.brushHardness=1;app.brushSmoothing=0;app.brushOpacity=1;
    mouse(WM_LBUTTONDOWN,20,15);mouse(WM_LBUTTONUP,20,15);finishDrag();
    check(app.doc.revision!=capturedRevision&&app.active()->image->at(20,15).r>100&&app.writing,"native brush paints while project snapshot is writing");
    auto brushRevision=app.doc.revision;
    Document secondSaveFixture=saveFixture;secondSaveFixture.id=newID();workspaceInstall(secondSaveFixture,saveTestRoot/L"B.comp",false,false);auto saveSessionB=app.sessionID;
    check(projectSaveStatus().find(tr(L"Other projects saving: "))==0&&workspacePathConflict(saveTestRoot/L"A.comp"),"other tabs show background save count and cannot overwrite reserved destination");
    command(Save);check(app.writing&&app.sessionID==saveSessionB,"actual Save command starts independent worker for current project");
    saveRelease->set_value();check(finishProjectWriting(),"finish-writing joins current project before close");workspaceSelect(0);check(finishProjectWriting(),"returning to source can finish its independent write");
    check(app.savedRevision==capturedRevision&&app.doc.revision==brushRevision&&app.doc.revision!=app.savedRevision,"only captured revision is marked saved while later paint remains dirty");
    check(loadProject(app.path).layers[0].image->at(20,15).r==60&&app.active()->image->at(20,15).r>100,"disk contains prepaint snapshot while live canvas retains new native stroke");
    {
        struct PreviewProbe {
            IFileOpenDialog* picker=nullptr;
            bool selected=false,shown=false,storedPixels=false,ownerDisabled=false;
            ULONGLONG started=GetTickCount64();
        } probe;
        const auto menu=GetSubMenu(editorMenu(),0);
        wchar_t caption[100]{};
        GetMenuString(menu,PreviewSavedProject,caption,100,MF_BYCOMMAND);
        check(std::wstring(caption)==tr(L"Preview saved project..."),"File menu exposes localized saved project preview");
        check(SetProp(app.window,L"SavedPreviewTest",&probe)!=FALSE,"saved preview smoke stores picker test state");
        constexpr UINT_PTR previewTimer=0x57d4;
        const auto timer=SetTimer(app.window,previewTimer,30,[](HWND owner,UINT,UINT_PTR id,DWORD){
            auto state=static_cast<PreviewProbe*>(GetProp(owner,L"SavedPreviewTest"));
            if(!state)return;
            EnumThreadWindows(GetCurrentThreadId(),[](HWND window,LPARAM data)->BOOL{
                auto& state=*reinterpret_cast<PreviewProbe*>(data);
                if(!IsWindowVisible(window)||GetWindow(window,GW_OWNER)!=app.window)return TRUE;
                auto name=text(window);
                if(name==tr(L"Select manifest.json to preview a saved project")&&!state.selected){
                    state.selected=true;
                    PostMessage(window,WM_COMMAND,MAKEWPARAM(IDOK,BN_CLICKED),reinterpret_cast<LPARAM>(GetDlgItem(window,IDOK)));
                }else if(name.rfind(tr(L"Saved project preview"),0)==0){
                    const auto preview=reinterpret_cast<const SavedProjectPreview*>(GetWindowLongPtr(window,DWLP_USER));
                    if(preview){
                        RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
                        RECT area{};GetClientRect(window,&area);
                        HDC dc=GetDC(window);
                        const auto pixel=GetPixel(dc,area.right/2,area.bottom/2);
                        ReleaseDC(window,dc);
                        state.shown=true;
                        state.ownerDisabled=!IsWindowEnabled(app.window);
                        state.storedPixels=preview->image.width==40&&preview->image.height==30&&
                            std::abs(int(GetRValue(pixel))-60)<=4;
                        PostMessage(window,WM_COMMAND,IDCANCEL,0);
                    }
                }else return TRUE;
                return FALSE;
            },reinterpret_cast<LPARAM>(state));
            if(state->shown){KillTimer(owner,id);return;}
            if(GetTickCount64()-state->started>5000){
                KillTimer(owner,id);
                if(!state->selected&&state->picker)state->picker->Close(HRESULT_FROM_WIN32(ERROR_CANCELLED));
                EnumThreadWindows(GetCurrentThreadId(),[](HWND window,LPARAM)->BOOL{
                    if(GetWindow(window,GW_OWNER)==app.window)PostMessage(window,WM_CLOSE,0,0);
                    return TRUE;
                },0);
            }
        });
        check(timer!=0,"saved preview smoke starts native dialog automation");
        const auto tabsBefore=projectTabs.size();
        const auto digest=projectDigest(app.path);
        showSavedProjectPreview([&](IFileOpenDialog* picker){
            probe.picker=picker;
            ComPtr<IShellItem> folder;
            check(SUCCEEDED(SHCreateItemFromParsingName(app.path.c_str(),nullptr,IID_PPV_ARGS(&folder)))&&
                  SUCCEEDED(picker->SetFolder(folder.Get()))&&SUCCEEDED(picker->SetFileName(L"manifest.json")),
                  "preview picker accepts saved project folder and manifest");
        });
        KillTimer(app.window,previewTimer);
        RemoveProp(app.window,L"SavedPreviewTest");
        log<<"SAVED_PREVIEW picker="<<probe.selected<<" shown="<<probe.shown
           <<" modal="<<probe.ownerDisabled<<" painted="<<probe.storedPixels<<"\n";
        check(probe.selected&&probe.shown&&probe.ownerDisabled&&probe.storedPixels,
              "native manifest picker opens a modal with the painted saved JPEG, rather than dirty canvas pixels");
        check(IsWindowEnabled(app.window)&&projectTabs.size()==tabsBefore&&app.doc.revision==brushRevision&&
              app.savedRevision==capturedRevision&&projectDigest(app.path)==digest&&app.history.canUndo(),
              "closing saved project preview leaves tabs, dirty edits, history and disk intact");
    }
    command(Save);check(app.writing&&app.writing->revision==brushRevision,"Ctrl S save route captures latest committed paint revision");check(finishProjectWriting()&&app.savedRevision==brushRevision&&loadProject(app.path).layers[0].image->at(20,15).r>100,"saving latest revision clears dirty state and serializes painted pixels");
    auto queueRelease=std::make_shared<std::promise<void>>();auto queueGate=queueRelease->get_future().share();startProjectWrite(app,app.path,[queueGate]{if(queueGate.wait_for(std::chrono::seconds(5))!=std::future_status::ready)throw std::runtime_error("Queued save gate timeout.");});
    command(NewLayer);auto queuedRevision=app.doc.revision;SendMessage(app.window,WM_COMMAND,Save,0);SendMessage(app.window,WM_COMMAND,Save,0);
    check(app.saveAgain&&app.writing->revision!=queuedRevision&&app.doc.layers.size()==2,"repeated native Save commands queue a latest-state write without blocking editing");
    queueRelease->set_value();check(finishProjectWriting()&&app.savedRevision==queuedRevision&&loadProject(app.path).layers.size()==2&&!app.saveAgain,"queued save completes in order and records latest snapshot once");
    app.doc.active=0;app.selection={};sync();
    auto deferredRelease=std::make_shared<std::promise<void>>();auto deferredGate=deferredRelease->get_future().share();startProjectWrite(app,app.path,[deferredGate]{if(deferredGate.wait_for(std::chrono::seconds(5))!=std::future_status::ready)throw std::runtime_error("Deferred save gate timeout.");});app.saveAgain=true;
    command(TransformControls);deferredRelease->set_value();app.writing->finish();collectProjectWrites();
    check(!app.writing&&app.saveAgain&&app.handleEdit,"queued save waits for pending transform instead of capturing unfinished preview");command(TransformCancel);collectProjectWrites();check(app.writing&&finishProjectWriting(),"queued save resumes after transform transaction settles");
    previewOpacity(63,TB_THUMBTRACK);app.saveAgain=true;SetTimer(app.window,ProjectSaveTimer,60,nullptr);collectProjectWrites();
    check(app.opacityBefore&&!app.writing&&app.saveAgain,"queued save does not capture an unfinished layer opacity preview");finishOpacity();collectProjectWrites();check(app.writing&&finishProjectWriting()&&std::abs(loadProject(app.path).layers[0].opacity-app.doc.layers[0].opacity)<1e-8,"queued save captures opacity only after slider transaction finishes");
    static std::shared_ptr<std::promise<void>> waitInputRelease;static bool waitInputBlocked=false;waitInputRelease=std::make_shared<std::promise<void>>();auto waitInputGate=waitInputRelease->get_future().share();waitInputBlocked=false;
    startProjectWrite(app,app.path,[waitInputGate]{if(waitInputGate.wait_for(std::chrono::seconds(5))!=std::future_status::ready)throw std::runtime_error("Wait input gate timeout.");});
    SetTimer(app.window,123,30,[](HWND w,UINT,UINT_PTR id,DWORD){if(!waitingForProjectSave())return;auto beforeID=app.sessionID;auto beforeCount=app.doc.layers.size();command(NewLayer);waitInputBlocked=!workspaceSelect(1)&&app.sessionID==beforeID&&app.doc.layers.size()==beforeCount;waitInputRelease->set_value();KillTimer(w,id);});
    check(finishProjectWriting()&&waitInputBlocked&&!waitingForProjectSave()&&workspaceCanSwitch(),"write-wait message pump blocks reentrant tab changes and edits then restores controls");KillTimer(app.window,123);waitInputRelease.reset();
    auto closeWritePath=app.path;command(NewLayer);auto closeRevision=app.doc.revision;startProjectWrite(app,closeWritePath);
    check(workspaceClose(0)&&projectTabs.size()==1&&app.sessionID==saveSessionB&&loadProject(closeWritePath).layers.size()==3,"closing a saving tab waits for its captured latest revision then removes only that tab");
    check(workspaceState(0).sessionID!=saveSessionA&&closeRevision>0,"completed save never applies to surviving session");
    auto blockedSaveRoot=saveTestRoot/L"blocked";{std::ofstream blocker(blockedSaveRoot);blocker<<"test";}
    auto priorSavePath=app.path;auto priorSavedRevision=app.savedRevision;auto priorSaveID=app.sessionID;command(NewLayer);startProjectWrite(app,blockedSaveRoot/L"failed.comp");
    bool saveFailureObserved=false;try{finishProjectWriting();}catch(const std::exception&){saveFailureObserved=true;}
    check(saveFailureObserved&&!app.writing&&!app.saveError.empty()&&app.path==priorSavePath&&app.savedRevision==priorSavedRevision&&app.sessionID==priorSaveID,"failed background save preserves path saved revision dirty canvas and owning session");
    check(projectSaveStatus().find(tr(L"Project save failed: "))==0,"background failure remains visible in status without a processing popup");
    command(Save);check(finishProjectWriting()&&app.saveError.empty()&&app.doc.revision==app.savedRevision,"retry after background failure saves live edits and clears failure status");
    command(NewLayer);startProjectWrite(app,app.path);check(workspaceConfirmQuit()&&!app.writing,"quit confirms only after all active project writes finish");
    for(size_t i=0;i<projectTabs.size();++i)workspaceState(i).savedRevision=workspaceState(i).doc.revision;
    while(projectTabs.size()>1)workspaceClose(workspaceActive);workspaceClose(0);startProjectWrite(app,saveTestRoot/L"first-save.comp");auto firstSaveSession=app.sessionID;
    check(!workspaceIdle(0)&&workspaceCanClose(0)&&workspacePathIndex(saveTestRoot/L"first-save.comp")==0,"first save reserves future path and is not mistaken for idle tab");
    openPath(saveTestRoot/L"first-save.comp",false);check(projectTabs.size()==1&&app.sessionID==firstSaveSession,"opening in-flight first-save path activates owning tab even before directory exists");
    workspaceInstall(saveFixture,{},false,true);check(projectTabs.size()==2&&workspaceState(0).writing,"opening another document cannot replace initial session with pending first save");workspaceSelect(0);finishProjectWriting();
    check(app.path==saveTestRoot/L"first-save.comp"&&app.savedRevision==app.doc.revision,"first background save installs path only after successful write");
    // Capture a real gated write so both language variants show status and tab progress.
    auto captureRelease=std::make_shared<std::promise<void>>();auto captureGate=captureRelease->get_future().share();startProjectWrite(app,app.path,[captureGate]{if(captureGate.wait_for(std::chrono::seconds(5))!=std::future_status::ready)throw std::runtime_error("Capture save gate timeout.");});
    title();waitForDisplay();RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".background-save.png");captureRelease->set_value();finishProjectWriting();
    for(size_t i=0;i<projectTabs.size();++i){workspaceSelect(i);finishProjectWriting();}
    recentProjects=saveTestRecents;persistRecentProjects();refreshRecentMenus();projectTabs=std::move(saveTestTabs);workspaceRestore(saveTestActive);SetKeyboardState(saveTestKeys);requestRender();waitForDisplay();
}
