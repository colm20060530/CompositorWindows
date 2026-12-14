// ColorPalette.swift / EditorCanvas.swift / SampleRingOverlay.swift (MIT).
// A stable composited frame is shared during a drag. Windows paints the ring
// inside the existing Direct2D canvas rather than allocating an overlay window.
static bool palettePicking(){return app.tool==EyedropperTool||((app.tool==BrushTool||app.tool==EraseTool||app.tool==GradientTool||app.tool==HealingTool)&&!app.brushBefore&&(GetKeyState(VK_MENU)&0x8000));}
static void finishColorSampling(bool cancel){
    if(!app.samplingColor)return;
    app.samplingColor=false;app.sampleImage.reset();refreshGradient();
    if(cancel){if(floatingColor&&!floatingColor->closing){sampleFloatingPicker(app.sampleOriginal);}else if(!floatingColor)app.color=app.sampleOriginal;InvalidateRect(ctl(Color),nullptr,FALSE);app.notice=L"Color sampling canceled";title();}
    if(GetCapture()==app.canvas)ReleaseCapture();InvalidateRect(app.canvas,nullptr,FALSE);refocusFloatingPicker();
}
static void sampleColorPoint(POINT point){
    app.samplePoint=point;double x,y;documentPoint(point.x,point.y,x,y);
    auto color=app.sampleImage?sampleCompositeColor(*app.sampleImage,x,y):std::optional<COLORREF>{};
    if(color){if(floatingPickerActive())sampleFloatingPicker(*color);else app.color=*color;app.notice=std::wstring(tr(L"Sampled color: "))+colorHex(*color);InvalidateRect(ctl(Color),nullptr,FALSE);}
    else app.notice=L"No color at this point.";
    title();InvalidateRect(app.canvas,nullptr,FALSE);
}
static void beginColorSampling(POINT point){
    if(app.brushBefore||app.dragging||app.panning)return;
    finishColorSampling();app.sampleOriginal=floatingPickerActive()?floatingColor->working:app.color;
    // Do not sample an older worker frame after a layer/mask/opacity change.
    if(app.display&&app.display->width==app.doc.width&&app.display->height==app.doc.height&&app.displaySerial==app.renderSerial)app.sampleImage=app.display;
    else app.sampleImage=std::make_shared<Image>(composite(app.doc));
    app.samplingColor=true;SetCapture(app.canvas);sampleColorPoint(point);
}
static void drawSampleRing(ID2D1RenderTarget* target,ID2D1SolidColorBrush* brush){
    if(!app.samplingColor||!app.showsSampleRing)return;
    float x=float(app.samplePoint.x),y=float(app.samplePoint.y),radius=float(app.u(43));
    auto ellipse=D2D1::Ellipse(D2D1::Point2F(x,y),radius,radius);
    auto color=[](COLORREF c){return D2D1::ColorF(GetRValue(c)/255.f,GetGValue(c)/255.f,GetBValue(c)/255.f);};
    brush->SetColor(D2D1::ColorF(.45f,.45f,.45f));target->DrawEllipse(ellipse,brush,float(app.u(24)));
    for(int half=0;half<2;++half){float top=half?y:y-app.u(58),bottom=half?y+app.u(58):y;
        target->PushAxisAlignedClip(D2D1::RectF(x-app.u(58),top,x+app.u(58),bottom),D2D1_ANTIALIAS_MODE_ALIASED);
        brush->SetColor(color(half?app.sampleOriginal:floatingPickerActive()?floatingColor->working:app.color));target->DrawEllipse(ellipse,brush,float(app.u(16)));target->PopAxisAlignedClip();
    }
}
static void chooseMaskColor(bool background){
    HMENU menu=CreatePopupMenu();AppendMenu(menu,MF_STRING,1,tr(L"Black · Hide"));AppendMenu(menu,MF_STRING,2,tr(L"White · Reveal"));darkmenu::apply(menu);
    RECT r;GetWindowRect(ctl(background?BackgroundColor:Color),&r);
    int selected=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,r.right,r.top,0,app.window,nullptr);darkmenu::forget(menu);DestroyMenu(menu);
    if(selected){bool white=selected==2;app.maskPaintWhite=background?!white:white;refreshTools();title();}
}
