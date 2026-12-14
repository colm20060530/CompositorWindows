{
    auto fitDocument=app.doc;auto fitTarget=app.maskTarget;bool fitWasAuto=app.autoFit;double fitOldZoom=app.zoom,fitOldX=app.panX,fitOldY=app.panY;
    WINDOWPLACEMENT fitPlacement{sizeof(fitPlacement)};GetWindowPlacement(app.window,&fitPlacement);ShowWindow(app.window,SW_RESTORE);
    app.doc.width=1280;app.doc.height=800;fit();auto fitRevision=app.doc.revision;auto fitPixels=app.active()?app.active()->image:nullptr;
    auto expectedFit=[](){RECT area;GetClientRect(app.canvas,&area);double inset=effectiveRulers()?app.u(18):0;return fitZoom(area.right-inset,area.bottom-inset,app.doc.width,app.doc.height,app.dpi);};
    auto fitted=[&]{return app.autoFit&&std::abs(app.zoom-expectedFit())<1e-10&&app.panX==0&&app.panY==0;};
    ShowWindow(app.window,SW_MAXIMIZE);check(IsZoomed(app.window)&&fitted(),"maximizing automatically fits the current canvas without clicking Fit");
    ShowWindow(app.window,SW_RESTORE);check(!IsZoomed(app.window)&&fitted(),"restoring window recomputes fit for smaller viewport");
    RECT fitRect;GetWindowRect(app.window,&fitRect);SetWindowPos(app.window,nullptr,0,0,fitRect.right-fitRect.left+80,fitRect.bottom-fitRect.top+40,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);check(fitted(),"ordinary window resize keeps automatic fit");
    int fitPanel=app.panelWidth;app.panelWidth=std::min(352,fitPanel+30);layout();check(fitted(),"resizing layers panel also fits available canvas viewport");app.panelWidth=fitPanel;layout();
    double fitBeforeMinimize=app.zoom;ShowWindow(app.window,SW_MINIMIZE);check(app.zoom==fitBeforeMinimize&&app.autoFit,"minimize does not fit against a zero-sized window");ShowWindow(app.window,SW_RESTORE);check(fitted(),"restoring from minimized recalculates valid fit");
    command(Actual);ShowWindow(app.window,SW_MAXIMIZE);check(fitted(),"maximize re-enables automatic fit after explicit 100 percent view");ShowWindow(app.window,SW_RESTORE);check(fitted(),"restoring from maximize continues automatic fit after prior manual view");
    command(ZoomIn);ShowWindow(app.window,SW_MAXIMIZE);check(fitted(),"maximize fits again after toolbar or keyboard manual zoom");ShowWindow(app.window,SW_RESTORE);
    POINT fitWheel{200,200};ClientToScreen(app.canvas,&fitWheel);SendMessage(app.canvas,WM_MOUSEWHEEL,MAKEWPARAM(0,WHEEL_DELTA),MAKELPARAM(fitWheel.x,fitWheel.y));check(!app.autoFit,"actual wheel input leaves Fit for manual zoom before maximize");
    SendMessage(app.window,WM_SYSCOMMAND,SC_MAXIMIZE,0);check(fitted(),"real wheel zoom then system maximize fits without pressing Fit");SendMessage(app.window,WM_SYSCOMMAND,SC_RESTORE,0);check(fitted(),"restoring after wheel then maximize keeps automatic viewport adaptation");
    command(ZoomIn);double fitManualZoom=app.zoom,fitManualX=app.panX,fitManualY=app.panY;GetWindowRect(app.window,&fitRect);SetWindowPos(app.window,nullptr,0,0,fitRect.right-fitRect.left+20,fitRect.bottom-fitRect.top+10,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    check(!app.autoFit&&app.zoom==fitManualZoom&&app.panX==fitManualX&&app.panY==fitManualY,"ordinary edge resize still retains manual zoom and offsets");
    SendMessage(app.canvas,WM_MBUTTONDOWN,MK_MBUTTON,MAKELPARAM(200,200));SendMessage(app.canvas,WM_MOUSEMOVE,MK_MBUTTON,MAKELPARAM(220,212));SendMessage(app.canvas,WM_MBUTTONUP,0,MAKELPARAM(220,212));
    ShowWindow(app.window,SW_MAXIMIZE);check(fitted(),"maximize after middle pan resets offsets and fits current canvas");
    command(Actual);fitManualZoom=app.zoom;ShowWindow(app.window,SW_MINIMIZE);ShowWindow(app.window,SW_RESTORE);check(IsZoomed(app.window)&&!app.autoFit&&app.zoom==fitManualZoom,"minimize and restore an already maximized manual view does not count as a new maximize");
    command(CanvasOnly);command(CanvasOnly);check(IsZoomed(app.window)&&!app.autoFit&&app.zoom==fitManualZoom,"returning from Canvas Only to maximized window preserves manual view");
    ShowWindow(app.window,SW_RESTORE);ShowWindow(app.window,SW_MAXIMIZE);check(fitted(),"a subsequent actual maximize fits again after previous manual maximized view");
    check(app.doc.width==1280&&app.doc.height==800&&app.doc.revision==fitRevision&&(!app.active()||app.active()->image==fitPixels),"window fitting does not resize document pixels or create edits");
    app.doc=std::move(fitDocument);app.maskTarget=fitTarget;app.autoFit=false;SetWindowPlacement(app.window,&fitPlacement);app.zoom=fitOldZoom;app.panX=fitOldX;app.panY=fitOldY;app.autoFit=fitWasAuto;sync();requestRender();
}
