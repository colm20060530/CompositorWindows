// Gradient.swift / GradientControls.swift / EditorCanvas.swift (MIT).
// A draft owns one immutable source. Workers coalesce input; only the UI thread
// publishes frames. History receives exactly one full-resolution result.
struct GradientUI {
    std::shared_ptr<const GradientRaster> full,preview;
    BrushPoint a{},b{},pointer{};int handle=-1;bool pending=false;
    uint64_t generation=0,working=0,lastOverlay=0;std::future<Layer> work;
    std::shared_ptr<std::atomic<bool>> cancel=std::make_shared<std::atomic<bool>>(false);
};
static std::unique_ptr<GradientUI> gradient;
static GradientSettings gradientColors(){auto s=app.gradientSettings;auto rgb=[](COLORREF c){return std::array<double,3>{{GetRValue(c)/255.,GetGValue(c)/255.,GetBValue(c)/255.}};};s.foreground=rgb(paletteColor(app.color,app.backgroundColor,maskSelected(),app.maskPaintWhite,false));s.background=rgb(paletteColor(app.color,app.backgroundColor,maskSelected(),app.maskPaintWhite,true));return s;}
static void refreshGradientControls(){
    refreshLayerFooter();
    bool shown=app.tool==GradientTool;for(int id:{GradientShapeSelect,GradientStyleSelect,GradientReverse,GradientOpacity,GradientOpacityLabel,GradientApply,GradientCancel})ShowWindow(ctl(id),shown?SW_SHOW:SW_HIDE);
    if(!shown)return;bool updating=app.updating;app.updating=true;
    auto combo=[](int id,std::initializer_list<const wchar_t*> items,int selected){auto h=ctl(id);if(SendMessage(h,CB_GETCOUNT,0,0)!=int(items.size())||text(h)!=tr(*(items.begin()+selected))){SendMessage(h,CB_RESETCONTENT,0,0);for(auto label:items)SendMessage(h,CB_ADDSTRING,0,LPARAM(tr(label)));SendMessage(h,CB_SETCURSEL,selected,0);}};
    combo(GradientShapeSelect,{L"Linear",L"Radial"},int(app.gradientSettings.shape));combo(GradientStyleSelect,{L"Foreground to Background",L"Foreground to Transparent"},int(app.gradientSettings.style));
    auto label=[](int id,const std::wstring& value){if(text(ctl(id))!=value)set(id,value);};label(GradientReverse,std::wstring(app.gradientSettings.reverse?L"✓ ":L"□ ")+tr(L"Reverse"));
    if(GetFocus()!=ctl(GradientOpacity))label(GradientOpacity,std::to_wstring(int(std::lround(app.gradientSettings.opacity*100))));
    for(int id:{GradientApply,GradientCancel}){bool enabled=gradient&&gradientLine(gradient->a,gradient->b);if(bool(IsWindowEnabled(ctl(id)))!=enabled)EnableWindow(ctl(id),enabled);}EnableMenuItem(editorMenu(),Undo,MF_BYCOMMAND|((gradient||app.history.canUndo())?MF_ENABLED:MF_GRAYED));app.updating=updating;
}
static void refreshGradient(){if(gradient){++gradient->generation;gradient->pending=true;}refreshGradientControls();InvalidateRect(app.canvas,nullptr,FALSE);}
static void gradientTick(){
    if(!gradient)return;auto& g=*gradient;
    if(g.work.valid()&&g.work.wait_for(std::chrono::milliseconds(0))==std::future_status::ready){auto layer=g.work.get();if(gradientLine(g.a,g.b)){app.gradientPreviewLayer=std::move(layer);app.gradientLayerID=g.full->original.id;requestRender(true);}}
    if(g.pending&&!g.work.valid()&&gradientLine(g.a,g.b)){auto raster=g.preview;auto settings=gradientColors();auto a=g.a,b=g.b;auto cancel=g.cancel;g.pending=false;g.working=g.generation;g.work=std::async(std::launch::async,[raster,settings,a,b,cancel]{return gradientFrame(*raster,settings,a,b,cancel.get());});}
}
static bool finishGradient(bool cancel){
    if(!gradient)return true;auto g=std::move(gradient);KillTimer(app.canvas,98);g->cancel->store(true);if(g->work.valid())try{g->work.get();}catch(...){}
    if(GetCapture()==app.canvas)ReleaseCapture();app.gradientPreviewLayer.reset();app.gradientLayerID.clear();refreshGradientControls();
    if(cancel||!gradientLine(g->a,g->b)){requestRender();return true;}
    auto result=std::make_shared<std::optional<Document>>();auto raster=g->full;auto settings=gradientColors();auto a=g->a,b=g->b;app.pixelMoveBusy=true;
    try {auto done=runWandTask(0,0,{},{},[raster,settings,a,b,result](const std::atomic<bool>* stop){*result=gradientDocument(*raster,settings,a,b,stop);return PixelSelectionPtr{};});app.pixelMoveBusy=false;
        if(!done){gradient=std::move(g);gradient->cancel=std::make_shared<std::atomic<bool>>(false);gradient->pending=true;++gradient->generation;if(!SetTimer(app.canvas,98,16,nullptr))throw std::runtime_error("Cannot start gradient preview timer.");refreshGradientControls();requestRender();return false;}
        if(*result&&app.doc.id==raster->before.id&&app.doc.revision==raster->before.revision)commit(std::move(**result),app.selection);else requestRender();return true;
    }catch(...){app.pixelMoveBusy=false;requestRender();throw;}
}
static BrushPoint gradientPoint(POINT p){double x,y;documentPoint(p.x,p.y,x,y);return {x,y};}
static int gradientHit(BrushPoint p){if(!gradient)return -1;double radius=app.u(10)/app.zoom;if(std::hypot(p.x-gradient->a.x,p.y-gradient->a.y)<=radius)return 0;if(std::hypot(p.x-gradient->b.x,p.y-gradient->b.y)<=radius)return 1;return -1;}
static bool gradientCursor(POINT p){if(app.tool!=GradientTool||app.samplingColor||palettePicking())return false;SetCursor(LoadCursor(nullptr,gradientHit(gradientPoint(p))>=0?IDC_HAND:IDC_CROSS));return true;}
static void moveGradient(POINT p){if(!gradient||gradient->handle<0)return;auto& g=*gradient;g.pointer=gradientPoint(p);auto next=g.pointer;if(GetKeyState(VK_SHIFT)&0x8000)next=gradientSnap(next,g.handle==0?g.b:g.a);auto& endpoint=g.handle==0?g.a:g.b;if(next.x==endpoint.x&&next.y==endpoint.y)return;endpoint=next;refreshGradient();gradientTick();auto now=GetTickCount64();if(now-g.lastOverlay>=16){g.lastOverlay=now;UpdateWindow(app.canvas);}}
static void beginGradient(POINT point){
    if(app.tool!=GradientTool)return;if(!canGradient(app.doc,maskSelected(),multipleLayers())){app.notice=L"Select one visible layer or enabled mask for a gradient.";title();return;}
    auto p=gradientPoint(point);int handle=gradientHit(p);
    if(!gradient){auto raster=std::make_shared<std::shared_ptr<const GradientRaster>>(),preview=std::make_shared<std::shared_ptr<const GradientRaster>>();auto before=app.doc;bool mask=maskSelected();app.pixelMoveBusy=true;
        try{auto done=runWandTask(0,0,{},{},[raster,preview,before,mask](const std::atomic<bool>* stop){*raster=prepareGradient(before,mask,stop);*preview=gradientPreview(*raster,stop,1024);return PixelSelectionPtr{};});app.pixelMoveBusy=false;if(!done)return;}catch(...){app.pixelMoveBusy=false;throw;}
        if(!app.smoke&&!(GetAsyncKeyState(VK_LBUTTON)&0x8000))return;gradient=std::make_unique<GradientUI>();gradient->full=*raster;gradient->preview=*preview;if(!SetTimer(app.canvas,98,16,nullptr))throw std::runtime_error("Cannot start gradient preview timer.");
    }
    if(handle<0){gradient->a=gradient->b=p;gradient->handle=1;app.gradientPreviewLayer.reset();requestRender();}else gradient->handle=handle;
    gradient->pointer=p;SetFocus(app.canvas);SetCapture(app.canvas);app.notice=L"Gradient: drag endpoints; Shift snaps; Enter applies; Esc cancels.";title();refreshGradientControls();InvalidateRect(app.canvas,nullptr,FALSE);
}
static void releaseGradient(POINT point){if(!gradient||gradient->handle<0)return;moveGradient(point);gradient->handle=-1;if(GetCapture()==app.canvas)ReleaseCapture();if(!gradientLine(gradient->a,gradient->b))finishGradient(true);else refreshGradient();}
static bool gradientCommand(int id){
    if(id==GradientApply){finishGradient();SetFocus(app.canvas);return true;}if(id==GradientCancel){finishGradient(true);SetFocus(app.canvas);return true;}
    if(id==GradientReverse){app.gradientSettings.reverse=!app.gradientSettings.reverse;refreshGradient();SetFocus(app.canvas);return true;}
    if(id==GradientShapeSelect||id==GradientStyleSelect){int selected=int(SendMessage(ctl(id),CB_GETCURSEL,0,0));if(selected>=0&&selected<=1){if(id==GradientShapeSelect)app.gradientSettings.shape=GradientShape(selected);else app.gradientSettings.style=GradientStyle(selected);refreshGradient();}return true;}
    if(id==GradientOpacity){int n=std::clamp(int(GetDlgItemInt(app.window,id,nullptr,FALSE)),1,100);app.gradientSettings.opacity=n/100.;set(id,std::to_wstring(n));refreshGradient();return true;}return false;
}
static bool gradientKey(MSG& msg){
    bool down=msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN,up=msg.message==WM_KEYUP||msg.message==WM_SYSKEYUP;if(!down&&!up||app.tool!=GradientTool)return false;
    if(GetFocus()==ctl(GradientOpacity)&&down&&msg.wParam==VK_RETURN){gradientCommand(GradientOpacity);SetFocus(app.canvas);return true;}
    if(GetFocus()!=app.canvas&&GetFocus()!=app.window)return false;
    if(msg.wParam==VK_SHIFT&&gradient&&gradient->handle>=0){double ox,oy;canvasOrigin(ox,oy);moveGradient({LONG(std::lround(ox+gradient->pointer.x*app.zoom)),LONG(std::lround(oy+gradient->pointer.y*app.zoom))});return true;}
    if(msg.wParam==VK_MENU)return true;
    if(down&&gradient&&msg.wParam==VK_ESCAPE){finishGradient(true);return true;}
    if(down&&gradient&&msg.wParam==VK_RETURN){finishGradient();return true;}
    return false;
}
static void drawGradient(ID2D1RenderTarget* t,ID2D1SolidColorBrush* brush){
    if(!gradient||app.tool!=GradientTool)return;double ox,oy;canvasOrigin(ox,oy);auto point=[&](BrushPoint p){return D2D1::Point2F(float(ox+p.x*app.zoom),float(oy+p.y*app.zoom));};auto a=point(gradient->a),b=point(gradient->b);
    brush->SetColor(D2D1::ColorF(0x101010));t->DrawLine(a,b,brush,float(app.u(4)));brush->SetColor(D2D1::ColorF(0xffffff));t->DrawLine(a,b,brush,float(app.u(2)));
    for(auto p:{a,b}){auto circle=D2D1::Ellipse(p,float(app.u(5)),float(app.u(5)));brush->SetColor(D2D1::ColorF(0x252525));t->FillEllipse(circle,brush);brush->SetColor(D2D1::ColorF(0x65adff));t->DrawEllipse(circle,brush,float(app.u(2)));}
}
