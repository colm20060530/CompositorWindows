// MIT FilterSheet / automatic filters: one full-resolution immutable result is
// shared by preview and confirmation. Reuse the editor's view-only panel host.
struct ContentFillSheet:LevelsSheet {bool canceling=false,changed=false;};
static void contentFillStatus(ContentFillSheet& f){
    levelsText(f,16,std::wstring(f.preview?L"✓ ":L"□ ")+tr(L"Preview"));
    auto status=f.canceling?tr(L"Canceling fill; waiting for the current source calculation..."):!f.failure.empty()?f.failure.c_str():!f.ready?tr(L"Reconstructing the selection from surrounding pixels..."):f.changed?tr(L"Full-resolution preview ready. OK applies this result."):tr(L"No pixels changed.");
    levelsText(f,19,status);levelsEnable(f,IDOK,f.ready&&f.failure.empty()&&!f.canceling);levelsEnable(f,16,!f.canceling);levelsEnable(f,IDCANCEL,!f.canceling);
}
static void contentFillPreview(ContentFillSheet& f){
    if(f.preview&&f.ready&&f.changed&&f.result&&!f.canceling){const auto& layer=f.result->layers[f.result->active];app.levelsSource=layer;app.levelsPreview=layer.image;app.levelsLayer=layer.id;requestRender();}
    else clearLevelsPreview();
}
static void contentFillTick(ContentFillSheet& f){
    if(!levelsReady(f.commitWork))return;
    try{f.result=f.commitWork.get();f.changed=f.result.has_value();f.ready=true;
        if(app.doc.id!=f.original.id||app.doc.revision!=f.original.revision)throw std::runtime_error("Document changed during image operation.");
    }catch(const std::exception& e){f.failure=tr(wide(e.what()).c_str());f.result.reset();f.changed=false;f.ready=false;}
    if(f.canceling){f.done=true;return;}contentFillPreview(f);contentFillStatus(f);
}
static LRESULT CALLBACK ContentFillProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto f=reinterpret_cast<ContentFillSheet*>(GetWindowLongPtr(w,GWLP_USERDATA));if(m==WM_NCCREATE){f=static_cast<ContentFillSheet*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);f->window=w;SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(f));}if(!f)return DefWindowProc(w,m,wp,lp);
    try{switch(m){
    case WM_CREATE:{darkFrame(w);auto add=[&](const wchar_t* cls,const wchar_t* caption,int id,int x,int y,int width,int height,DWORD style){auto h=CreateWindowEx(0,cls,tr(caption),WS_CHILD|WS_VISIBLE|style,app.u(x),app.u(y),app.u(width),app.u(height),w,HMENU(INT_PTR(id)),app.instance,nullptr);if(!h)throw std::runtime_error("Cannot create Windows control.");SendMessage(h,WM_SETFONT,WPARAM(app.font),TRUE);SetWindowTheme(h,L"",L"");return h;};
        add(L"STATIC",L"Fill the selection using surrounding pixels from this layer.",30,22,22,396,54,SS_OWNERDRAW);
        add(L"STATIC",L"",19,22,82,396,100,SS_OWNERDRAW);
        add(L"BUTTON",L"Preview",16,22,190,150,34,BS_OWNERDRAW|WS_TABSTOP);
        add(L"BUTTON",L"Cancel",IDCANCEL,22,244,110,36,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"OK",IDOK,308,244,110,36,BS_OWNERDRAW|WS_TABSTOP);dialogButtonRow(w,app.dpi,22,190,396,34,{16});dialogButtonFooter(w,app.dpi,418,244,36,110);contentFillStatus(*f);return 0;}
    case WM_TIMER:if(wp==1)contentFillTick(*f);return 0;
    case WM_COMMAND:{int id=LOWORD(wp);if(id==16&&!f->canceling){f->preview=!f->preview;contentFillPreview(*f);contentFillStatus(*f);}else if(id==IDOK&&f->ready&&f->failure.empty()&&!f->canceling){f->accepted=true;f->done=true;}else if(id==IDCANCEL){f->canceling=true;f->cancel->store(true);f->done=!f->commitWork.valid();clearLevelsPreview();contentFillStatus(*f);}return 0;}
    case WM_CLOSE:SendMessage(w,WM_COMMAND,IDCANCEL,0);return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps;auto dc=BeginPaint(w,&ps);RECT r{};GetClientRect(w,&r);FillRect(dc,&r,app.panelBrush);EndPaint(w,&ps);return 0;}
    case WM_PRINTCLIENT:{RECT r{};GetClientRect(w,&r);FillRect(HDC(wp),&r,app.panelBrush);return 0;}
    case WM_DRAWITEM:drawLevelsItem(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:SetBkColor(HDC(wp),RGB(40,40,40));SetTextColor(HDC(wp),RGB(225,225,225));return LRESULT(app.panelBrush);
    }}catch(const std::exception& e){f->failure=tr(wide(e.what()).c_str());if(m==WM_CREATE)return -1;contentFillStatus(*f);}return DefWindowProc(w,m,wp,lp);
}
static bool showContentFillSheet(const std::function<void(ContentFillSheet&)>& inspect={}){
    if(app.levelsWindow||!canContentFill(app.doc,maskSelected(),multipleLayers()))return false;ContentFillSheet f;
    auto close=[&]{f.cancel->store(true);if(f.commitWork.valid())f.commitWork.wait();SendMessage(app.canvas,WM_CANCELMODE,0,0);RemoveWindowSubclass(app.canvas,LevelsCanvasProc,83);app.levelsWindow=nullptr;clearLevelsPreview();app.levelsSource.reset();app.levelsLayer.clear();for(auto c:f.enabledControls)if(IsWindow(c.first))EnableWindow(c.first,c.second);for(auto state:f.menus)EnableMenuItem(state.menu,state.position,MF_BYPOSITION|state.flags);DrawMenuBar(app.window);if(f.window){KillTimer(f.window,1);DestroyWindow(f.window);}SetActiveWindow(app.window);SetFocus(app.canvas);};
    try{
        WNDCLASS wc{};wc.lpfnWndProc=ContentFillProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorContentFill";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=app.panelBrush;wc.hIcon=HICON(GetClassLongPtr(app.window,GCLP_HICON));RegisterClass(&wc);
        RECT parent{},r{0,0,app.u(440),app.u(302)};GetWindowRect(app.window,&parent);AdjustWindowRectEx(&r,WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_DLGMODALFRAME);int width=r.right-r.left,height=r.bottom-r.top;
        f.window=CreateWindowEx(WS_EX_DLGMODALFRAME,wc.lpszClassName,tr(L"Content-Aware Fill"),WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,std::max(parent.left,parent.right-width-app.u(24)),std::max(0L,(parent.top+parent.bottom-height)/2),width,height,app.window,nullptr,app.instance,&f);if(!f.window)throw std::runtime_error("Cannot open dialog.");
        app.levelsWindow=f.window;app.levelsLayer=f.original.layers[f.original.active].id;SetWindowSubclass(app.canvas,LevelsCanvasProc,83,DWORD_PTR(static_cast<LevelsSheet*>(&f)));app.brushHover=false;refreshBrushPointer();
        for(auto control:app.children){int id=GetDlgCtrlID(control);if(control!=app.canvas&&id!=Fit&&id!=Actual&&id!=ZoomIn&&id!=ZoomOut&&id!=Status){f.enabledControls.emplace_back(control,IsWindowEnabled(control)!=0);EnableWindow(control,FALSE);}}
        auto menu=editorMenu();for(int i=0;i<GetMenuItemCount(menu);++i){auto sub=GetSubMenu(menu,i);for(int j=0;j<GetMenuItemCount(sub);++j){UINT id=GetMenuItemID(sub,j);if(!id||id==UINT(-1)||id==Fit||id==Actual||id==ZoomIn||id==ZoomOut)continue;f.menus.push_back({sub,j,GetMenuState(sub,j,MF_BYPOSITION)&(MF_DISABLED|MF_GRAYED)});EnableMenuItem(sub,j,MF_BYPOSITION|MF_GRAYED);}}DrawMenuBar(app.window);
        auto original=f.original;auto cancel=f.cancel;f.commitWork=std::async(std::launch::async,[original,cancel]{return contentFillDocument(original,cancel.get());});if(!SetTimer(f.window,1,16,nullptr))throw std::runtime_error("Cannot start fill preview timer.");ShowWindow(f.window,SW_SHOW);SetFocus(GetDlgItem(f.window,IDCANCEL));if(inspect)inspect(f);
        MSG message{};while(!f.done){int n=GetMessage(&message,nullptr,0,0);if(n<=0){if(!n)PostQuitMessage(int(message.wParam));f.cancel->store(true);break;}if(!levelsMessage(f,message)){TranslateMessage(&message);DispatchMessage(&message);}}
    }catch(...){close();throw;}close();if(f.accepted&&f.result){if(app.doc.id!=f.original.id||app.doc.revision!=f.original.revision)throw std::runtime_error("Document changed during image operation.");app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();commit(std::move(*f.result),app.selection);}return f.accepted;
}
