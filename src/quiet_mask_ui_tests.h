{
    const auto quietDocument=app.doc;const auto quietSelection=app.selection;const auto quietTarget=app.maskTarget;int quietTool=app.tool;bool quietAlone=app.viewsMaskAlone;
    Document quietFixture;quietFixture.id=newID();quietFixture.width=128;quietFixture.height=96;quietFixture.active=0;
    Layer quietPhoto;quietPhoto.id=newID();quietPhoto.name=L"Quiet mask fixture";quietPhoto.width=128;quietPhoto.height=96;quietPhoto.image=std::make_shared<Image>(128,96);std::fill(quietPhoto.image->pixels.begin(),quietPhoto.image->pixels.end(),solid(70,120,190));quietFixture.layers={quietPhoto};
    auto outline=marqueeSelection({20,15,90,75},MarqueeShape::Rectangle,false,128,96);
    auto quietReset=[&]{app.doc=quietFixture;app.selection={};app.maskTarget.clear();app.viewsMaskAlone=false;app.history.clear();app.tool=ShapeTool;app.doc.pixelSelection=outline;app.pixelMoveBusy=false;sync();SetFocus(app.canvas);};
    quietReset();static int quietProgressCreated=0;quietProgressCreated=0;
    HHOOK hook=SetWindowsHookEx(WH_CBT,[](int code,WPARAM wp,LPARAM lp)->LRESULT{if(code==HCBT_CREATEWND){wchar_t cls[64]{};GetClassName(HWND(wp),cls,64);if(!wcscmp(cls,L"CompositorImageSheet"))++quietProgressCreated;}return CallNextHookEx(nullptr,code,wp,lp);},nullptr,GetCurrentThreadId());
    check(hook!=nullptr,"quiet mask regression installs same-thread progress-window creation observer");
    struct QuietProbe{HWND focus=nullptr;ULONGLONG start=0;std::atomic<bool> release{false};int ticks=0,mode=0;bool stable=true,progress=false,sent=false;};
    QuietProbe probe;WNDCLASS cls{};cls.hInstance=app.instance;cls.lpszClassName=L"CompositorQuietMaskProbe";
    cls.lpfnWndProc=[](HWND w,UINT m,WPARAM wp,LPARAM lp)->LRESULT{
        if(m==WM_NCCREATE)SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams));
        auto p=reinterpret_cast<QuietProbe*>(GetWindowLongPtr(w,GWLP_USERDATA));
        if(m==WM_TIMER&&p){++p->ticks;p->stable&=app.pixelMoveBusy&&IsWindowEnabled(app.window)&&GetFocus()==p->focus;
            p->progress|=app.notice==L"Processing image. Press Esc to cancel.";auto elapsed=GetTickCount64()-p->start;
            if(!p->sent&&elapsed>=32){p->sent=true;if(p->mode==1)PostMessage(app.window,WM_KEYDOWN,VK_ESCAPE,0);else if(p->mode==2)++app.doc.revision;
                else{PostMessage(ctl(Name),WM_CHAR,'X',0);PostMessage(app.list,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(app.u(15),app.u(30)));PostMessage(app.list,WM_LBUTTONUP,0,MAKELPARAM(app.u(15),app.u(30)));PostMessage(app.window,WM_COMMAND,AddLayerMask,0);}}
            if(elapsed>=360)p->release.store(true);return 0;
        }return DefWindowProc(w,m,wp,lp);
    };RegisterClass(&cls);HWND probeWindow=CreateWindow(cls.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,app.instance,&probe);
    struct QuietProbeCleanup{HWND window;HHOOK hook;~QuietProbeCleanup(){if(window){KillTimer(window,1);DestroyWindow(window);}if(hook)UnhookWindowsHookEx(hook);}} cleanup{probeWindow,hook};
    if(!probeWindow)throw std::runtime_error("Cannot create mask regression probe.");
    auto beginProbe=[&](int mode){probe.focus=GetFocus();probe.start=GetTickCount64();probe.release.store(false);probe.ticks=0;probe.mode=mode;probe.stable=true;probe.progress=false;probe.sent=false;SetTimer(probeWindow,1,16,nullptr);};
    auto endProbe=[&]{KillTimer(probeWindow,1);};
    app.notice=L"Shape help";const auto originalName=text(ctl(Name));const auto originalRevision=app.doc.revision;DWORD workerThread=0;
    beginProbe(0);auto success=runQuietSelectionTask([&](const std::atomic<bool>* stop){workerThread=GetCurrentThreadId();const auto deadline=GetTickCount64()+5000;while(!probe.release.load()){selectionOperationCanceled(stop);if(GetTickCount64()>deadline)throw std::runtime_error("Quiet mask timer timed out.");Sleep(1);}return outline;});endProbe();
    check(success&&*success==outline&&workerThread!=GetCurrentThreadId(),"quiet selection compute runs on worker and returns exact result");
    check(probe.ticks>=3&&probe.stable&&probe.progress&&quietProgressCreated==0,"slow mask processing keeps editor enabled focus stable timers live and creates zero progress windows");
    check(!app.pixelMoveBusy&&app.notice==L"Shape help","quiet worker restores busy state and original status after completion");
    check(text(ctl(Name))==originalName&&app.doc.revision==originalRevision&&app.doc.layers[0].visible&&!app.doc.layers[0].mask&&app.doc.pixelSelection==outline&&!app.history.canUndo(),"queued list clicks text and commands cannot edit document under selection worker");
    beginProbe(1);auto canceled=runQuietSelectionTask([&](const std::atomic<bool>* stop){const auto deadline=GetTickCount64()+5000;while(!stop->load()){if(GetTickCount64()>deadline)throw std::runtime_error("Quiet mask cancel timed out.");Sleep(1);}selectionOperationCanceled(stop);return outline;});endProbe();
    check(!canceled&&!app.pixelMoveBusy&&probe.stable&&quietProgressCreated==0,"Escape cancels slow selection worker without opening or activating a dialog");
    check(app.doc.pixelSelection==outline&&app.doc.revision==originalRevision&&!app.history.canUndo()&&!maskSelected(),"canceled quiet worker preserves selection mask target revision and history");
    bool failure=false;try{runQuietSelectionTask([](const std::atomic<bool>*)->PixelSelectionPtr{throw std::runtime_error("Expected quiet worker failure.");});}catch(const std::exception&){failure=true;}
    check(failure&&!app.pixelMoveBusy&&IsWindowEnabled(app.window)&&app.notice==L"Shape help","quiet worker failure restores editor and propagates actual error");
    bool nestedStarted=false;app.pixelMoveBusy=true;auto nested=runQuietSelectionTask([&](const std::atomic<bool>*){nestedStarted=true;return outline;});check(!nested&&!nestedStarted&&app.pixelMoveBusy,"nested quiet image task is refused without clearing existing busy owner");app.pixelMoveBusy=false;
    beginProbe(2);bool stale=false;try{runQuietSelectionTask([&](const std::atomic<bool>* stop){const auto deadline=GetTickCount64()+5000;while(!probe.release.load()){selectionOperationCanceled(stop);if(GetTickCount64()>deadline)throw std::runtime_error("Quiet mask stale probe timed out.");Sleep(1);}return outline;});}catch(const std::exception&){stale=true;}endProbe();check(stale&&!app.pixelMoveBusy&&!app.history.canUndo(),"quiet worker rejects result after document revision changes");
    quietReset();SendMessage(ctl(AddLayerMask),BM_CLICK,0,0);
    check(maskSelected()&&app.active()->mask&&app.active()->mask->at(40,40)==255&&app.active()->mask->at(0,0)==0&&!app.doc.pixelSelection&&quietProgressCreated==0,"shape-tool footer selection mask creation uses quiet worker and actual mask pixels");command(Undo);
    check(!app.active()->mask&&app.doc.pixelSelection==outline&&!app.history.canUndo(),"quiet footer mask and consumed selection undo together");
    quietReset();command(LoadLayerSelection);check(app.doc.pixelSelection&&app.doc.pixelSelection->contains(10,10)&&quietProgressCreated==0&&!app.pixelMoveBusy,"layer alpha selection loading uses quiet worker without popup");
    quietReset();command(LayerViaCopy);check(app.doc.layers.size()==2&&app.active()->image->width==70&&quietProgressCreated==0&&!app.pixelMoveBusy,"selection-to-layer copy uses quiet worker without popup");
    app.doc=quietDocument;app.selection=quietSelection;app.maskTarget=quietTarget;app.viewsMaskAlone=quietAlone;app.tool=quietTool;app.history.clear();sync();fit();requestRender();waitForDisplay();
}
