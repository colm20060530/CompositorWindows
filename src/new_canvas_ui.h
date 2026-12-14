// Native counterpart of UI/NewCanvasSheet.swift (MIT).
enum class NewCanvasAction {Create,Open,Import};
struct NewCanvasResult {NewCanvasOptions options;NewCanvasAction action=NewCanvasAction::Create;};
struct NewCanvasDialog {
    HWND window=nullptr;NewCanvasDraft draft;std::optional<std::pair<int,int>> clipboard;
    bool updating=false,done=false;std::optional<NewCanvasResult> result;
};
static void refreshNewCanvas(NewCanvasDialog& f,bool fieldsChanged=false){
    f.updating=true;
    if(fieldsChanged){SetDlgItemText(f.window,10,f.draft.width.c_str());SetDlgItemText(f.window,11,f.draft.height.c_str());}
    for(auto entry:{std::pair<int,int>{12,int(f.draft.unit)},{13,f.draft.resolution==300?1:0},{14,int(f.draft.background)}})if(SendDlgItemMessage(f.window,entry.first,CB_GETCURSEL,0,0)!=entry.second)SendDlgItemMessage(f.window,entry.first,CB_SETCURSEL,entry.second,0);
    auto options=f.draft.options();EnableWindow(GetDlgItem(f.window,IDOK),bool(options));
    std::wstring summary=options?std::to_wstring(options->width)+L" × "+std::to_wstring(options->height)+tr(L" pixels")+L" · "+std::to_wstring(int(options->resolution))+L" DPI":tr(L"Enter valid final dimensions: 1–30000 per side, at most 200 million pixels.");
    if(text(GetDlgItem(f.window,30))!=summary)SetDlgItemText(f.window,30,summary.c_str());
    int preset=f.draft.preset();std::wstring caption=std::wstring(tr(L"Preset sizes"))+L": "+(preset<0?tr(L"Custom"):tr(canvasPresets()[preset].title));
    if(text(GetDlgItem(f.window,15))!=caption)SetDlgItemText(f.window,15,caption.c_str());f.updating=false;
}
static void chooseNewCanvasPreset(NewCanvasDialog& f){
    HMENU menu=CreatePopupMenu();if(!menu)return;int selected=f.draft.preset();
    AppendMenu(menu,MF_STRING|(selected<0?MF_CHECKED:0),100,tr(L"Custom"));int group=-1;
    for(size_t i=0;i<canvasPresets().size();++i){const auto& p=canvasPresets()[i];if(p.group!=group){AppendMenu(menu,MF_SEPARATOR,0,nullptr);group=p.group;}
        auto label=std::wstring(tr(p.title))+L"  "+std::to_wstring(p.width)+L" × "+std::to_wstring(p.height);AppendMenu(menu,MF_STRING|(selected==int(i)?MF_CHECKED:0),UINT_PTR(101+i),label.c_str());}
    darkmenu::apply(menu);RECT button{};GetWindowRect(GetDlgItem(f.window,15),&button);int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_LEFTALIGN|TPM_TOPALIGN,button.left,button.bottom,0,f.window,nullptr);darkmenu::forget(menu);DestroyMenu(menu);
    if(choice>=101&&choice<101+int(canvasPresets().size())){const auto& p=canvasPresets()[choice-101];f.draft.setPixels(p.width,p.height);refreshNewCanvas(f,true);}
}
static LRESULT CALLBACK NewCanvasProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto f=reinterpret_cast<NewCanvasDialog*>(GetWindowLongPtr(w,GWLP_USERDATA));
    if(m==WM_NCCREATE){f=static_cast<NewCanvasDialog*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);f->window=w;SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(f));}if(!f)return DefWindowProc(w,m,wp,lp);
    switch(m){
    case WM_CREATE:{darkFrame(w);f->updating=true;
        auto add=[&](const wchar_t* cls,const wchar_t* caption,int id,int x,int y,int width,int height,DWORD style=0){auto h=CreateWindowEx(0,cls,tr(caption),WS_CHILD|WS_VISIBLE|style,app.u(x),app.u(y),app.u(width),app.u(height),w,HMENU(INT_PTR(id)),app.instance,nullptr);SendMessage(h,WM_SETFONT,WPARAM(app.font),TRUE);SetWindowTheme(h,L"",L"");darkcombo::attach(h);return h;};
        add(L"BUTTON",L"Preset sizes",15,24,20,472,34,BS_OWNERDRAW|WS_TABSTOP);
        add(L"STATIC",L"Width",32,24,72,220,22);add(L"STATIC",L"Height",33,272,72,220,22);
        add(L"EDIT",L"",10,24,98,224,36,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);add(L"EDIT",L"",11,272,98,224,36,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);
        add(L"STATIC",L"Units",34,24,150,144,22);add(L"STATIC",L"Resolution",35,188,150,120,22);add(L"STATIC",L"Canvas background",36,332,150,164,22);
        auto units=add(L"COMBOBOX",L"",12,24,178,144,180,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);for(auto label:{L"Pixels",L"Inches",L"Centimeters",L"Millimeters"})SendMessage(units,CB_ADDSTRING,0,LPARAM(tr(label)));
        auto dpi=add(L"COMBOBOX",L"",13,188,178,124,120,CBS_DROPDOWNLIST|WS_TABSTOP);for(auto label:{L"72 DPI",L"300 DPI"})SendMessage(dpi,CB_ADDSTRING,0,LPARAM(label));
        auto background=add(L"COMBOBOX",L"",14,332,178,164,150,CBS_DROPDOWNLIST|WS_TABSTOP);for(auto label:{L"Transparent",L"White",L"Black"})SendMessage(background,CB_ADDSTRING,0,LPARAM(tr(label)));
        add(L"STATIC",L"",30,24,226,472,40);add(L"STATIC",f->clipboard?L"Clipboard image available; choose Use clipboard size to apply it.":L"Print units use the chosen DPI; pixels keep their dimensions.",31,24,268,472,36);
        add(L"BUTTON",L"Use clipboard size",16,24,312,224,32,BS_OWNERDRAW|WS_TABSTOP);EnableWindow(GetDlgItem(w,16),bool(f->clipboard));
        add(L"BUTTON",L"Open project",20,24,366,104,34,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"Import image",21,136,366,104,34,BS_OWNERDRAW|WS_TABSTOP);
        add(L"BUTTON",L"Cancel",IDCANCEL,252,366,96,34,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"Create canvas",IDOK,360,366,136,34,BS_OWNERDRAW|WS_TABSTOP);dialogButtonRow(w,app.dpi,24,312,472,32,{16});dialogButtonRow(w,app.dpi,24,366,472,34,{20,21,IDCANCEL,IDOK},8);refreshNewCanvas(*f,true);return 0;}
    case WM_COMMAND:{if(f->updating)return 0;int id=LOWORD(wp),event=HIWORD(wp);
        if((id==10||id==11)&&event==EN_CHANGE){f->draft.width=text(GetDlgItem(w,10));f->draft.height=text(GetDlgItem(w,11));refreshNewCanvas(*f);}
        else if(id==12&&event==CBN_SELCHANGE){f->draft.switchUnit(NewCanvasUnit(SendDlgItemMessage(w,12,CB_GETCURSEL,0,0)));refreshNewCanvas(*f,true);}
        else if(id==13&&event==CBN_SELCHANGE){f->draft.resolution=SendDlgItemMessage(w,13,CB_GETCURSEL,0,0)==1?300:72;refreshNewCanvas(*f);}
        else if(id==14&&event==CBN_SELCHANGE){f->draft.background=NewCanvasBackground(SendDlgItemMessage(w,14,CB_GETCURSEL,0,0));refreshNewCanvas(*f);}
        else if(id==15)chooseNewCanvasPreset(*f);
        else if(id==16&&f->clipboard){f->draft.setPixels(f->clipboard->first,f->clipboard->second);refreshNewCanvas(*f,true);}
        else if(id==IDCANCEL)f->done=true;
        else if(id==20||id==21){f->result=NewCanvasResult{{},id==20?NewCanvasAction::Open:NewCanvasAction::Import};f->done=true;}
        else if(id==IDOK){if(auto options=f->draft.options()){f->result=NewCanvasResult{*options};f->done=true;}}
        return 0;}
    case WM_CLOSE:f->done=true;return 0;
    case WM_MEASUREITEM:darkmenu::measure(*reinterpret_cast<MEASUREITEMSTRUCT*>(lp));return TRUE;
    case WM_MENUCHAR:return darkmenu::mnemonic(HMENU(lp),wchar_t(LOWORD(wp)));
    case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);if(d.CtlType==ODT_MENU)darkmenu::draw(d);else chrome::drawButton(d);return TRUE;}
    case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:{auto dc=HDC(wp);SetTextColor(dc,RGB(224,224,224));SetBkColor(dc,m==WM_CTLCOLOREDIT?RGB(30,30,30):RGB(40,40,40));return LRESULT(m==WM_CTLCOLOREDIT?app.fieldBrush:app.panelBrush);}
    }return DefWindowProc(w,m,wp,lp);
}
static std::optional<NewCanvasResult> showNewCanvas(const std::function<void(NewCanvasDialog&)>& created={}){
    NewCanvasDialog f;try{if(app.clipboard)f.clipboard=app.clipboard->dimensions();}catch(...){/* A busy/invalid clipboard must not block New. */}
    WNDCLASS wc{};wc.lpfnWndProc=NewCanvasProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorNewCanvas";wc.hbrBackground=app.panelBrush;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=HICON(GetClassLongPtr(app.window,GCLP_HICON));RegisterClass(&wc);
    RECT parent{},size{0,0,app.u(520),app.u(424)};GetWindowRect(app.window,&parent);AdjustWindowRectEx(&size,WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_DLGMODALFRAME);int width=size.right-size.left,height=size.bottom-size.top;
    f.window=CreateWindowEx(WS_EX_DLGMODALFRAME,wc.lpszClassName,tr(L"New canvas"),WS_CAPTION|WS_SYSMENU,(parent.left+parent.right-width)/2,(parent.top+parent.bottom-height)/2,width,height,app.window,nullptr,app.instance,&f);
    if(!f.window)throw std::runtime_error("Cannot open dialog.");EnableWindow(app.window,FALSE);ShowWindow(f.window,SW_SHOW);SetFocus(GetDlgItem(f.window,10));SendDlgItemMessage(f.window,10,EM_SETSEL,0,-1);
    try{if(created)created(f);MSG msg{};while(!f.done){int result=GetMessage(&msg,nullptr,0,0);if(result<=0){if(!result)PostQuitMessage(int(msg.wParam));break;}
        if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE){f.done=true;continue;}if(msg.message==WM_KEYDOWN&&msg.wParam==VK_RETURN){SendMessage(f.window,WM_COMMAND,IDOK,0);continue;}
        if(!IsDialogMessage(f.window,&msg)){TranslateMessage(&msg);DispatchMessage(&msg);}}}
    catch(...){EnableWindow(app.window,TRUE);DestroyWindow(f.window);SetActiveWindow(app.window);throw;}
    EnableWindow(app.window,TRUE);DestroyWindow(f.window);SetActiveWindow(app.window);SetFocus(app.canvas);return f.result;
}
