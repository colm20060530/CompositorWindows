{
    finishLayerRename(false,false);finishHandleEdit(true);finishDrag();cancelMarquee();crop.rect.reset();
    auto workspaceOriginalRecents=recentProjects;
    workspacePark();auto originalTabs=std::move(projectTabs);auto originalActive=workspaceActive;
    projectTabs.clear();ProjectTab first;first.parked=std::make_unique<EditorSessionState>();first.parked->doc.id=newID();projectTabs.push_back(std::move(first));workspaceRestore(0);
    BYTE workspaceTestSavedkeys[256]{},neutral[256]{};GetKeyboardState(workspaceTestSavedkeys);SetKeyboardState(neutral);
    auto pump=[&]{MSG msg{};int workspaceTestCount=0;while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){if(++workspaceTestCount>30000)throw std::runtime_error("Workspace test queue did not settle.");dispatchEditorMessage(msg);}};
    auto fixture=[&](BYTE red){Document d;d.id=newID();d.width=40;d.height=30;Layer l;l.id=newID();l.name=L"Workspace image";l.width=40;l.height=30;l.image=std::make_shared<Image>(40,30);std::fill(l.image->pixels.begin(),l.image->pixels.end(),solid(red,40,90));d.layers={l};d.active=0;return d;};
    check(workspaceName(app)==tr(L"Untitled")&&app.untitled==1,"initial empty document has the first untitled label");
    workspaceInstall(fixture(12),{},false,true);check(projectTabs.size()==1&&app.untitled==1&&workspaceName(app)==tr(L"Untitled"),"replacing the initial blank with an opened image reuses the first label");app.savedRevision=app.doc.revision;workspaceClose(0);
    workspaceInstall(fixture(13),{},false,false);check(app.untitled==2&&workspaceName(app)==std::wstring(tr(L"Untitled"))+L" 2","new canvas after initial blank receives second label");
    workspaceInstall(fixture(14),{},false,false);auto thirdSession=app.sessionID;check(app.untitled==3,"simultaneously open unnamed canvases have distinct labels");workspaceState(1).savedRevision=workspaceState(1).doc.revision;check(workspaceClose(1),"closing middle unnamed canvas succeeds");
    workspaceInstall(fixture(15),{},false,false);check(app.untitled==2&&workspaceState(1).untitled==3&&workspaceState(1).sessionID==thirdSession,"closing unnamed two makes its number available without renaming unnamed three");
    workspaceState(0).savedRevision=workspaceState(0).doc.revision;check(workspaceClose(0),"closing first unnamed canvas succeeds");workspaceInstall(fixture(16),{},false,false);check(app.untitled==1&&workspaceName(app)==tr(L"Untitled"),"first unnamed label becomes available after closing its canvas");
    workspaceInstall(fixture(17),fs::path(L"named.comp"),true,false);workspaceInstall(fixture(18),{},false,false);check(app.untitled==4,"named project does not occupy an unnamed number");
    while(projectTabs.size()>1){workspaceState(workspaceActive).savedRevision=workspaceState(workspaceActive).doc.revision;check(workspaceClose(workspaceActive),"numbering fixture tab closes");}app.savedRevision=app.doc.revision;workspaceClose(0);
    auto workspaceTestBase=app.smokePath.parent_path()/L"workspace-fixtures";fs::create_directories(workspaceTestBase);
    auto a=fixture(30),b=fixture(210);auto pa=workspaceTestBase/L"工程 A.comp",pb=workspaceTestBase/L"工程 B.comp",pc=workspaceTestBase/L"same-id-copy.comp";saveProject(a,pa);saveProject(b,pb);saveProject(a,pc);
    openPath(pa,false);check(projectTabs.size()==1&&!app.initialEmpty&&app.doc.id==a.id,"first successful project open reuses sole initial empty session");
    auto sessionA=app.sessionID;auto sourcePointer=app.active()->image;
    Document edit=app.doc;edit.layers[0].name=L"A independent";commit(edit);app.doc.pixelSelection=marqueeSelection({3,4,16,20},MarqueeShape::Rectangle,true,40,30);
    auto selectionA=app.doc.pixelSelection;app.color=RGB(1,2,3);app.brushDiameter=57;app.brushSmoothing=73;app.autoFit=false;app.zoom=2.5;app.panX=11;app.panY=-8;marquee.shape=MarqueeShape::Ellipse;marquee.document=app.doc.id;wand.tolerance=91;cloneSettings.aligned=false;cloneSource.set(app.doc.id,{7,8});healingMode=HealingMode::ContentAware;blurBrushRadius=13;
    openPath(pb,false);check(projectTabs.size()==2&&app.sessionID!=sessionA&&app.doc.id==b.id&&!app.history.canUndo(),"second project opens independent session without discarding unsaved first project");
    check(!app.doc.pixelSelection&&app.color!=RGB(1,2,3)&&app.brushDiameter==40,"new tab starts independent selection and brush palette");
    check(waitForDisplay()&&app.display->at(0,0).r==210,"new same-size project displays its own pixels");
    command(NewLayer);auto bCount=app.doc.layers.size();app.savedRevision=app.doc.revision;
    check(workspaceSelect(0)&&app.sessionID==sessionA&&app.active()->name==L"A independent"&&app.history.canUndo(),"switch restores dirty document and independent history");
    check(app.active()->image==sourcePointer&&app.doc.pixelSelection==selectionA&&app.zoom==2.5&&app.panX==11&&app.panY==-8,"switch preserves COW assets selection and exact manual viewport");
    check(app.color==RGB(1,2,3)&&app.brushDiameter==57&&app.brushSmoothing==73&&marquee.shape==MarqueeShape::Ellipse&&wand.tolerance==91,"palette brush marquee and wand options restore per session");
    check(!cloneSettings.aligned&&cloneSource.point&&cloneSource.point->x==7&&cloneSource.point->y==8&&blurBrushRadius==13,"clone source and retouch radius restore per session");
    check(text(ctl(BrushSize))==L"57"&&text(ctl(BrushSmoothing))==L"73.00","restored toolbar values match active session parameters");
    command(Undo);check(app.active()->name==a.layers[0].name,"undo changes only current session");command(Redo);workspaceSelect(1);check(app.doc.layers.size()==bCount,"other session survives undo and redo");
    openPath(pa/L"manifest.json",false);check(projectTabs.size()==2&&app.sessionID==sessionA&&app.active()->name==L"A independent","duplicate normalized manifest path activates unsaved live tab");
    check(workspacePathConflict(pb)&&!workspacePathConflict(pa),"save detects other open project path without rejecting its own");
    openPath(pc,false);check(projectTabs.size()==3&&app.doc.id==a.id&&app.sessionID!=sessionA,"file copy sharing Document.id still receives unique session identity");
    auto bad=workspaceTestBase/L"bad.comp";fs::create_directories(bad);std::ofstream(bad/L"manifest.json")<<"{";auto workspaceTestStable=app.sessionID;bool failed=false;try{openPath(bad,false);}catch(const std::exception&){failed=true;}check(failed&&projectTabs.size()==3&&app.sessionID==workspaceTestStable,"failed load creates no broken tab and preserves current editor");
    Document blank;blank.id=newID();blank.width=30;blank.height=20;workspaceInstall(blank,{},false,false);size_t blankIndex=workspaceActive;openPath(workspaceTestBase/L"工程 A.comp",false);check(projectTabs.size()==4&&workspaceState(blankIndex).doc.id==blank.id,"explicit new empty canvas is retained when another document opens");
    command(TransformControls);auto transformToken=app.handleEdit->token;check(!workspaceSelect(1)&&app.handleEdit&&app.handleEdit->token==transformToken,"pending transform prevents switching without silently committing");command(TransformCancel);
    command(RenameLayer);check(!workspaceSelect(1)&&layerRename.editor,"inline rename prevents tab switch without losing edit");finishLayerRename(false,false);
    app.doc.pixelSelection.reset();app.selection={};sync();command(CopyClipboard);
    Document later=app.doc;later.layers[0].name=L"Edited after Copy";commit(std::move(later));
    workspaceSelect(1);app.doc.pixelSelection.reset();app.history.clear();size_t beforePaste=app.doc.layers.size();command(PasteClipboard);
    check(app.doc.layers.size()==beforePaste+1&&app.active()->name==L"Edited after Copy","cross-tab paste reads live copied source after subsequent edits");
    check(app.active()->id!=a.layers[0].id&&app.doc.layers.back().id==app.active()->id&&app.selection.ids.size()==1,"cross-tab paste remaps IDs appends at top and selects copied root");
    command(Undo);check(app.doc.layers.size()==beforePaste&&!app.history.canUndo(),"cross-tab paste is exactly one undo step");command(Redo);
    workspaceSelect(0);check(app.active()->name==L"Edited after Copy"&&app.doc.layers.size()==1,"target paste undo and redo leave source untouched");
    // Actual layer-list gesture into a tab; native capture owns the drag.
    projectTabGeometry(ctl(1000));auto workspaceTestHit=std::find_if(projectTabHits.begin(),projectTabHits.end(),[&](const ProjectTabHit& h){return h.index!=workspaceActive;});
    size_t dragTarget=workspaceTestHit==projectTabHits.end()?workspaceActive:workspaceTestHit->index;auto targetBefore=workspaceState(dragTarget).doc.layers.size();
    if(workspaceTestHit!=projectTabHits.end()){
        POINT end{(workspaceTestHit->bounds.left+workspaceTestHit->bounds.right)/2,(workspaceTestHit->bounds.top+workspaceTestHit->bounds.bottom)/2};ClientToScreen(ctl(1000),&end);ScreenToClient(app.list,&end);
        RECT workspaceTestRow=layerListBodyRect(app.list,0);POINT start{app.u(65),(workspaceTestRow.top+workspaceTestRow.bottom)/2};SendMessage(app.list,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(start.x,start.y));SendMessage(app.list,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(end.x,end.y));SendMessage(app.list,WM_LBUTTONUP,0,MAKELPARAM(end.x,end.y));
        check(workspaceActive==dragTarget&&app.doc.layers.size()==targetBefore+1&&!chrome::layerDrag.pending,"native layer workspaceTestRow drag copies into target tab and releases capture");
    }else throw std::runtime_error("Workspace drag target was not visible.");
    // Old serials must never be accepted, even deliberately submitted after
    // the target tab was activated and already displayed.
    check(waitForDisplay(),"workspace settles before stale render injection");auto displayed=app.display;auto displaySerial=app.displaySerial;
    app.renderer->submit(app.renderFloor-1,a);
    auto until=GetTickCount64()+80;while(GetTickCount64()<until){pump();Sleep(1);}
    check(app.display==displayed&&app.displaySerial==displaySerial,"late old-session same-size render cannot replace active canvas");
    for(int i=0;i<10;++i){workspaceSelect(size_t(i%2));}check(waitForDisplay()&&std::memcmp(app.display->pixels.data(),composite(app.doc).pixels.data(),app.display->pixels.size()*sizeof(Pixel))==0,"rapid switching ends with exact active document composite");
    // Real close dialogs: bounded timer sends actual button clicks.
    static std::vector<int> answers;static int dialogs=0,ticks=0;static HWND answered=nullptr;
    auto timer=+[](HWND w,UINT,UINT_PTR id,DWORD){
        if(++ticks>100){KillTimer(w,id);auto popup=GetLastActivePopup(w);if(popup!=w)PostMessage(popup,WM_COMMAND,IDCANCEL,0);return;}
        auto popup=GetLastActivePopup(w);if(popup==w){answered=nullptr;return;}
        if(IsWindowVisible(popup)&&GetDlgItem(popup,IDYES)&&dialogs<int(answers.size())){int answer=answers[size_t(dialogs++)];SendMessage(GetDlgItem(popup,answer),BM_CLICK,0,0);answered=popup;}
    };
    auto respond=[&](std::vector<int> values,const std::function<bool()>& action){answers=std::move(values);dialogs=ticks=0;answered=nullptr;SetTimer(app.window,996,35,timer);bool result=action();KillTimer(app.window,996);check(dialogs==int(answers.size())&&ticks<=100,"native close confirmation receives each bounded save choice");return result;};
    workspaceSelect(0);app.doc.revision=app.nextRevision++;auto workspaceTestCount=projectTabs.size();auto kept=app.sessionID;
    workspaceState(1).doc.revision=app.nextRevision++;check(!respond({IDCANCEL},[&]{return workspaceClose(1);})&&workspaceActive==0&&app.sessionID==kept,"cancel background close restores original active tab");
    auto beforeFailurePath=app.path;auto blockedSave=workspaceTestBase/L"blocked-file";{std::ofstream block(blockedSave);block<<"test";}app.path=blockedSave/L"cannot.comp";bool saveFailed=false;
    check(!respond({IDYES},[&]{try{return workspaceClose(workspaceActive);}catch(const std::exception&){saveFailed=true;return false;}})&&saveFailed&&projectTabs.size()==workspaceTestCount&&app.sessionID==kept,"save failure during close retains live session and every tab");app.path=beforeFailurePath;
    check(!respond({IDCANCEL},[&]{return workspaceClose(workspaceActive);})&&projectTabs.size()==workspaceTestCount&&app.sessionID==kept,"cancel close retains dirty tab and all other sessions");
    app.path=workspaceTestBase/L"save-on-close.comp";auto saveID=app.doc.id;check(respond({IDYES},[&]{return workspaceClose(workspaceActive);})&&loadProject(workspaceTestBase/L"save-on-close.comp").id==saveID&&projectTabs.size()==workspaceTestCount-1,"save on close writes selected project before removing its tab");
    app.doc.revision=app.nextRevision++;check(respond({IDNO},[&]{return workspaceClose(workspaceActive);})&&projectTabs.size()==workspaceTestCount-2,"discard on close removes only selected tab");
    for(size_t i=0;i<projectTabs.size();++i)workspaceState(i).doc.revision=app.nextRevision++;
    workspaceTestCount=projectTabs.size();check(!respond({IDNO,IDCANCEL},[&]{return workspaceConfirmQuit();})&&projectTabs.size()==workspaceTestCount,"cancel midway through quit preserves every tab including earlier Don't Save decisions");
    for(size_t i=0;i<projectTabs.size();++i)workspaceState(i).savedRevision=workspaceState(i).doc.revision;
    while(projectTabs.size()>1)workspaceClose(workspaceActive);
    auto last=app.sessionID;check(workspaceClose(0)&&projectTabs.size()==1&&app.initialEmpty&&app.doc.layers.empty()&&app.sessionID!=last,"closing final tab creates a fresh initial empty session");
    auto priorEmpty=app.sessionID;auto idleOrdinal=app.untitled;auto idleRender=app.renderSerial;auto idleTitle=text(app.window);
    check(workspaceIdle(0)&&!workspaceCanClose(0)&&workspaceName(app)==tr(L"Untitled")&&(GetMenuState(editorMenu(),CloseProject,MF_BYCOMMAND)&MF_GRAYED),"last initial blank tab has unnumbered title and disabled close command");
    projectTabGeometry(ctl(1000));auto idleClose=projectTabHits.front().close;POINT idlePoint{(idleClose.left+idleClose.right)/2,(idleClose.top+idleClose.bottom)/2};
    for(int repeat=0;repeat<10;++repeat){SendMessage(ctl(1000),WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(idlePoint.x,idlePoint.y));SendMessage(ctl(1000),WM_LBUTTONUP,0,MAKELPARAM(idlePoint.x,idlePoint.y));command(CloseProject);}
    check(app.sessionID==priorEmpty&&app.untitled==idleOrdinal&&app.renderSerial==idleRender&&text(app.window)==idleTitle&&GetCapture()!=ctl(1000),"repeated native blank close clicks and commands do not replace session increment ordinal repaint canvas or capture mouse");
    BYTE closeKeys[256]{};closeKeys[VK_CONTROL]=0x80;SetKeyboardState(closeKeys);SetFocus(app.canvas);MSG closeKey{};closeKey.message=WM_KEYDOWN;closeKey.wParam='W';check(key(closeKey)&&app.sessionID==priorEmpty&&projectTabs.size()==1,"Ctrl W on idle blank is consumed without recreating a project");SetKeyboardState(neutral);
    check(workspaceConfirmQuit()&&app.sessionID==priorEmpty,"idle close protection still allows whole-window quit");
    auto idlePath=workspaceTestBase/L"empty-saved.comp";app.path=idlePath;save(false);check(!workspaceIdle(0)&&workspaceCanClose(0),"saved zero-layer project remains closeable");
    check(workspaceClose(0)&&workspaceIdle(0),"closing saved empty project returns to idle state");
    workspaceInstall(blank,{},false,false);check(projectTabs.size()==2&&workspaceCanClose(0),"idle tab remains closeable when another actual project exists");workspaceClose(0);
    check(!app.initialEmpty&&workspaceCanClose(0),"explicitly created blank canvas remains closeable");app.savedRevision=app.doc.revision;workspaceClose(0);
    command(NewLayer);check(!workspaceIdle(0)&&workspaceCanClose(0)&&!(GetMenuState(editorMenu(),CloseProject,MF_BYCOMMAND)&MF_GRAYED),"adding content reenables close button and menu");
    check(!respond({IDCANCEL},[&]{return workspaceClose(0);})&&!app.doc.layers.empty(),"content created from idle still receives unsaved close confirmation");app.savedRevision=app.doc.revision;
    SetKeyboardState(closeKeys);check(key(closeKey)&&workspaceIdle(0),"Ctrl W closes a real project back to idle");SetKeyboardState(neutral);
    POINT idleCursor{};GetCursorPos(&idleCursor);POINT idleScreen=idlePoint;ClientToScreen(ctl(1000),&idleScreen);SetCursorPos(idleScreen.x,idleScreen.y);
    check(projectTabTooltip()==tr(L"No project to close"),"disabled idle close explains standby state on hover");
    title();check(waitForDisplay(),"idle close screenshot waits for blank canvas");RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".idle-tab.png");SetCursorPos(idleCursor.x,idleCursor.y);
    // Native tab workspaceTestHit regions, reorder and cancel at varying widths.
    workspaceInstall(fixture(40),{},false,true);workspaceInstall(fixture(180),{},false,false);
    for(int i=0;i<4;++i)workspaceInstall(fixture(BYTE(60+i)),{},false,false);
    app.path=workspaceTestBase/L"很长的工程名字 & Long project name 🌈.comp";projectTabGeometry(ctl(1000));
    check(!projectHidden.empty()&&std::any_of(projectTabHits.begin(),projectTabHits.end(),[&](const ProjectTabHit& h){return h.index==workspaceActive;}),"native narrow strip shows active long Unicode tab and overflow control");
    auto expectedHidden=projectHidden.front();static int overflowTicks=0;overflowTicks=0;
    SetTimer(app.window,995,40,[](HWND w,UINT,UINT_PTR timerID,DWORD){if(++overflowTicks>50){EndMenu();KillTimer(w,timerID);return;}HWND popup=nullptr;for(;;){popup=FindWindowEx(nullptr,popup,L"#32768",nullptr);if(!popup)return;DWORD process=0;GetWindowThreadProcessId(popup,&process);if(process==GetCurrentProcessId()&&IsWindowVisible(popup))break;}PostMessage(popup,WM_KEYDOWN,VK_DOWN,0);PostMessage(popup,WM_KEYDOWN,VK_RETURN,0);KillTimer(w,timerID);});
    POINT overflowCursor{};GetCursorPos(&overflowCursor);SetCursorPos(2,2);int picked=projectOverflowMenu(ctl(1000));KillTimer(app.window,995);SetCursorPos(overflowCursor.x,overflowCursor.y);check(picked==int(expectedHidden),"native overflow popup resolves hidden project identity");check(workspaceSelect(size_t(picked)),"overflow choice activates hidden editor");
    auto orderID=app.sessionID;auto rev=app.doc.revision;workspaceReorder(workspaceActive,0);check(workspaceActive==0&&app.sessionID==orderID&&app.doc.revision==rev,"tab reorder preserves active identity and document revision");
    projectTabGeometry(ctl(1000));auto r=projectTabHits.front().bounds;POINT down{r.left+app.u(12),(r.top+r.bottom)/2};SendMessage(ctl(1000),WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(down.x,down.y));SendMessage(ctl(1000),WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(down.x+50,down.y));SendMessage(ctl(1000),WM_KEYDOWN,VK_ESCAPE,0);check(projectTabsGesture.pressed<0&&GetCapture()!=ctl(1000)&&app.sessionID==orderID,"native tab drag Escape releases capture without reordering");
    title();check(waitForDisplay(),"tab strip QA capture waits for correct active canvas");RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".project-tabs.png");
    // Source cache disappears when its editor is closed.
    app.doc.pixelSelection.reset();app.selection={};sync();command(CopyClipboard);auto sequence=app.clipboard->sequence();app.savedRevision=app.doc.revision;workspaceClose(workspaceActive);
    check(app.clipboard->sequence()==sequence&&!workspaceHasCopiedLayers(),"closing copied source invalidates live layer references without changing OS clipboard");
    recentProjects=workspaceOriginalRecents;persistRecentProjects();refreshRecentMenus();projectTabs=std::move(originalTabs);workspaceRestore(originalActive);SetKeyboardState(workspaceTestSavedkeys);requestRender();waitForDisplay();
}
