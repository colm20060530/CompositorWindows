{
    bool cropSavedSnap=app.snapPreference.enabled;
    Document fixture;fixture.id=newID();fixture.width=640;fixture.height=400;fixture.active=0;
    Layer layer;layer.id=newID();layer.name=L"Crop fixture";layer.width=640;layer.height=400;layer.image=std::make_shared<Image>(640,400);std::fill(layer.image->pixels.begin(),layer.image->pixels.end(),solid(36,87,146));
    addMask(layer,true);layer.maskLinked=false;layer.maskPlacement=Placement{20,10,640,400};fixture.layers.push_back(layer);
    app.doc=fixture;app.history.clear();app.selection={};app.maskTarget=layer.id;app.display.reset();app.bitmap.Reset();app.path.clear();sync();fit();requestRender();waitForDisplay();
    SetFocus(app.canvas);BYTE old[256],none[256]={};GetKeyboardState(old);SetKeyboardState(none);
    MSG c{};c.message=WM_KEYDOWN;c.wParam='C';check(key(c)&&app.tool==CropTool,"C activates original crop shortcut");
    check(IsWindowVisible(ctl(CropRatio))&&!IsWindowVisible(ctl(BrushSize))&&!IsWindowVisible(ctl(PosX))&&SendMessage(ctl(CropRatio),CB_GETCOUNT,0,0)==7,"crop header displays seven ratios and hides other tool fields");
    auto cropMouse=[&](UINT event,int x,int y){double ox,oy;canvasOrigin(ox,oy);SendMessage(app.canvas,event,event==WM_LBUTTONUP?0:MK_LBUTTON,MAKELPARAM(int(std::lround(ox+x*app.zoom)),int(std::lround(oy+y*app.zoom))));};
    const wchar_t* cropCursors[]={IDC_SIZENWSE,IDC_SIZENS,IDC_SIZENESW,IDC_SIZEWE,IDC_SIZENWSE,IDC_SIZENS,IDC_SIZENESW,IDC_SIZEWE};
    for(int i=0;i<8;++i){auto h=CropHandles[i];SetCursor(LoadCursor(nullptr,IDC_CROSS));cropMouse(WM_MOUSEMOVE,int(h.x*640),int(h.y*400));check(GetCursor()==LoadCursor(nullptr,cropCursors[i]),"crop hover uses native resize cursor for each matching handle direction");}
    cropMouse(WM_MOUSEMOVE,320,200);check(GetCursor()==LoadCursor(nullptr,IDC_CROSS),"crop body retains the crosshair for new crop creation");
    cropMouse(WM_LBUTTONDOWN,640,400);SetCursor(LoadCursor(nullptr,IDC_CROSS));cropMouse(WM_MOUSEMOVE,660,420);check(GetCursor()==LoadCursor(nullptr,IDC_SIZENWSE)&&crop.drag&&crop.drag->mode==4,"captured crop resize maintains diagonal cursor while dragging");cropMouse(WM_LBUTTONUP,660,420);command(CropCancel);
    POINT savedCursor{};if(GetCursorPos(&savedCursor)){double cropOx,cropOy;canvasOrigin(cropOx,cropOy);POINT actual{LONG(std::lround(cropOx+640*app.zoom)),LONG(std::lround(cropOy+200*app.zoom))};ClientToScreen(app.canvas,&actual);if(SetCursorPos(actual.x,actual.y)){SendMessage(app.canvas,WM_SETCURSOR,WPARAM(app.canvas),MAKELPARAM(HTCLIENT,WM_MOUSEMOVE));check(GetCursor()==LoadCursor(nullptr,IDC_SIZEWE),"actual WM_SETCURSOR reports horizontal crop edge resize");SetCursorPos(savedCursor.x,savedCursor.y);}else log<<"SKIP actual cursor position: SetCursorPos unavailable\n";}else log<<"SKIP actual cursor position: GetCursorPos unavailable\n";
    command(CropCancel);check(!IsWindowEnabled(ctl(CropApply))&&!crop.rect&&!app.history.canUndo(),"cancel pristine crop leaves document untouched");
    cropMouse(WM_LBUTTONDOWN,80,40);cropMouse(WM_LBUTTONUP,80,40);check(!crop.rect&&!IsWindowEnabled(ctl(CropApply))&&!app.history.canUndo(),"click alone does not synthesize a 1x1 crop draft");
    app.snapPreference.enabled=false;UpdateWindow(app.canvas);auto bitmapBefore=app.bitmap.Get();auto serial=app.renderSerial,rev=app.doc.revision;
    cropMouse(WM_LBUTTONDOWN,80,40);for(int i=0;i<10;++i){cropMouse(WM_MOUSEMOVE,200+i*20,160+i*10);UpdateWindow(app.canvas);}
    cropMouse(WM_LBUTTONUP,400,240);
    if(crop.rect)log<<"CROP actual="<<crop.rect->x<<","<<crop.rect->y<<","<<crop.rect->width<<","<<crop.rect->height<<" zoom="<<app.zoom<<" revision="<<app.doc.revision<<" expected-revision="<<rev<<" history="<<app.history.canUndo()<<"\n";
    check(crop.rect&&*crop.rect==CropRect{80,40,320,200}&&app.doc.width==640&&app.doc.layers[0].image==layer.image&&app.doc.revision==rev&&!app.history.canUndo(),"native crop dragging remains an uncommitted frame with intact source");
    check(app.renderSerial==serial&&app.bitmap.Get()==bitmapBefore,"crop pointer updates do not submit composites or rebuild uploaded bitmap");
    cropMouse(WM_LBUTTONDOWN,200,130);cropMouse(WM_MOUSEMOVE,220,140);cropMouse(WM_LBUTTONUP,220,140);
    check(*crop.rect==CropRect{100,50,320,200},"dragging inside pending crop moves frame without resizing");
    auto saved=*crop.rect;cropMouse(WM_LBUTTONDOWN,421,251);cropMouse(WM_MOUSEMOVE,441,271);cropMouse(WM_LBUTTONUP,441,271);
    check(crop.rect->x==100&&crop.rect->y==50&&crop.rect->width==340&&crop.rect->height==220,"native corner handle preserves grab offset");
    SendMessage(ctl(CropRatio),CB_SETCURSEL,2,0);SendMessage(app.window,WM_COMMAND,MAKEWPARAM(CropRatio,CBN_SELCHANGE),LPARAM(ctl(CropRatio)));
    check(crop.rect->width==crop.rect->height&&crop.ratio==2,"crop ratio picker updates existing frame live");
    BYTE alt[256]={};alt[VK_MENU]=0x80;SetKeyboardState(alt);crop.rect=saved;refreshCrop();cropMouse(WM_LBUTTONDOWN,420,250);cropMouse(WM_MOUSEMOVE,440,270);cropMouse(WM_LBUTTONUP,440,270);SetKeyboardState(none);
    check(std::abs(crop.rect->x+crop.rect->width/2-260)<=.5&&std::abs(crop.rect->y+crop.rect->height/2-150)<=.5,"Alt native crop handle resizes symmetrically");
    MSG esc{};esc.message=WM_KEYDOWN;esc.wParam=VK_ESCAPE;check(key(esc)&&!crop.rect&&app.doc.width==640&&!app.history.canUndo(),"Esc cancels crop frame without history");
    crop.ratio=0;crop.rect=CropRect{80,40,320,200};refreshCrop();UpdateWindow(app.window);UpdateWindow(app.canvas);smokeCapture(app.smokePath.wstring()+L".crop.png",app.window,true);
    MSG enter{};enter.message=WM_KEYDOWN;enter.wParam=VK_RETURN;check(key(enter)&&app.doc.width==320&&app.doc.height==200&&app.doc.layers[0].x==-80&&app.doc.layers[0].y==-40,"Enter applies pending crop exactly once");
    check(app.doc.layers[0].image==layer.image&&app.doc.layers[0].mask==layer.mask&&app.doc.layers[0].maskPlacement->x==-60&&app.maskTarget==layer.id,"native crop keeps layer pixels mask and selected edit target");
    command(Undo);check(app.doc.width==640&&app.doc.layers[0].x==0&&!app.history.canUndo()&&!crop.rect,"one undo restores original crop bounds and clears stale frame");command(Redo);check(app.doc.width==320,"native crop redo reapplies bounds");
    crop.rect=CropRect{-80,-40,640,400};refreshCrop();command(CropApply);check(app.doc.width==640&&app.doc.layers[0].x==0,"Apply button supports expansion to recover retained artwork");
    crop.rect=CropRect{10,10,100,100};command(BrushTool);check(!crop.rect&&app.tool==BrushTool&&!IsWindowVisible(ctl(CropApply)),"switching tools discards pending crop without applying it");
    command(CropTool);crop.ratio=0;app.snapPreference.enabled=true;cancelCrop();cropMouse(WM_LBUTTONDOWN,80,40);cropMouse(WM_MOUSEMOVE,637,397);cropMouse(WM_LBUTTONUP,637,397);
    check(crop.rect&&crop.rect->right()==640&&crop.rect->bottom()==400,"native crop snaps to nearby canvas edges");
    cancelCrop();BYTE ctrl[256]={};ctrl[VK_CONTROL]=0x80;SetKeyboardState(ctrl);cropMouse(WM_LBUTTONDOWN,80,40);cropMouse(WM_MOUSEMOVE,630,390);cropMouse(WM_LBUTTONUP,630,390);SetKeyboardState(none);
    check(crop.rect&&crop.rect->right()==630&&crop.rect->bottom()==390,"Ctrl temporarily bypasses native crop snapping");
    cancelCrop();app.doc=Document{};app.doc.id=newID();app.doc.width=100;app.doc.height=100;app.history.clear();sync();fit();cropMouse(WM_LBUTTONDOWN,20,20);cropMouse(WM_MOUSEMOVE,80,80);cropMouse(WM_LBUTTONUP,80,80);command(CropApply);
    check(app.doc.width==60&&app.doc.layers.empty(),"crop works on empty canvas without requiring a selected layer");
    cancelCrop();crop.ratio=0;app.snapPreference.enabled=cropSavedSnap;app.doc=fixture;app.history.clear();app.maskTarget.clear();SetKeyboardState(old);command(MoveTool);sync();fit();requestRender();waitForDisplay();
}
