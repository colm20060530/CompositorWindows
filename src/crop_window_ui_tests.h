{
    Document fixture;fixture.id=newID();fixture.width=640;fixture.height=400;fixture.active=0;
    Layer art;art.id=newID();art.name=L"Outside crop / 原画布外";art.x=-160;art.y=-100;art.width=960;art.height=600;art.image=std::make_shared<Image>(960,600);
    for(int y=0;y<600;++y)for(int x=0;x<960;++x)art.image->at(x,y)=solid(uint8_t((x/24)%2?220:40),uint8_t((y/24)%2?170:60),160);
    auto effects=std::make_shared<LayerEffects>();effects->items[int(EffectKind::Stroke)]=defaultEffect(EffectKind::Stroke);effects->items[int(EffectKind::Shadow)]=defaultEffect(EffectKind::Shadow);art.effects=effects;addMask(art,true);art.maskLinked=false;art.maskPlacement=static_cast<Placement>(art);
    fixture.layers.push_back(art);app.doc=fixture;app.history.clear();app.selection={};app.maskTarget.clear();app.viewsMaskAlone=false;app.path.clear();app.display.reset();app.bitmap.Reset();app.displayWindow.reset();sync();fit();app.zoom*=.7;
    bool snap=app.snapPreference.enabled;app.snapPreference.enabled=false;command(CropTool);UpdateWindow(app.canvas);check(waitForDisplay()&&app.displayWindow.has_value(),"crop prefetch completes with full-resolution document-coordinate window");
    auto bounds=*app.displayWindow;auto expected=compositeWindow(app.doc,bounds);check(app.display->width==expected.width&&!memcmp(app.display->pixels.data(),expected.pixels.data(),expected.pixels.size()*4),"native outside preview includes independent mask stroke and shadow");
    auto serial=app.renderSerial;auto cropPixels=app.display;UpdateWindow(app.canvas);auto bitmap=app.bitmap.Get();auto point=[&](double x,double y){double ox,oy;canvasOrigin(ox,oy);return MAKELPARAM(int(std::lround(ox+x*app.zoom)),int(std::lround(oy+y*app.zoom)));};
    SendMessage(app.canvas,WM_LBUTTONDOWN,MK_LBUTTON,point(640,400));std::vector<ULONGLONG> times;
    for(int i=1;i<=12;++i){auto start=GetTickCount64();SendMessage(app.canvas,WM_MOUSEMOVE,MK_LBUTTON,point(640+i*8,400+i*5));UpdateWindow(app.canvas);times.push_back(GetTickCount64()-start);check(GetCapture()==app.canvas&&crop.rect&&crop.rect->right()>640&&app.display==cropPixels&&app.renderSerial==serial,"held crop reveals cached original-resolution pixels without recomposition or release");}
    check(app.bitmap.Get()==bitmap&&app.doc.layers[0].image==art.image&&!app.history.canUndo(),"continuous crop keeps GPU bitmap source assets and history unchanged");
    SendMessage(app.canvas,WM_LBUTTONUP,0,point(736,460));std::sort(times.begin(),times.end());log<<"CROP OUTSIDE held 12 steps; image=960x600 canvas=640x400 mask+stroke+shadow; median="<<times[6]<<" ms max="<<times.back()<<" ms\n";
    smokeCapture(app.smokePath.wstring()+L".crop-outside.png",app.window,true);
    check(times.back()<100,"held crop input and synchronous paint stay below 100 ms on this fixture");
    command(CropCancel);check(!crop.rect&&app.doc.width==640&&!app.history.canUndo(),"cancel outside crop retains original document and no undo entry");
    crop.rect=CropRect{-80,-40,800,480};auto cropBefore=app.doc;command(CropApply);check(waitForDisplay()&&app.doc.width==800&&app.doc.layers[0].x==-80,"outside crop confirms full-resolution original placement");
    command(Undo);check(app.doc.width==640&&app.doc.layers[0].image==art.image,"outside crop undo preserves original source asset");command(Redo);check(app.doc.width==800,"outside crop redo restores extension");
    command(MoveTool);check(waitForDisplay()&&!app.displayWindow,"leaving crop rejects stale outside coordinates and restores ordinary canvas render");
    command(CropTool);UpdateWindow(app.canvas);command(BrushTool);check(waitForDisplay()&&!app.displayWindow,"tool switch during pending crop render cannot publish stale outside frame");
    command(CropTool);UpdateWindow(app.canvas);check(waitForDisplay(),"crop reentry prefetch completes");auto oldWindow=*app.displayWindow;app.panX+=60;InvalidateRect(app.canvas,nullptr,FALSE);UpdateWindow(app.canvas);check(waitForDisplay()&&app.displayWindow&&app.displayWindow->left!=oldWindow.left,"panning refreshes off-canvas window in document coordinates");
    app.zoom=.01;InvalidateRect(app.canvas,nullptr,FALSE);UpdateWindow(app.canvas);check(waitForDisplay()&&!app.displayWindow&&app.notice==translatedError("Crop preview exceeds its full-resolution budget. Zoom in to preview outside the canvas."),"oversized crop viewport falls back safely with status-bar explanation");
    fit();UpdateWindow(app.canvas);check(waitForDisplay()&&app.displayWindow,"zooming back restores full-resolution outside preview");
    app.snapPreference.enabled=snap;app.doc=cropBefore;app.history.clear();command(MoveTool);sync();fit();requestRender();check(waitForDisplay(),"outside crop fixture restores normal editor");
}
