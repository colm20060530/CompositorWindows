// Canvas Only: source CompositorApplicationDelegate + ContentView. Borderless
// Win32 monitor coverage replaces macOS presentation options and frame window.
static void hideWorkspaceChrome(){if(app.canvasOnly)for(auto h:app.children)if(GetParent(h)==app.window)ShowWindow(h,SW_HIDE);}
static bool workspaceBusy(){return app.pixelMoveBusy||app.pixelMove||app.levelsWindow||rangeEdit||retouch||app.brushBefore||app.shapeDraft||app.guideEdit||marquee.drag||marquee.lassoDraft||crop.drag||app.panning||GetCapture()!=nullptr;}
static void refreshWorkspaceMenus(){
    auto menu=editorMenu();if(!menu)return;
    CheckMenuItem(menu,CanvasOnly,MF_BYCOMMAND|(app.canvasOnly?MF_CHECKED:MF_UNCHECKED));
    CheckMenuItem(menu,ShowPixelGrid,MF_BYCOMMAND|(app.showsPixelGrid?MF_CHECKED:MF_UNCHECKED));
    EnableMenuItem(menu,CanvasOnly,MF_BYCOMMAND|(app.doc.id.empty()?MF_GRAYED:MF_ENABLED));
}
static void toggleCanvasOnly(){
    if(workspaceBusy()||app.doc.id.empty())return;
    if(!app.canvasOnly){
        app.workspacePlacement.length=sizeof(WINDOWPLACEMENT);if(!GetWindowPlacement(app.window,&app.workspacePlacement))throw std::runtime_error("Cannot read editor window placement.");
        app.workspaceStyle=GetWindowLongPtr(app.window,GWL_STYLE);app.workspaceExStyle=GetWindowLongPtr(app.window,GWL_EXSTYLE);
        app.workspaceChrome.clear();for(auto h:app.children)if(GetParent(h)==app.window)app.workspaceChrome.push_back({h,(GetWindowLongPtr(h,GWL_STYLE)&WS_VISIBLE)!=0});
        MONITORINFO monitor{sizeof(monitor)};if(!GetMonitorInfo(MonitorFromWindow(app.window,MONITOR_DEFAULTTONEAREST),&monitor))throw std::runtime_error("Cannot read editor monitor.");
        app.canvasOnlyMenu=editorMenu();app.canvasOnly=true;hideWorkspaceChrome();SendMessage(app.tooltip,TTM_POP,0,0);SetMenu(app.window,nullptr);
        SetWindowLongPtr(app.window,GWL_STYLE,(app.workspaceStyle&~(WS_OVERLAPPEDWINDOW|WS_MAXIMIZE|WS_MINIMIZE))|WS_POPUP);
        SetWindowLongPtr(app.window,GWL_EXSTYLE,app.workspaceExStyle&~(WS_EX_WINDOWEDGE|WS_EX_CLIENTEDGE|WS_EX_DLGMODALFRAME));
        auto r=monitor.rcMonitor;SetWindowPos(app.window,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED|SWP_NOACTIVATE);
    }else{
        app.canvasOnly=false;auto menu=app.canvasOnlyMenu;
        SetWindowLongPtr(app.window,GWL_STYLE,app.workspaceStyle);SetWindowLongPtr(app.window,GWL_EXSTYLE,app.workspaceExStyle);SetMenu(app.window,menu);
        SetWindowPlacement(app.window,&app.workspacePlacement);SetWindowPos(app.window,nullptr,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER|SWP_FRAMECHANGED|SWP_NOACTIVATE);app.canvasOnlyMenu=nullptr;
        for(const auto& entry:app.workspaceChrome)if(IsWindow(entry.first))ShowWindow(entry.first,entry.second?SW_SHOW:SW_HIDE);app.workspaceChrome.clear();
    }
    refreshTools();refreshWorkspaceMenus();SetFocus(app.canvas);refreshBrushPointer();RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_FRAME);
}
static void drawPixelGrid(ID2D1RenderTarget* target,ID2D1SolidColorBrush* brush,RECT dirty){
    double ox,oy;canvasOrigin(ox,oy);double inset=effectiveRulers()?app.u(18):0;
    auto r=pixelGridLines(app.doc.width,app.doc.height,app.zoom,ox,oy,std::max(double(dirty.left),inset),std::max(double(dirty.top),inset),dirty.right,dirty.bottom,app.showsPixelGrid);
    if(r.lastX<r.firstX&&r.lastY<r.firstY)return;
    ComPtr<ID2D1PathGeometry> path;ComPtr<ID2D1GeometrySink> sink;if(FAILED(app.factory->CreatePathGeometry(&path))||FAILED(path->Open(&sink)))return;sink->SetFillMode(D2D1_FILL_MODE_WINDING);
    auto rect=[&](double l,double t,double rr,double b){sink->BeginFigure(D2D1::Point2F(float(l),float(t)),D2D1_FIGURE_BEGIN_FILLED);D2D1_POINT_2F points[]={{float(rr),float(t)},{float(rr),float(b)},{float(l),float(b)}};sink->AddLines(points,3);sink->EndFigure(D2D1_FIGURE_END_CLOSED);};
    for(int x=r.firstX;x<=r.lastX;++x){double at=ox+x*app.zoom;rect(at-.5,r.top,at+.5,r.bottom);}
    for(int y=r.firstY;y<=r.lastY;++y){double at=oy+y*app.zoom;rect(r.left,at-.5,r.right,at+.5);}
    if(FAILED(sink->Close()))return;auto previous=target->GetAntialiasMode();target->SetAntialiasMode(D2D1_ANTIALIAS_MODE_ALIASED);
    target->PushAxisAlignedClip(D2D1::RectF(float(r.left),float(r.top),float(r.right),float(r.bottom)),D2D1_ANTIALIAS_MODE_ALIASED);brush->SetColor(D2D1::ColorF(.55f,.55f,.55f,.45f));target->FillGeometry(path.Get(),brush);target->PopAxisAlignedClip();target->SetAntialiasMode(previous);
}
