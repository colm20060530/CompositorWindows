#pragma once
// CompositorApp.swift starts at the visible desktop size and remembers the
// previous window. WINDOWPLACEMENT uses work-area coordinates for this window.
static fs::path editorPlacementFile(){
    auto path=app.settingsPath;
    path+=L".window";
    return path;
}
static void saveEditorPlacement(HWND window) noexcept {
    if(app.smoke)return;
    try{
        WINDOWPLACEMENT placement{sizeof(WINDOWPLACEMENT)};
        if(app.canvasOnly)placement=app.workspacePlacement;
        else if(!GetWindowPlacement(window,&placement))return;
        const RECT& rect=placement.rcNormalPosition;
        bool maximized=placement.showCmd==SW_SHOWMAXIMIZED||
            (placement.showCmd==SW_SHOWMINIMIZED&&(placement.flags&WPF_RESTORETOMAXIMIZED));
        auto file=editorPlacementFile();
        auto temp=file;
        temp+=L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
        std::ofstream out(temp,std::ios::trunc);
        if(!out)return;
        out<<"v1 "<<rect.left<<' '<<rect.top<<' '<<rect.right<<' '<<rect.bottom<<' '<<maximized<<'\n';
        out.close();
        if(!out||!MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            DeleteFileW(temp.c_str());
    }catch(...){/* A read-only portable directory must not block closing. */}
}
static bool readEditorPlacement(WINDOWPLACEMENT& placement){
    std::error_code error;
    auto file=editorPlacementFile();
    if(fs::file_size(file,error)>128||error)return false;
    std::ifstream in(file);
    std::string version;
    RECT rect{};
    int maximized=0;
    if(!(in>>version>>rect.left>>rect.top>>rect.right>>rect.bottom>>maximized)||
       version!="v1"||(maximized!=0&&maximized!=1))return false;
    in>>std::ws;
    if(!in.eof())return false;
    for(LONG value:{rect.left,rect.top,rect.right,rect.bottom})
        if(value < -100000||value > 100000)return false;
    if(rect.right<=rect.left||rect.bottom<=rect.top)return false;
    MONITORINFO monitor{sizeof(monitor)};
    if(!GetMonitorInfo(MonitorFromRect(&rect,MONITOR_DEFAULTTONEAREST),&monitor))return false;
    LONG left=monitor.rcMonitor.left,top=monitor.rcMonitor.top;
    LONG width=monitor.rcWork.right-monitor.rcWork.left;
    LONG height=monitor.rcWork.bottom-monitor.rcWork.top;
    LONG w=std::min(width,std::max<LONG>(app.u(900),rect.right-rect.left));
    LONG h=std::min(height,std::max<LONG>(app.u(560),rect.bottom-rect.top));
    LONG x=std::clamp(rect.left,left,left+width-w);
    LONG y=std::clamp(rect.top,top,top+height-h);
    placement.rcNormalPosition={x,y,x+w,y+h};
    placement.showCmd=maximized?SW_SHOWMAXIMIZED:SW_SHOWNORMAL;
    return true;
}
static void showEditorWindow(HWND window,int requested){
    if(app.smoke||(requested!=SW_SHOWNORMAL&&requested!=SW_SHOWDEFAULT&&requested!=SW_SHOW)){
        ShowWindow(window,requested);
        return;
    }
    WINDOWPLACEMENT placement{sizeof(WINDOWPLACEMENT)};
    bool restored=readEditorPlacement(placement);
    // Keep the first resized frame private until all native children have
    // received their dark theme and painted at the final client size.
    using Attribute=HRESULT(WINAPI*)(HWND,DWORD,LPCVOID,DWORD);
    using Flush=HRESULT(WINAPI*)();
    HMODULE dwm=LoadLibraryExW(L"dwmapi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    auto attribute=dwm?reinterpret_cast<Attribute>(GetProcAddress(dwm,"DwmSetWindowAttribute")):nullptr;
    auto flush=dwm?reinterpret_cast<Flush>(GetProcAddress(dwm,"DwmFlush")):nullptr;
    constexpr DWORD cloak=13;
    BOOL hidden=TRUE;
    const bool cloaked=attribute&&SUCCEEDED(attribute(window,cloak,&hidden,sizeof(hidden)));
    if(!restored||!SetWindowPlacement(window,&placement))ShowWindow(window,SW_SHOWMAXIMIZED);
    RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_FRAME|RDW_ALLCHILDREN|RDW_UPDATENOW);
    GdiFlush();
    if(cloaked){
        if(flush)flush();
        hidden=FALSE;
        attribute(window,cloak,&hidden,sizeof(hidden));
    }
    if(dwm)FreeLibrary(dwm);
}
