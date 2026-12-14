{
    HWND opacityRefreshControl=ctl(Opacity);RECT opacityRefreshBounds{};GetClientRect(opacityRefreshControl,&opacityRefreshBounds);
    HDC opacityRefreshScreen=GetDC(opacityRefreshControl),opacityRefreshMemory=CreateCompatibleDC(opacityRefreshScreen);
    HBITMAP opacityRefreshBitmap=CreateCompatibleBitmap(opacityRefreshScreen,opacityRefreshBounds.right,opacityRefreshBounds.bottom);auto opacityRefreshOld=SelectObject(opacityRefreshMemory,opacityRefreshBitmap);
    struct OpacityPaintCleanup {HWND window;HDC screen,memory;HBITMAP bitmap;HGDIOBJ old;~OpacityPaintCleanup(){SelectObject(memory,old);DeleteObject(bitmap);DeleteDC(memory);ReleaseDC(window,screen);}} opacityPaintCleanup{opacityRefreshControl,opacityRefreshScreen,opacityRefreshMemory,opacityRefreshBitmap,opacityRefreshOld};
    chrome::fillRect(opacityRefreshMemory,opacityRefreshBounds,RGB(71,22,93));
    auto opacityErase=SendMessage(opacityRefreshControl,WM_ERASEBKGND,WPARAM(opacityRefreshMemory),0);
    check(opacityErase==1&&GetPixel(opacityRefreshMemory,1,1)==RGB(71,22,93)&&GetPixel(opacityRefreshMemory,opacityRefreshBounds.right/2,opacityRefreshBounds.bottom/2)==RGB(71,22,93),"opacity standalone erase preserves previous frame instead of painting native white background");
    SetFocus(app.list);SendMessage(opacityRefreshControl,WM_PRINTCLIENT,WPARAM(opacityRefreshMemory),PRF_CLIENT|PRF_ERASEBKGND);
    RECT opacityRefreshThumb{};SendMessage(opacityRefreshControl,TBM_GETTHUMBRECT,0,LPARAM(&opacityRefreshThumb));
    check(GetPixel(opacityRefreshMemory,1,1)==chrome::panel&&GetPixel(opacityRefreshMemory,(opacityRefreshThumb.left+opacityRefreshThumb.right)/2,(opacityRefreshThumb.top+opacityRefreshThumb.bottom)/2)==RGB(100,165,231),"opacity print paints complete dark background and enabled blue thumb");
    struct OpacityRefreshProbe {int positions=0;bool immediate=false;};OpacityRefreshProbe opacityRefreshProbe;
    auto opacityRefreshSpy=+[](HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data)->LRESULT{auto& probe=*reinterpret_cast<OpacityRefreshProbe*>(data);if(m==TBM_SETPOS){++probe.positions;probe.immediate|=wp!=0;}return DefSubclassProc(w,m,wp,lp);};
    SetWindowSubclass(opacityRefreshControl,opacityRefreshSpy,83,reinterpret_cast<DWORD_PTR>(&opacityRefreshProbe));
    struct OpacitySpyCleanup {HWND window;SUBCLASSPROC proc;~OpacitySpyCleanup(){RemoveWindowSubclass(window,proc,83);}} opacitySpyCleanup{opacityRefreshControl,opacityRefreshSpy};
    for(int i=0;i<6;++i){refreshMouse(WM_LBUTTONDOWN,65);refreshMouse(WM_LBUTTONUP,65);refreshMouse(WM_LBUTTONDBLCLK,65);refreshMouse(WM_LBUTTONUP,65);}
    check(opacityRefreshProbe.positions==0,"repeated folder rename double-click leaves unchanged opacity thumb alone");
    // A stale displayed position must update, but cannot trigger native immediate erase.
    SendMessage(opacityRefreshControl,TBM_SETPOS,FALSE,17);opacityRefreshProbe={};sync();
    check(opacityRefreshProbe.positions==1&&!opacityRefreshProbe.immediate&&SendMessage(opacityRefreshControl,TBM_GETPOS,0,0)==int(app.active()->opacity*100),"inspector synchronizes changed opacity once with repaint disabled");
    EnableWindow(opacityRefreshControl,FALSE);SendMessage(opacityRefreshControl,WM_PRINTCLIENT,WPARAM(opacityRefreshMemory),PRF_CLIENT);
    SendMessage(opacityRefreshControl,TBM_GETTHUMBRECT,0,LPARAM(&opacityRefreshThumb));
    check(GetPixel(opacityRefreshMemory,1,1)==chrome::panel&&GetPixel(opacityRefreshMemory,(opacityRefreshThumb.left+opacityRefreshThumb.right)/2,(opacityRefreshThumb.top+opacityRefreshThumb.bottom)/2)==chrome::muted,"disabled opacity slider retains dark background and muted thumb");EnableWindow(opacityRefreshControl,TRUE);
    RedrawWindow(opacityRefreshControl,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_UPDATENOW);SendMessage(opacityRefreshControl,WM_ERASEBKGND,WPARAM(opacityRefreshScreen),0);
    check(GetPixel(opacityRefreshScreen,1,1)==chrome::panel,"actual slider remains dark even between erase and paint events");
    DWORD opacityRefreshGDI=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);for(int i=0;i<20;++i)RedrawWindow(opacityRefreshControl,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_UPDATENOW);
    check(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=opacityRefreshGDI,"repeated opacity buffered paints release GDI bitmap and DC resources");
}
