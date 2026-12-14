// RawDevelopSheet.swift interaction port; rendering is the Windows replacement.
#include "raw_import.h"
#include "raw_sources.h"
#include "raw_preview_surface.h"
constexpr UINT RawDevelopReady=WM_APP+77;
struct RawDevelopMetrics {uint64_t inputs=0,paints=0,heldPaints=0,latest=0,statusChanges=0,importChanges=0;std::vector<double> latency,heldLatency,heldGaps;bool full=false,canceled=false;};
struct RawDevelopDialog {
    HWND window=nullptr;std::unique_ptr<RawDevelopWorker> worker;
    bool reportInitialFailure=false;
    RawDevelopWorker::Clock::time_point visibleRequestedAt{},lastHeldPaint{};
    RawPreviewSurface surface;bool canImport=false;
    RawDevelopRequest settings;std::optional<Image> preview,result;RawWhiteBalanceModel calibration;
    uint64_t generation=0,visible=0,painted=0,requestedAt=0,changedAt=0;
    bool done=false,confirming=false,canceling=false,refine=false,initialized=false,tracking=false,valid=false;
    std::future<void> stopped;std::exception_ptr failure;RawDevelopMetrics metrics;
};
static RawDevelopMetrics lastRawDevelopMetrics;
static fs::path rawDevelopQAPath;
static std::function<void(RawDevelopDialog&)> rawDevelopInspector;
static void rawDevelopText(HWND w,int id,const wchar_t* value){if(text(GetDlgItem(w,id))!=value)SetDlgItemText(w,id,value);}
static void rawDevelopStatus(RawDevelopDialog& f,const wchar_t* value){if(text(GetDlgItem(f.window,230))!=value){++f.metrics.statusChanges;SetDlgItemText(f.window,230,value);}}
static void rawDevelopImportEnabled(RawDevelopDialog& f,bool enabled){if(bool(IsWindowEnabled(GetDlgItem(f.window,IDOK)))!=enabled){++f.metrics.importChanges;EnableWindow(GetDlgItem(f.window,IDOK),enabled);}}
static void rawDevelopLabels(RawDevelopDialog& f){
    wchar_t value[96];swprintf_s(value,L"%.2f EV",f.settings.raw.exposure);rawDevelopText(f.window,220,value);
    for(int i=0;i<2;++i){if(f.settings.raw.temperatureTint){auto p=*f.settings.raw.temperatureTint;swprintf_s(value,i==0?L"%.0f K":L"%.0f",i==0?p.temperature:p.tint);}else wcscpy_s(value,tr(L"As shot"));rawDevelopText(f.window,221+i,value);}
    swprintf_s(value,L"%.2f",f.settings.boost);rawDevelopText(f.window,223,value);
}
static void rawDevelopRequest(RawDevelopDialog& f,bool draft,bool full=false){
    f.settings.raw.limit=full?0:800;f.settings.raw.draft=draft;
    f.generation=f.worker->request(f.settings);f.requestedAt=GetTickCount64();f.valid=false;
    if(!draft||!f.preview){f.canImport=false;rawDevelopImportEnabled(f,false);}
    rawDevelopStatus(f,tr(full?L"Developing original size...":draft&&f.preview?L"Fast preview":L"Updating RAW preview..."));
}
static void rawDevelopCancel(RawDevelopDialog& f){
    if(f.canceling||f.done)return;f.canceling=true;f.metrics.canceled=true;
    rawDevelopStatus(f,tr(L"Canceling..."));rawDevelopImportEnabled(f,false);
    f.stopped=std::async(std::launch::async,[&f]{f.worker->stop();});
}
static LRESULT CALLBACK RawDevelopProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto f=reinterpret_cast<RawDevelopDialog*>(GetWindowLongPtr(w,GWLP_USERDATA));
    if(m==WM_NCCREATE){f=static_cast<RawDevelopDialog*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);f->window=w;SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(f));}
    if(!f)return DefWindowProc(w,m,wp,lp);
    try{switch(m){
    case WM_CREATE:{
        darkFrame(w);
        auto add=[&](const wchar_t* cls,const wchar_t* label,int id,int x,int y,int width,int height,DWORD style=0){
            HWND c=CreateWindowEx(0,cls,tr(label),WS_CHILD|WS_VISIBLE|style,app.u(x),app.u(y),app.u(width),app.u(height),w,HMENU(INT_PTR(id)),app.instance,nullptr);SendMessage(c,WM_SETFONT,WPARAM(app.font),TRUE);return c;};
        auto preview=add(L"STATIC",L"",200,20,16,640,335,SS_OWNERDRAW);SetWindowSubclass(preview,RawPreviewSurfaceProc,1,0);
        const wchar_t* labels[]={L"Exposure",L"Temperature",L"Tint",L"Boost (Windows)"};
        const int lows[]={-300,2000,-150,0},highs[]={300,12000,150,100},defaults[]={0,5000,0,100};
        for(int i=0;i<4;++i){add(L"STATIC",labels[i],240+i,20,370+i*40,140,28);auto track=add(TRACKBAR_CLASS,L"",210+i,162,363+i*40,370,34,TBS_HORZ|TBS_NOTICKS|WS_TABSTOP);SetWindowTheme(track,L"",L"");SendMessage(track,TBM_SETRANGE,TRUE,MAKELPARAM(lows[i],highs[i]));SendMessage(track,TBM_SETPOS,TRUE,defaults[i]);add(L"STATIC",L"",220+i,542,370+i*40,118,28,SS_RIGHT);if(i==1||i==2)EnableWindow(track,FALSE);}
        add(L"STATIC",L"Fast preview while dragging; refines after stopping.",231,20,530,640,24);
        add(L"STATIC",L"Updating RAW preview...",230,20,558,640,40);
        add(L"BUTTON",L"Reset",202,20,610,120,34,BS_OWNERDRAW|WS_TABSTOP);
        add(L"BUTTON",L"Cancel",IDCANCEL,400,610,120,34,BS_OWNERDRAW|WS_TABSTOP);
        add(L"BUTTON",L"Import",IDOK,540,610,120,34,BS_OWNERDRAW|WS_TABSTOP);
        dialogButtonFooter(w,app.dpi,660,610,34);rawDevelopLabels(*f);SetTimer(w,1,16,nullptr);return 0;}
    case WM_HSCROLL:{
        if(f->confirming||f->canceling||!lp)return 0;
        int id=GetDlgCtrlID(HWND(lp));if(id<210||id>213)return 0;
        f->tracking=LOWORD(wp)==TB_THUMBTRACK;
        if(LOWORD(wp)==TB_ENDTRACK){f->tracking=false;f->changedAt=0;return 0;}
        int position=int(SendMessage(HWND(lp),TBM_GETPOS,0,0));
        if(id==210)f->settings.raw.exposure=position/100.;
        else if(id==213)f->settings.boost=position/100.;
        else {if(!f->calibration.supported())return 0;f->settings.raw.temperatureTint=RawTemperatureTint{double(SendDlgItemMessage(w,211,TBM_GETPOS,0,0)),double(SendDlgItemMessage(w,212,TBM_GETPOS,0,0))};}
        rawDevelopLabels(*f);f->changedAt=GetTickCount64();f->refine=true;++f->metrics.inputs;rawDevelopRequest(*f,true);return 0;}
    case WM_COMMAND:{
        int id=LOWORD(wp);if(id==IDCANCEL){rawDevelopCancel(*f);return 0;}if(f->confirming||f->canceling)return 0;
        if(id==202){f->settings=RawDevelopRequest{};SendDlgItemMessage(w,210,TBM_SETPOS,TRUE,0);SendDlgItemMessage(w,213,TBM_SETPOS,TRUE,100);
            auto shot=f->calibration.asShot().value_or(RawTemperatureTint{});SendDlgItemMessage(w,211,TBM_SETPOS,TRUE,LPARAM(std::clamp(std::lround(shot.temperature),2000L,12000L)));SendDlgItemMessage(w,212,TBM_SETPOS,TRUE,LPARAM(std::clamp(std::lround(shot.tint),-150L,150L)));
            rawDevelopLabels(*f);f->refine=false;rawDevelopRequest(*f,false);return 0;}
        if(id==IDOK&&f->canImport){f->confirming=true;f->refine=false;for(int i=210;i<=213;++i)EnableWindow(GetDlgItem(w,i),FALSE);EnableWindow(GetDlgItem(w,202),FALSE);rawDevelopRequest(*f,false,true);}return 0;}
    case WM_CLOSE:rawDevelopCancel(*f);return 0;
    case RawDevelopReady:case WM_TIMER:{
        if(wp!=1)break;
        if(f->canceling){if(f->stopped.valid()&&f->stopped.wait_for(std::chrono::milliseconds(0))==std::future_status::ready){f->stopped.get();f->done=true;}return 0;}
        if(auto result=f->worker->poll()){
            if(result->generation<=f->visible)return 0;
            if(result->generation!=f->generation&&(!result->output||!result->output->draft||!f->settings.raw.draft||f->confirming))return 0;
            if(result->error){
                if(f->reportInitialFailure&&!f->initialized){f->failure=result->error;f->done=true;return 0;}
                f->valid=false;f->canImport=false;rawDevelopImportEnabled(*f,false);f->refine=false;
                try{std::rethrow_exception(result->error);}catch(const std::exception& e){rawDevelopStatus(*f,translatedError(e.what()).c_str());}
                if(f->confirming){f->confirming=false;EnableWindow(GetDlgItem(w,202),TRUE);for(int i=210;i<=213;++i)EnableWindow(GetDlgItem(w,i),(i==210||i==213)||f->calibration.supported());}
                return 0;
            }
            if(result->output){
                if(f->confirming){f->result=std::move(result->output->image);f->metrics.full=true;f->done=true;return 0;}
                f->preview=std::move(result->output->image);f->calibration=result->output->whiteBalance;f->visible=result->generation;f->visibleRequestedAt=result->requestedAt;f->valid=result->generation==f->generation;
                if(!f->initialized){f->initialized=true;auto shot=f->calibration.asShot().value_or(RawTemperatureTint{});SendDlgItemMessage(w,211,TBM_SETPOS,TRUE,LPARAM(std::clamp(std::lround(shot.temperature),2000L,12000L)));SendDlgItemMessage(w,212,TBM_SETPOS,TRUE,LPARAM(std::clamp(std::lround(shot.tint),-150L,150L)));f->refine=result->output->draft;}
                EnableWindow(GetDlgItem(w,211),f->calibration.supported());EnableWindow(GetDlgItem(w,212),f->calibration.supported());f->canImport=true;rawDevelopImportEnabled(*f,true);
                rawDevelopStatus(*f,tr(result->output->draft?L"Fast preview":L"Refined preview"));
                rawDevelopText(w,231,tr(f->calibration.supported()?L"Fast preview while dragging; refines after stopping.":L"Camera calibration unavailable: using as-shot white balance."));
                RedrawWindow(GetDlgItem(w,200),nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
            }
        }
        if(f->refine&&f->preview&&!f->tracking&&GetTickCount64()-f->changedAt>=250){f->refine=false;rawDevelopRequest(*f,false);}
        return 0;}
    case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
        if(d.CtlID!=200){chrome::drawButton(d);return TRUE;}
        int width=d.rcItem.right-d.rcItem.left,height=d.rcItem.bottom-d.rcItem.top;
        f->surface.compose(d.hDC,width,height,f->preview?&*f->preview:nullptr);
        f->surface.present(d.hDC,d.rcItem.left,d.rcItem.top);
        if(f->preview){
            if(f->painted!=f->visible){f->painted=f->visible;++f->metrics.paints;f->metrics.latest=f->visible;auto now=RawDevelopWorker::Clock::now();double latency=std::chrono::duration<double,std::milli>(now-f->visibleRequestedAt).count();f->metrics.latency.push_back(latency);if(f->tracking&&GetCapture()){++f->metrics.heldPaints;f->metrics.heldLatency.push_back(latency);if(f->lastHeldPaint.time_since_epoch().count())f->metrics.heldGaps.push_back(std::chrono::duration<double,std::milli>(now-f->lastHeldPaint).count());f->lastHeldPaint=now;}else f->lastHeldPaint={};}
        }return TRUE;}
    case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:{SetTextColor(HDC(wp),RGB(225,225,225));SetBkColor(HDC(wp),RGB(40,40,40));return LRESULT(app.panelBrush);}
    }return DefWindowProc(w,m,wp,lp);
    }catch(...){f->failure=std::current_exception();rawDevelopCancel(*f);return 0;}
}
static std::optional<Image> showRawDevelop(const fs::path& path,std::shared_ptr<const std::vector<uint8_t>> encoded={}){
    prepareRawSources();
    RawDevelopDialog f;
    f.reportInitialFailure=bool(encoded);
    f.worker=makeRawDevelopWorker(encoded?RawDevelopSource(std::move(encoded)):RawDevelopSource(path));
    WNDCLASS wc{};wc.lpfnWndProc=RawDevelopProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorRawDevelop";wc.hbrBackground=app.panelBrush;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=HICON(GetClassLongPtr(app.window,GCLP_HICON));RegisterClass(&wc);
    RECT parent;GetWindowRect(app.window,&parent);RECT size{0,0,app.u(680),app.u(665)};AdjustWindowRectEx(&size,WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,FALSE,WS_EX_DLGMODALFRAME);
    std::wstring caption=std::wstring(tr(L"Develop RAW"))+L" — "+path.filename().wstring();
    HWND window=CreateWindowEx(WS_EX_DLGMODALFRAME,wc.lpszClassName,caption.c_str(),WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,(parent.left+parent.right-size.right+size.left)/2,std::max(0L,(parent.top+parent.bottom-size.bottom+size.top)/2),size.right-size.left,size.bottom-size.top,app.window,nullptr,app.instance,&f);
    if(!window)throw std::runtime_error("Cannot open dialog.");
    bool enabled=IsWindowEnabled(app.window)!=FALSE,busy=app.pixelMoveBusy,closeOwner=false;app.pixelMoveBusy=true;EnableWindow(app.window,FALSE);ShowWindow(window,SW_SHOW);SetFocus(GetDlgItem(window,210));
    auto close=[&]{if(f.stopped.valid())f.stopped.wait();f.worker->stop();lastRawDevelopMetrics=f.metrics;DestroyWindow(window);app.pixelMoveBusy=busy;EnableWindow(app.window,enabled);SetActiveWindow(app.window);SetFocus(app.canvas);if(closeOwner)PostMessage(app.window,WM_CLOSE,0,0);};
    try{f.worker->setReady([window]{PostMessage(window,RawDevelopReady,1,0);});rawDevelopRequest(f,true);if(rawDevelopInspector)rawDevelopInspector(f);
        MSG msg{};while(!f.done){int got=GetMessage(&msg,nullptr,0,0);if(got<=0){if(!got)PostQuitMessage(int(msg.wParam));break;}
            if(msg.hwnd==app.window&&(msg.message==WM_CLOSE||(msg.message==WM_SYSCOMMAND&&(msg.wParam&0xfff0)==SC_CLOSE))){closeOwner=true;rawDevelopCancel(f);continue;}
            if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE){rawDevelopCancel(f);continue;}
            if(msg.message==WM_KEYDOWN&&msg.wParam==VK_RETURN){SendMessage(window,WM_COMMAND,IDOK,0);continue;}
            if(!IsDialogMessage(window,&msg)){TranslateMessage(&msg);DispatchMessage(&msg);}}
        close();if(f.failure)std::rethrow_exception(f.failure);return std::move(f.result);
    }catch(...){if(IsWindow(window))close();throw;}
}
