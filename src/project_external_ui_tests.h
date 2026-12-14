{
    finishLayerRename(false,false);finishHandleEdit(true);finishDrag();cancelMarquee();crop.rect.reset();
    auto externalOldRecents=recentProjects;workspacePark();auto externalOldTabs=std::move(projectTabs);auto externalOldActive=workspaceActive;bool externalOldEnabled=externalTestingEnabled;externalTestingEnabled=true;
    projectTabs.clear();ProjectTab initialExternal;initialExternal.parked=std::make_unique<EditorSessionState>();initialExternal.parked->doc.id=newID();projectTabs.push_back(std::move(initialExternal));workspaceRestore(0);
    BYTE externalOldKeys[256]{},externalNeutral[256]{};GetKeyboardState(externalOldKeys);SetKeyboardState(externalNeutral);
    auto externalRoot=app.smokePath.parent_path()/L"external-fixtures";fs::create_directory(externalRoot);auto externalPathA=externalRoot/L"工程 A.comp",externalPathB=externalRoot/L"工程 B.comp";
    Document externalFixture;externalFixture.id=newID();externalFixture.width=64;externalFixture.height=48;Layer folderExternal;folderExternal.id=newID();folderExternal.name=L"Folder";folderExternal.isGroup=true;folderExternal.width=64;folderExternal.height=48;
    Layer imageExternal;imageExternal.id=newID();imageExternal.parentID=folderExternal.id;imageExternal.name=L"Base";imageExternal.width=64;imageExternal.height=48;imageExternal.image=std::make_shared<Image>(64,48);std::fill(imageExternal.image->pixels.begin(),imageExternal.image->pixels.end(),solid(50,80,110));Layer otherExternal=imageExternal;otherExternal.id=newID();otherExternal.name=L"Top";externalFixture.layers={folderExternal,imageExternal,otherExternal};externalFixture.active=1;
    Layer collapsedExternal=folderExternal;collapsedExternal.id=newID();collapsedExternal.name=L"Collapsed folder";externalFixture.layers.push_back(collapsedExternal);
    saveProject(externalFixture,externalPathA);auto fixtureB=externalFixture;saveProject(fixtureB,externalPathB);
    auto externalPump=[&]{MSG message{};int limit=0;while(PeekMessage(&message,nullptr,0,0,PM_REMOVE)){if(++limit>30000)throw std::runtime_error("External tests did not settle.");dispatchEditorMessage(message);}};
    auto eventuallyExternal=[&](const std::function<bool()>& condition,unsigned timeout=5000){auto end=GetTickCount64()+timeout;while(!condition()&&GetTickCount64()<end){externalPump();MsgWaitForMultipleObjects(0,nullptr,FALSE,10,QS_ALLINPUT);}externalPump();return condition();};
    auto settleExternal=[&](unsigned duration=800){auto until=GetTickCount64()+duration;while(GetTickCount64()<until){externalPump();MsgWaitForMultipleObjects(0,nullptr,FALSE,10,QS_ALLINPUT);}};
    auto renameExternal=[&](const fs::path& file,const wchar_t* name){auto d=loadProject(file);d.layers[1].name=name;saveProject(d,file);};
    auto manifestExternal=[&](const fs::path& file){std::ifstream in(file/L"manifest.json",std::ios::binary);return std::string(std::istreambuf_iterator<char>(in),{});};
    auto writeExternal=[&](const fs::path& file,const std::string& text){std::ofstream out(file/L"manifest.json",std::ios::binary|std::ios::trunc);out<<text;out.flush();};
    openPath(externalPathA,false);auto externalSessionA=app.sessionID;check(app.external&&app.external->watch->available(),"opening an actual project arms native external change monitoring");
    check(eventuallyExternal([&]{return !app.external->pending&&!app.external->reading;}),"opening remembers fingerprint before the first change check");
    Document savedHistory=app.doc;savedHistory.layers[1].name=L"Saved by us";commit(std::move(savedHistory));save(false);settleExternal();
    check(app.external->reloadCount==0&&app.history.canUndo()&&app.doc.revision==app.savedRevision,"own background save does not trigger reload or reset valid undo history");
    auto touchBytes=manifestExternal(externalPathA);fs::last_write_time(externalPathA/L"manifest.json",fs::file_time_type::clock::now()+std::chrono::hours(1));writeExternal(externalPathA,touchBytes);settleExternal();
    check(app.external->reloadCount==0&&app.history.canUndo(),"timestamp touch and identical bytes produce no reload or history reset");
    app.autoFit=false;app.zoom=2.3;app.panX=12;app.panY=-9;app.doc.active=1;app.selection.ids={imageExternal.id,otherExternal.id};app.selection.primary=imageExternal.id;app.selection.anchor=imageExternal.id;app.collapsedGroups={collapsedExternal.id};sync();
    renameExternal(externalPathA,L"Changed outside");check(eventuallyExternal([&]{return app.external->reloadCount==1;}),"atomic external package save reloads the existing open tab");
    check(app.sessionID==externalSessionA&&app.doc.layers[1].name==L"Changed outside"&&app.path==externalPathA&&!app.history.canUndo()&&app.savedRevision==app.doc.revision,"reload replaces content in same session path and resets history to clean state");
    check(app.zoom==2.3&&app.panX==12&&app.panY==-9&&app.selection.ids.count(imageExternal.id)&&app.selection.ids.count(otherExternal.id)&&app.collapsedGroups.count(collapsedExternal.id),"external reload preserves exact viewport selection and surviving folder collapse state");
    auto directBytes=manifestExternal(externalPathA);auto parsedExternal=nlohmann::json::parse(directBytes);parsedExternal["layers"][1]["name"]="In place";writeExternal(externalPathA,parsedExternal.dump(2));
    check(eventuallyExternal([&]{return app.external->reloadCount==2;})&&app.doc.layers[1].name==L"In place","in-place script manifest rewrite is seen after atomic package reload");
    auto validBytes=manifestExternal(externalPathA);auto preservedRevision=app.doc.revision;writeExternal(externalPathA,"{");settleExternal();
    check(app.external->reloadCount==2&&app.doc.revision==preservedRevision&&!app.external->warning.empty(),"half-written external package leaves live document untouched with status-only feedback");
    auto repaired=nlohmann::json::parse(validBytes);repaired["layers"][1]["name"]="Repaired";writeExternal(externalPathA,repaired.dump(2));
    check(eventuallyExternal([&]{return app.external->reloadCount==3;})&&app.doc.layers[1].name==L"Repaired","later completed manifest is loaded after a half-written package");
    auto futureManifest=nlohmann::json::parse(manifestExternal(externalPathA));futureManifest["version"]=999;writeExternal(externalPathA,futureManifest.dump(2));settleExternal();check(app.external->reloadCount==3&&app.doc.layers[1].name==L"Repaired","unsupported external project fields never replace supported live document");
    writeExternal(externalPathA,repaired.dump(2));settleExternal();check(app.external->reloadCount==3&&app.external->warning.empty(),"restoring identical known package clears warning without redundant reload");
    command(TransformControls);check(bool(app.handleEdit),"external fixture enters a real persistent transform");renameExternal(externalPathA,L"After transform");eventuallyExternal([&]{return bool(app.external->candidate)||app.external->reloadCount!=3;});
    log<<"EXTERNAL transform handle="<<bool(app.handleEdit)<<" candidate="<<bool(app.external->candidate)<<" pending="<<app.external->pending<<" reading="<<bool(app.external->reading)<<" reload="<<app.external->reloadCount<<" warning="<<app.external->warning<<"\n";log.flush();
    check(app.handleEdit&&app.external->reloadCount==3&&app.external->candidate,"external change waits while a transform transaction is pending");command(TransformCancel);
    check(eventuallyExternal([&]{return app.external->reloadCount==4;}),"external reload resumes after transform is canceled");
    // True TaskDialog choices, including cancellation and a disk update while shown.
    static std::vector<int> externalAnswers;static int externalDialogCount=0,externalDialogTicks=0;static bool externalCapture=false,externalRewriteAtPrompt=false;
    static fs::path externalRewritePath;externalRewritePath=externalPathA;
    auto externalTimer=+[](HWND w,UINT,UINT_PTR id,DWORD){
        // Request focus again if Windows has deferred the
        // prompt because another application is in the foreground.
        DWORD owner=0;
        GetWindowThreadProcessId(GetForegroundWindow(),&owner);
        if(owner!=GetCurrentProcessId()&&app.external->candidate){
            if(externalDialogTicks%25==0)SetForegroundWindow(w);
        }
        if(++externalDialogTicks>250){auto popup=GetLastActivePopup(w);if(popup!=w)PostMessage(popup,WM_CLOSE,0,0);KillTimer(w,id);return;}
        auto popup=GetLastActivePopup(w);if(popup==w||!IsWindowVisible(popup)||text(popup)!=tr(L"Project changed on disk")||externalDialogCount>=int(externalAnswers.size()))return;
        if(externalCapture){smokeCapture(app.smokePath.wstring()+L".external-conflict.png",popup,true);externalCapture=false;}
        if(externalRewriteAtPrompt){auto doc=loadProject(externalRewritePath);doc.layers[1].name=L"Newer while dialog open";saveProject(doc,externalRewritePath);externalRewriteAtPrompt=false;}
        int answer=externalAnswers[size_t(externalDialogCount++)];if(answer==IDCANCEL)SendMessage(popup,WM_CLOSE,0,0);else SendMessage(popup,TDM_CLICK_BUTTON,answer,0);
    };
    auto expectExternalDialog=[&](int answer,const std::function<void()>& trigger,bool capture=false){externalAnswers={answer};externalDialogCount=externalDialogTicks=0;externalCapture=capture;auto ownThread=GetCurrentThreadId();auto frontThread=GetWindowThreadProcessId(GetForegroundWindow(),nullptr);bool attached=frontThread&&frontThread!=ownThread&&AttachThreadInput(ownThread,frontThread,TRUE);SetForegroundWindow(app.window);SetActiveWindow(app.window);SetFocus(app.canvas);if(attached)AttachThreadInput(ownThread,frontThread,FALSE);SetKeyboardState(externalNeutral);SetTimer(app.window,124,20,externalTimer);trigger();bool seen=eventuallyExternal([&]{return externalDialogCount==1;});KillTimer(app.window,124);DWORD frontProcess=0;GetWindowThreadProcessId(GetForegroundWindow(),&frontProcess);log<<"EXTERNAL dialog seen="<<seen<<" ticks="<<externalDialogTicks<<" foreground="<<frontProcess<<" own="<<GetCurrentProcessId()<<" candidate="<<bool(app.external->candidate)<<" pending="<<app.external->pending<<" warning="<<app.external->warning<<"\n";log.flush();check(seen&&externalDialogTicks<=250,"real external-change dialog receives bounded explicit user choice");};
    Document localExternal=app.doc;localExternal.layers[1].name=L"Unsaved here";commit(std::move(localExternal));auto unsavedExternalRevision=app.doc.revision;
    expectExternalDialog(1002,[&]{renameExternal(externalPathA,L"Disk kept");},true);settleExternal();
    check(app.doc.layers[1].name==L"Unsaved here"&&app.doc.revision==unsavedExternalRevision&&app.savedRevision!=app.doc.revision&&loadProject(externalPathA).layers[1].name==L"Disk kept","Keep Mine preserves dirty live edits and leaves disk version unchanged");
    check(!app.external->candidate&&!app.external->pending&&app.external->known==projectDigest(externalPathA),"Keep Mine acknowledges only observed disk version without repeat dialog");
    externalRewriteAtPrompt=true;expectExternalDialog(1001,[&]{renameExternal(externalPathA,L"Before prompt");});
    check(eventuallyExternal([&]{return app.external->reloadCount==5;})&&app.doc.layers[1].name==L"Newer while dialog open"&&!app.history.canUndo()&&app.savedRevision==app.doc.revision,"Revert re-reads latest valid disk bytes after dialog rather than installing stale candidate");
    Document cancelLocal=app.doc;cancelLocal.layers[1].name=L"Cancel keeps edits";commit(std::move(cancelLocal));expectExternalDialog(IDCANCEL,[&]{renameExternal(externalPathA,L"Disk after cancel");});
    check(app.doc.layers[1].name==L"Cancel keeps edits"&&app.savedRevision!=app.doc.revision,"closing conflict dialog behaves as Keep Mine and never discards local work");
    openPath(externalPathB,false);auto externalSessionB=app.sessionID;renameExternal(externalPathA,L"Hidden dirty change");eventuallyExternal([&]{return bool(workspaceState(0).external->candidate)||workspaceState(0).external->reloadCount!=5;});
    log<<"EXTERNAL hidden current="<<(app.sessionID==externalSessionB)<<" candidate="<<bool(workspaceState(0).external->candidate)<<" pending="<<workspaceState(0).external->pending<<" reading="<<bool(workspaceState(0).external->reading)<<" reload="<<workspaceState(0).external->reloadCount<<" dirty="<<(workspaceState(0).doc.revision!=workspaceState(0).savedRevision)<<" warning="<<workspaceState(0).external->warning<<"\n";log.flush();
    check(app.sessionID==externalSessionB&&workspaceState(0).external->candidate&&workspaceState(0).doc.layers[1].name==L"Cancel keeps edits","dirty background tab defers its question without changing active tab");
    expectExternalDialog(1002,[&]{workspaceSelect(0);});check(app.doc.layers[1].name==L"Cancel keeps edits","activating dirty background project resumes conflict check");
    renameExternal(externalPathB,L"Background clean reload");check(eventuallyExternal([&]{return workspaceState(1).external->reloadCount==1;}),"clean background project reloads independently");
    check(app.sessionID==externalSessionA&&workspaceState(1).doc.layers[1].name==L"Background clean reload","background reload never steals active session");
    auto ownReloadCount=app.external->reloadCount;command(Save);Document afterSaveEdit=app.doc;afterSaveEdit.layers[1].name=L"Edit after save capture";commit(std::move(afterSaveEdit));finishProjectWriting();settleExternal();
    check(app.external->reloadCount==ownReloadCount&&app.doc.layers[1].name==L"Edit after save capture"&&app.doc.revision!=app.savedRevision,"own save events cannot erase edits made after captured revision");
    save(false);auto newExternalPath=externalRoot/L"另存为.comp";startProjectWrite(app,newExternalPath);finishProjectWriting();auto movedCount=app.external->reloadCount;
    renameExternal(externalPathA,L"Old path ignored");settleExternal();check(app.path==newExternalPath&&app.external->reloadCount==movedCount,"Save As moves monitoring to new package and ignores old path content changes");
    renameExternal(newExternalPath,L"New path monitored");check(eventuallyExternal([&]{return app.external->reloadCount==movedCount+1;}),"new Save As package remains watched");
    auto parkedExternal=externalRoot/L"parked.comp";fs::rename(newExternalPath,parkedExternal);settleExternal();check(app.doc.layers[1].name==L"New path monitored","temporarily missing external package never clears live document");fs::rename(parkedExternal,newExternalPath);renameExternal(newExternalPath,L"Restored package");
    check(eventuallyExternal([&]{return app.doc.layers[1].name==L"Restored package";}),"parent notifications survive package removal and restoration");
    auto assetReloadCount=app.external->reloadCount;Image assetPixels(64,48);for(int y=0;y<48;++y)for(int x=0;x<64;++x)assetPixels.at(x,y)=solid(uint8_t(x*3),uint8_t(y*5),uint8_t((x+y)*2));savePNG(assetPixels,newExternalPath/L"images"/wide(imageExternal.id+".png"));
    check(eventuallyExternal([&]{return app.external->reloadCount==assetReloadCount+1;})&&app.doc.layers[1].image->at(20,15).g==75,"external asset pixel and byte-count change reloads image without a manifest rewrite");
    app.selection.ids={imageExternal.id,otherExternal.id};app.selection.primary=imageExternal.id;app.selection.anchor=imageExternal.id;sync();
    auto reducedExternal=loadProject(newExternalPath);reducedExternal.layers.erase(reducedExternal.layers.begin()+2);reducedExternal.width=128;auto beforeReduced=app.external->reloadCount;saveProject(reducedExternal,newExternalPath);
    check(eventuallyExternal([&]{return app.external->reloadCount==beforeReduced+1;})&&app.selection.ids.count(imageExternal.id)&&!app.selection.ids.count(otherExternal.id)&&app.zoom==2.3&&app.panX==12&&app.panY==-9,"reload prunes deleted selected IDs and preserves viewport when canvas size changes");
    check(waitForDisplay(),"external reload canvas reaches current render generation");title();RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".external-reload.png");
    for(size_t i=0;i<projectTabs.size();++i){workspaceSelect(i);finishProjectWriting();}
    stopExternalProjects();recentProjects=externalOldRecents;persistRecentProjects();refreshRecentMenus();projectTabs=std::move(externalOldTabs);externalTestingEnabled=externalOldEnabled;workspaceRestore(externalOldActive);SetKeyboardState(externalOldKeys);requestRender();waitForDisplay();
}
