// Native modal counterpart of UI/CanvasSizeSheet.swift (MIT).
struct CanvasSizeDialog {
    HWND window=nullptr;CanvasSizeDraft draft;int anchor=4,extension=0;
    COLORREF custom=RGB(255,255,255),foreground,background;
    bool updating=false,done=false,accepted=false,fieldValid[2]={true,true};
    CanvasSizeDialog():draft(app.doc.width,app.doc.height,app.doc.resolution),foreground(app.color),background(app.backgroundColor){}
};
static const wchar_t* canvasAnchorNames[]={L"Top left",L"Top center",L"Top right",L"Middle left",L"Center",L"Middle right",L"Bottom left",L"Bottom center",L"Bottom right"};
static std::wstring canvasNumber(double value){wchar_t buffer[96];swprintf_s(buffer,L"%.12g",value);return buffer;}
static void refreshCanvasSize(CanvasSizeDialog& f,int edited=0){
    f.updating=true;
    for(int axis=0;axis<2;++axis)if(edited!=10+axis){SetDlgItemText(f.window,10+axis,canvasNumber(f.draft.displayed(axis==0)).c_str());f.fieldValid[axis]=true;}
    bool valid=f.fieldValid[0]&&f.fieldValid[1]&&f.draft.valid();
    auto summary=valid?std::wstring(tr(L"New canvas: "))+std::to_wstring(int(std::round(f.draft.width)))+L" × "+std::to_wstring(int(std::round(f.draft.height)))+tr(L" pixels"):
        std::wstring(tr(L"Enter valid final dimensions: 1–30000 per side, at most 200 million pixels."));
    SetDlgItemText(f.window,22,summary.c_str());EnableWindow(GetDlgItem(f.window,IDOK),valid);
    SetDlgItemText(f.window,23,tr(canvasAnchorNames[f.anchor]));
    EnableWindow(GetDlgItem(f.window,16),f.extension==5);SetDlgItemText(f.window,16,(std::wstring(tr(L"Extension Color"))+L" "+colorHex(f.custom)).c_str());
    for(int i=0;i<9;++i)InvalidateRect(GetDlgItem(f.window,100+i),nullptr,FALSE);
    f.updating=false;
}
static bool readCanvasDimension(CanvasSizeDialog& f,int id){
    try {auto input=text(GetDlgItem(f.window,id));size_t used=0;double n=std::stod(input,&used);if(used!=input.size()||!std::isfinite(n))throw std::runtime_error("Invalid number.");f.draft.set(n,id==10);f.fieldValid[id-10]=true;}
    catch(...){f.fieldValid[id-10]=false;}
    refreshCanvasSize(f,id);return f.fieldValid[0]&&f.fieldValid[1]&&f.draft.valid();
}
static CanvasSizeOptions canvasDialogOptions(const CanvasSizeDialog& f){
    if(!f.fieldValid[0]||!f.fieldValid[1]||!f.draft.valid())throw std::runtime_error("Enter valid final canvas dimensions.");
    CanvasSizeOptions options{int(std::round(f.draft.width)),int(std::round(f.draft.height)),f.anchor};
    if(f.extension){COLORREF c=f.extension==1?f.foreground:f.extension==2?f.background:f.extension==3?RGB(0,0,0):f.extension==4?RGB(255,255,255):f.custom;options.fill=solid(GetRValue(c),GetGValue(c),GetBValue(c));}
    return options;
}
static LRESULT CALLBACK CanvasSizeProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto f=reinterpret_cast<CanvasSizeDialog*>(GetWindowLongPtr(w,GWLP_USERDATA));
    if(m==WM_NCCREATE){f=static_cast<CanvasSizeDialog*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);f->window=w;SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(f));}if(!f)return DefWindowProc(w,m,wp,lp);
    switch(m){
    case WM_CREATE:{darkFrame(w);f->updating=true;
        auto add=[&](const wchar_t* cls,const wchar_t* caption,int id,int x,int y,int width,int height,DWORD style=0){HWND h=CreateWindowEx(0,cls,tr(caption),WS_CHILD|WS_VISIBLE|style,app.u(x),app.u(y),app.u(width),app.u(height),w,HMENU(INT_PTR(id)),app.instance,nullptr);SendMessage(h,WM_SETFONT,WPARAM(app.font),TRUE);SetWindowTheme(h,L"",L"");darkcombo::attach(h);return h;};
        add(L"STATIC",L"",20,20,20,600,25);auto current=std::wstring(tr(L"Current canvas: "))+std::to_wstring(f->draft.originalWidth)+L" × "+std::to_wstring(f->draft.originalHeight)+tr(L" pixels");SetDlgItemText(w,20,current.c_str());
        add(L"STATIC",L"Units",21,20,63,96,25);auto units=add(L"COMBOBOX",L"",12,130,58,180,230,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);for(auto label:{L"Pixels",L"Percent",L"Inches",L"Centimeters"})SendMessage(units,CB_ADDSTRING,0,LPARAM(tr(label)));SendMessage(units,CB_SETCURSEL,0,0);
        add(L"STATIC",L"Width",24,20,103,100,25);add(L"EDIT",L"",10,130,98,180,30,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);
        add(L"STATIC",L"Height",25,20,145,100,25);add(L"EDIT",L"",11,130,140,180,30,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);
        add(L"BUTTON",L"Relative to current dimensions",13,340,100,280,30,BS_AUTOCHECKBOX|WS_TABSTOP);add(L"BUTTON",L"Lock original aspect ratio",14,340,140,280,30,BS_AUTOCHECKBOX|WS_TABSTOP);
        add(L"STATIC",L"",22,20,190,600,44);add(L"STATIC",L"Anchor",26,20,246,130,25);add(L"STATIC",L"",23,165,246,450,25);
        for(int i=0;i<9;++i)add(L"BUTTON",canvasAnchorNames[i],100+i,20+(i%3)*39,278+(i/3)*38,34,34,BS_OWNERDRAW|WS_TABSTOP);
        add(L"STATIC",L"Keeps this point fixed. Artwork is not scaled; cropped content stays outside the canvas.",27,165,278,450,62);
        add(L"STATIC",L"Canvas extension",28,165,344,190,25);auto extension=add(L"COMBOBOX",L"",15,165,373,205,240,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);for(auto label:{L"Transparent",L"Foreground",L"Background",L"Black",L"White",L"Custom"})SendMessage(extension,CB_ADDSTRING,0,LPARAM(tr(label)));SendMessage(extension,CB_SETCURSEL,0,0);
        add(L"BUTTON",L"Extension Color",16,390,372,230,32,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"Cancel",IDCANCEL,400,430,100,34,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"OK",IDOK,520,430,100,34,BS_OWNERDRAW|WS_TABSTOP);dialogButtonFooter(w,app.dpi,620,430,34);
        refreshCanvasSize(*f);return 0;}
    case WM_COMMAND:{if(f->updating)return 0;int id=LOWORD(wp),event=HIWORD(wp);
        if((id==10||id==11)&&event==EN_CHANGE){readCanvasDimension(*f,id);return 0;}
        if(id==12&&event==CBN_SELCHANGE){f->draft.unit=CanvasUnit(SendMessage(GetDlgItem(w,12),CB_GETCURSEL,0,0));refreshCanvasSize(*f);}
        else if(id==13){f->draft.relative=SendMessage(GetDlgItem(w,13),BM_GETCHECK,0,0)==BST_CHECKED;refreshCanvasSize(*f);}
        else if(id==14){f->draft.locked=SendMessage(GetDlgItem(w,14),BM_GETCHECK,0,0)==BST_CHECKED;if(f->draft.locked)f->draft.set(f->draft.displayed(true),true);refreshCanvasSize(*f);}
        else if(id>=100&&id<109){f->anchor=id-100;refreshCanvasSize(*f);}
        else if(id==15&&event==CBN_SELCHANGE){f->extension=int(SendMessage(GetDlgItem(w,15),CB_GETCURSEL,0,0));refreshCanvasSize(*f);}
        else if(id==16&&f->extension==5){showColorPicker({},false,&f->custom,w);refreshCanvasSize(*f);}
        else if(id==IDCANCEL)f->done=true;
        else if(id==IDOK&&f->fieldValid[0]&&f->fieldValid[1]&&f->draft.valid())f->accepted=f->done=true;
        return 0;}
    case WM_CLOSE:f->done=true;return 0;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:{auto dc=HDC(wp);SetTextColor(dc,RGB(224,224,224));SetBkColor(dc,m==WM_CTLCOLOREDIT?RGB(30,30,30):RGB(40,40,40));return LRESULT(m==WM_CTLCOLOREDIT?app.fieldBrush:app.panelBrush);}
    case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);int saved=SaveDC(d.hDC);bool anchor=d.CtlID>=100&&d.CtlID<109,selected=anchor&&int(d.CtlID-100)==f->anchor;SetDCBrushColor(d.hDC,selected?RGB(57,91,122):d.itemState&ODS_SELECTED?RGB(57,78,100):RGB(56,56,56));FillRect(d.hDC,&d.rcItem,HBRUSH(GetStockObject(DC_BRUSH)));SetDCBrushColor(d.hDC,d.itemState&ODS_DISABLED?RGB(65,65,65):RGB(94,94,94));FrameRect(d.hDC,&d.rcItem,HBRUSH(GetStockObject(DC_BRUSH)));
        if(anchor){int cx=(d.rcItem.left+d.rcItem.right)/2,cy=(d.rcItem.top+d.rcItem.bottom)/2,r=app.u(5);auto pen=CreatePen(PS_SOLID,app.u(1),RGB(225,225,225));SelectObject(d.hDC,pen);SelectObject(d.hDC,selected?GetStockObject(WHITE_BRUSH):GetStockObject(NULL_BRUSH));Ellipse(d.hDC,cx-r,cy-r,cx+r,cy+r);RestoreDC(d.hDC,saved);DeleteObject(pen);}
        else {SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,d.itemState&ODS_DISABLED?RGB(125,125,125):RGB(225,225,225));SelectObject(d.hDC,app.font);auto caption=text(d.hwndItem);DrawText(d.hDC,caption.c_str(),-1,&d.rcItem,DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);RestoreDC(d.hDC,saved);}
        if(d.itemState&ODS_FOCUS)DrawFocusRect(d.hDC,&d.rcItem);return TRUE;}
    }return DefWindowProc(w,m,wp,lp);
}
static std::optional<CanvasSizeOptions> showCanvasSize(const std::function<void(CanvasSizeDialog&)>& onCreated={}){
    CanvasSizeDialog f;RECT parent;GetWindowRect(app.window,&parent);WNDCLASS wc{};wc.lpfnWndProc=CanvasSizeProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorCanvasSize";wc.hbrBackground=app.panelBrush;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=HICON(GetClassLongPtr(app.window,GCLP_HICON));RegisterClass(&wc);
    RECT size{0,0,app.u(640),app.u(480)};AdjustWindowRectEx(&size,WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_DLGMODALFRAME);int width=size.right-size.left,height=size.bottom-size.top;
    f.window=CreateWindowEx(WS_EX_DLGMODALFRAME,L"CompositorCanvasSize",tr(L"Canvas Size"),WS_CAPTION|WS_SYSMENU,(parent.left+parent.right-width)/2,(parent.top+parent.bottom-height)/2,width,height,app.window,nullptr,app.instance,&f);
    if(!f.window)throw std::runtime_error("Cannot open dialog.");EnableWindow(app.window,FALSE);ShowWindow(f.window,SW_SHOW);SetFocus(GetDlgItem(f.window,10));SendMessage(GetDlgItem(f.window,10),EM_SETSEL,0,-1);
    try {if(onCreated)onCreated(f);MSG msg;while(!f.done){int result=GetMessage(&msg,nullptr,0,0);if(result<=0){if(!result)PostQuitMessage(int(msg.wParam));break;}if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE){f.done=true;continue;}if(msg.message==WM_KEYDOWN&&msg.wParam==VK_RETURN){SendMessage(f.window,WM_COMMAND,IDOK,0);continue;}if(!IsDialogMessage(f.window,&msg)){TranslateMessage(&msg);DispatchMessage(&msg);}}}
    catch(...){EnableWindow(app.window,TRUE);DestroyWindow(f.window);SetActiveWindow(app.window);throw;}
    auto result=f.accepted?std::optional<CanvasSizeOptions>(canvasDialogOptions(f)):std::nullopt;EnableWindow(app.window,TRUE);DestroyWindow(f.window);SetActiveWindow(app.window);SetFocus(app.canvas);return result;
}
static bool applyCanvasSize(const CanvasSizeOptions& options){
    Document next=app.doc;if(!resizeCanvas(next,options))return false;if(next.layers.size()>app.doc.layers.size())next.layers.front().name=tr(L"Canvas Extension");
    auto selection=app.selection;app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();commit(std::move(next),std::move(selection));fit();refreshBrushPointer();return true;
}
