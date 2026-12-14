template<class Check> static void smokeVirtualRawChecks(Check& check,std::ofstream& log){
    const auto resource=FindResourceW(nullptr,MAKEINTRESOURCEW(210),RT_RCDATA);
    const auto size=SizeofResource(nullptr,resource);
    const auto data=static_cast<const uint8_t*>(LockResource(LoadResource(nullptr,resource)));
    check(data&&size>0&&oleDropTarget,"virtual RAW uses the release DNG fixture and registered OLE target");
    const std::vector<uint8_t> raw(data,data+size);
    Image sample(8,6);
    std::fill(sample.pixels.begin(),sample.pixels.end(),solid(80,45,25));
    const auto png=encodePNG(sample);
    const auto home=app.smokePath.parent_path();
    const auto local=home/L"virtual-raw-reference.dng";
    {
        std::ofstream stream(local,std::ios::binary);
        stream.write(reinterpret_cast<const char*>(data),size);
        check(bool(stream),"write DNG reference for file and memory pixel comparison");
    }
    const auto originalImportMode=app.importSize;
    workspacePark();
    auto originalTabs=std::move(projectTabs);
    const auto originalActive=workspaceActive;
    projectTabs.clear();
    ProjectTab first;
    first.parked=std::make_unique<EditorSessionState>();
    first.parked->doc.id=newID();
    projectTabs.push_back(std::move(first));
    workspaceRestore(0);
    Document base;
    base.id=newID();base.width=144;base.height=96;
    workspaceInstall(base,{},false,true);
    const auto targetSession=app.sessionID;
    const auto targetRevision=app.doc.revision;
    app.importSize=ImportSize::Original;
    RawDevelopQA driver;
    struct RestoreInspector {
        ~RestoreInspector(){rawDevelopInspector={};rawDevelopQA=nullptr;}
    } restoreInspector;
    rawDevelopQA=&driver;
    int dialogs=0;
    bool named=false;
    rawDevelopInspector=[&](RawDevelopDialog& dialog){
        ++dialogs;
        named|=text(dialog.window).find(L"未保存的相机文件.DNG")!=std::wstring::npos;
        driver.began=GetTickCount64();
        SetTimer(dialog.window,2,10,rawDevelopTestTimer);
    };
    driver.mode=4;
    auto disk=showRawDevelop(local);
    check(disk&&disk->width==1600&&disk->height==1000,"local DNG reference develops at original resolution");

    auto transfer=[&](std::vector<VirtualDropTestData::Entry> entries,POINT point,std::vector<uint8_t> fallback={}){
        auto* source=new VirtualDropTestData;
        source->entries=std::move(entries);
        source->alternate=std::move(fallback);
        POINTL screen{point.x,point.y};
        DWORD effect=DROPEFFECT_COPY;
        const bool accepted=SUCCEEDED(oleDropTarget->DragEnter(source,0,screen,&effect))&&effect==DROPEFFECT_COPY;
        effect=DROPEFFECT_COPY;
        const bool copied=accepted&&SUCCEEDED(oleDropTarget->Drop(source,0,screen,&effect))&&effect==DROPEFFECT_COPY;
        source->Release();
        check(copied,"registered OLE target copies virtual bytes before the source is released");
        MSG pending{};
        check(PeekMessage(&pending,app.window,OleDropReady,OleDropReady,PM_REMOVE)!=0&&!olePendingDrops.empty(),
            "virtual RAW processing waits for the drop call and source lifetime to end");
        return pending;
    };
    RECT button{};
    GetWindowRect(ctl(New),&button);
    POINT newPoint{(button.left+button.right)/2,(button.top+button.bottom)/2};
    MSG pending=transfer({{L"未保存的相机文件.DNG",raw,true}},newPoint);
    DispatchMessage(&pending);
    check(named&&dialogs==2&&projectTabs.size()==2&&app.doc.width==1600&&app.doc.height==1000&&
        app.path.empty()&&app.active()->name==L"未保存的相机文件"&&rawQAEqual(*disk,*app.active()->image),
        "virtual stream on New opens named RAW development and imports file-identical full-size pixels");
    check(workspaceState(0).sessionID==targetSession&&workspaceState(0).doc.revision==targetRevision,
        "new project drop leaves original editor unchanged");

    projectTabGeometry(ctl(1000));
    const auto hit=std::find_if(projectTabHits.begin(),projectTabHits.end(),[](const ProjectTabHit& tab){return tab.index==0;});
    check(hit!=projectTabHits.end(),"background project has a drop target");
    POINT tabPoint{hit->bounds.left+app.u(12),hit->bounds.top+app.u(12)};
    ClientToScreen(ctl(1000),&tabPoint);
    pending=transfer({{L"before.png",png,true},{L"memory.dng",raw,false},{L"after.png",png,false}},tabPoint);
    DispatchMessage(&pending);
    check(app.sessionID==targetSession&&app.doc.layers.size()==3&&app.doc.layers[0].name==L"before"&&
        app.doc.layers[1].name==L"memory"&&rawQAEqual(*disk,*app.doc.layers[1].image)&&app.doc.layers[2].name==L"after",
        "RAW HGLOBAL and ordinary images append to the original background target in drop order");
    auto saved=home/L"virtual-raw-save.comp";
    saveProject(app.doc,saved);
    auto reopened=loadProject(saved);
    check(reopened.layers.size()==3&&rawQAEqual(*disk,*reopened.layers[1].image),
        "project save and reopen retain the developed memory RAW pixels");
    command(Undo);
    check(app.doc.layers.empty()&&app.doc.revision==targetRevision,"mixed virtual drop undoes as one edit");

    auto takePayload=[&](std::vector<VirtualDropTestData::Entry> entries,std::vector<uint8_t> fallback={}){
        transfer(std::move(entries),tabPoint,std::move(fallback));
        auto payload=std::move(olePendingDrops.front());
        olePendingDrops.pop_front();
        return payload;
    };
    auto target=droppedImageDestination(tabPoint,false);
    check(target&&!target->create&&target->session==targetSession,"cancel and failure tests keep the destination tab fixed");
    auto invalid=takePayload({{L"损坏的文件.dng",png,true}},png);
    auto broken=importVirtualDrop(std::move(invalid.virtualFiles),*target,std::move(invalid.image));
    check(!broken.canceled&&broken.imported==0&&broken.failures.size()==1&&
        broken.failures.front().find(L"损坏的文件.dng")!=std::wstring::npos&&app.doc.revision==targetRevision,
        "corrupt virtual RAW returns a named decode failure without falling back to its alternate PNG");
    auto mixedFailure=takePayload({{L"bad.dng",{1,2,3,4},true},{L"survives.png",png,false}});
    auto continued=importVirtualDrop(std::move(mixedFailure.virtualFiles),*target);
    check(continued.imported==1&&continued.failures.size()==1&&app.active()->name==L"survives",
        "a failed RAW item still allows later valid images in the drop");
    command(Undo);

    for(int mode:{1,3}){
        driver=RawDevelopQA{};driver.mode=mode;
        auto canceled=takePayload({{L"cancel.dng",raw,false}});
        auto result=importVirtualDrop(std::move(canceled.virtualFiles),*target);
        check(result.canceled&&!result.imported&&result.failures.empty()&&app.doc.layers.empty()&&
            app.doc.revision==targetRevision&&IsWindowEnabled(app.window),
            "cancel before initial preview or while confirming preserves the live editor");
    }
    driver=RawDevelopQA{};driver.mode=1;
    auto partial=takePayload({{L"kept.png",png,true},{L"cancel.dng",raw,true},{L"unprocessed.png",png,false}});
    auto stopped=importVirtualDrop(std::move(partial.virtualFiles),*target);
    check(stopped.canceled&&stopped.imported==1&&app.doc.layers.size()==1&&app.active()->name==L"kept",
        "cancel keeps approved items together and stops before remaining virtual files");
    command(Undo);
    check(app.doc.revision==targetRevision&&app.doc.layers.empty(),"canceling a mixed virtual batch still leaves one undo step");
    log<<"VIRTUAL_RAW source_bytes="<<size<<" native_dialogs="<<dialogs<<" confirmed=1600x1000\n";
    app.importSize=originalImportMode;
    projectTabs=std::move(originalTabs);
    workspaceRestore(originalActive);
}
