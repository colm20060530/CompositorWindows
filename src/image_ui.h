// Native counterpart of ImageSizeSheet.swift and TrimSheet.swift (MIT).
struct ImageSheet {
    HWND window=nullptr;int kind=0;ImageSizeDraft draft;ResizeSampling sampling=ResizeSampling::High;TrimOptions trim;
    bool updating=false,done=false,accepted=false,validFields[3]={true,true,true};
    int amount=5,amountLimit=250;const wchar_t* amountCaption=L"Feather Selection";
    ImageSheet(int mode):kind(mode),draft(app.doc.width,app.doc.height,app.doc.resolution){}
};
static void refreshImageSheet(ImageSheet& f,int edited=0){
    f.updating=true;
    if(f.kind==0){
        for(int i=0;i<3;++i)if(edited!=10+i){SetDlgItemText(f.window,10+i,canvasNumber(i==2?f.draft.resolution:f.draft.displayed(i==0)).c_str());f.validFields[i]=true;}
        bool valid=f.validFields[0]&&f.validFields[1]&&f.validFields[2]&&f.draft.valid();EnableWindow(GetDlgItem(f.window,IDOK),valid);
        std::wstring summary=valid?std::wstring(tr(L"New canvas: "))+std::to_wstring(int(std::round(f.draft.width)))+L" × "+std::to_wstring(int(std::round(f.draft.height)))+tr(L" pixels"):tr(L"Use valid dimensions and 1–9600 pixels/inch.");SetDlgItemText(f.window,25,summary.c_str());
        SendMessage(GetDlgItem(f.window,15),BM_SETCHECK,f.draft.locked?BST_CHECKED:BST_UNCHECKED,0);SendMessage(GetDlgItem(f.window,16),BM_SETCHECK,f.draft.resample?BST_CHECKED:BST_UNCHECKED,0);
        EnableWindow(GetDlgItem(f.window,15),f.draft.resample);EnableWindow(GetDlgItem(f.window,17),f.draft.resample);
        SetDlgItemText(f.window,24,tr(f.draft.resample?L"Resizes each layer and applies existing transforms. Undo restores originals.":L"Only print size and resolution change. Pixels stay unchanged."));
    }else if(f.kind==1)EnableWindow(GetDlgItem(f.window,IDOK),f.trim.any());
    else if(f.kind==3){auto input=text(GetDlgItem(f.window,10));bool valid=!input.empty()&&input.size()<=3&&std::all_of(input.begin(),input.end(),[](wchar_t c){return c>=L'0'&&c<=L'9';});int amount=valid?std::stoi(input):0;valid=valid&&amount>=1&&amount<=f.amountLimit;if(valid)f.amount=amount;EnableWindow(GetDlgItem(f.window,IDOK),valid);}
    f.updating=false;
}
static void rebuildImageUnits(ImageSheet& f){f.updating=true;auto combo=GetDlgItem(f.window,13);SendMessage(combo,CB_RESETCONTENT,0,0);for(auto label:{L"Pixels",L"Percent",L"Inches",L"Centimeters"}){if(!f.draft.resample&&(label==std::wstring(L"Pixels")||label==std::wstring(L"Percent")))continue;SendMessage(combo,CB_ADDSTRING,0,LPARAM(tr(label)));}SendMessage(combo,CB_SETCURSEL,int(f.draft.unit)-(f.draft.resample?0:2),0);f.updating=false;}
static void cancelImageSheet(ImageSheet& f){f.done=true;}
static LRESULT CALLBACK ImageSheetProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto f=reinterpret_cast<ImageSheet*>(GetWindowLongPtr(w,GWLP_USERDATA));if(m==WM_NCCREATE){f=static_cast<ImageSheet*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);f->window=w;SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(f));}if(!f)return DefWindowProc(w,m,wp,lp);
    switch(m){
    case WM_CREATE:{darkFrame(w);f->updating=true;
        auto add=[&](const wchar_t* cls,const wchar_t* caption,int id,int x,int y,int width,int height,DWORD style=0){auto h=CreateWindowEx(0,cls,tr(caption),WS_CHILD|WS_VISIBLE|style,app.u(x),app.u(y),app.u(width),app.u(height),w,HMENU(INT_PTR(id)),app.instance,nullptr);if(!h)throw std::runtime_error("Cannot create Windows control.");SendMessage(h,WM_SETFONT,WPARAM(app.font),TRUE);SetWindowTheme(h,L"",L"");darkcombo::attach(h);return h;};
        if(f->kind==0){
            add(L"STATIC",L"",20,20,18,450,26);auto current=std::wstring(tr(L"Current canvas: "))+std::to_wstring(f->draft.originalWidth)+L" × "+std::to_wstring(f->draft.originalHeight)+tr(L" pixels");SetDlgItemText(w,20,current.c_str());
            add(L"STATIC",L"Units",21,20,58,130,26);add(L"COMBOBOX",L"",13,160,54,310,200,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);
            add(L"STATIC",L"Width",22,20,100,130,26);add(L"EDIT",L"",10,160,96,310,30,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);
            add(L"STATIC",L"Height",23,20,140,130,26);add(L"EDIT",L"",11,160,136,310,30,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);
            add(L"BUTTON",L"Lock aspect ratio",15,160,176,310,26,BS_AUTOCHECKBOX|WS_TABSTOP);
            add(L"STATIC",L"Resolution",26,20,220,130,26);add(L"EDIT",L"",12,160,216,180,30,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);add(L"STATIC",L"pixels/inch",27,350,220,130,26);
            add(L"BUTTON",L"Resample",16,20,262,140,26,BS_AUTOCHECKBOX|WS_TABSTOP);auto sampling=add(L"COMBOBOX",L"",17,160,258,310,200,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);for(auto label:{L"Nearest",L"Smooth",L"High quality"})SendMessage(sampling,CB_ADDSTRING,0,LPARAM(tr(label)));SendMessage(sampling,CB_SETCURSEL,2,0);
            add(L"STATIC",L"",24,20,304,450,55);add(L"STATIC",L"",25,20,368,450,50);rebuildImageUnits(*f);
            add(L"BUTTON",L"Cancel",IDCANCEL,250,426,100,34,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"Resize",IDOK,370,426,100,34,BS_OWNERDRAW|WS_TABSTOP);
        }else if(f->kind==1){
            add(L"STATIC",L"Based On",20,20,22,360,26);auto basis=add(L"COMBOBOX",L"",30,20,56,360,200,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);for(auto label:{L"Transparent Pixels",L"Top Left Pixel Color",L"Bottom Right Pixel Color"})SendMessage(basis,CB_ADDSTRING,0,LPARAM(tr(label)));SendMessage(basis,CB_SETCURSEL,0,0);
            add(L"STATIC",L"Trim Away",21,20,107,360,26);int i=0;for(auto label:{L"Top",L"Bottom",L"Left",L"Right"}){auto h=add(L"BUTTON",label,31+i,20+(i%2)*185,147+(i/2)*38,170,28,BS_AUTOCHECKBOX|WS_TABSTOP);SendMessage(h,BM_SETCHECK,BST_CHECKED,0);++i;}
            add(L"STATIC",L"Trims the visible composite; layer pixels stay available outside the canvas.",24,20,234,360,68);
            add(L"BUTTON",L"Cancel",IDCANCEL,160,314,100,34,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"OK",IDOK,280,314,100,34,BS_OWNERDRAW|WS_TABSTOP);
        }else if(f->kind==3){add(L"STATIC",L"Radius (pixels)",20,20,24,155,28);add(L"EDIT",L"",10,185,20,210,30,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);SetDlgItemText(w,10,std::to_wstring(f->amount).c_str());
            add(L"STATIC",f->amountLimit==250?L"1–250 pixels. Repeated feathering softens further.":L"1–500 pixels. Changes the selection outline.",24,20,67,375,55);
            add(L"BUTTON",L"Cancel",IDCANCEL,175,130,100,32,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"OK",IDOK,295,130,100,32,BS_OWNERDRAW|WS_TABSTOP);
        }
        if(f->kind==0)dialogButtonFooter(w,app.dpi,470,426,34);else if(f->kind==1)dialogButtonFooter(w,app.dpi,380,314,34);else if(f->kind==3)dialogButtonFooter(w,app.dpi,395,130);refreshImageSheet(*f);return 0;}
    case WM_COMMAND:{if(f->updating)return 0;int id=LOWORD(wp),event=HIWORD(wp);
        if(f->kind==3&&id==10&&event==EN_CHANGE){refreshImageSheet(*f);return 0;}
        if(f->kind==0){if(id>=10&&id<=12&&event==EN_CHANGE){try{auto input=text(GetDlgItem(w,id));size_t used=0;double n=std::stod(input,&used);if(used!=input.size()||!std::isfinite(n))throw std::runtime_error("Invalid numeric input.");if(id==12)f->draft.setResolution(n);else f->draft.setDimension(n,id==10);f->validFields[id-10]=true;}catch(...){f->validFields[id-10]=false;}refreshImageSheet(*f,id);return 0;}
            if(id==13&&event==CBN_SELCHANGE){f->draft.unit=CanvasUnit(int(SendMessage(GetDlgItem(w,13),CB_GETCURSEL,0,0))+(f->draft.resample?0:2));refreshImageSheet(*f);}
            else if(id==15){f->draft.locked=SendMessage(GetDlgItem(w,15),BM_GETCHECK,0,0)==BST_CHECKED;refreshImageSheet(*f);}
            else if(id==16){f->draft.setResample(SendMessage(GetDlgItem(w,16),BM_GETCHECK,0,0)==BST_CHECKED);rebuildImageUnits(*f);refreshImageSheet(*f);}
            else if(id==17&&event==CBN_SELCHANGE)f->sampling=ResizeSampling(SendMessage(GetDlgItem(w,17),CB_GETCURSEL,0,0));
        }else if(f->kind==1){if(id==30&&event==CBN_SELCHANGE)f->trim.basedOn=TrimBasedOn(SendMessage(GetDlgItem(w,30),CB_GETCURSEL,0,0));else if(id>=31&&id<=34){bool enabled=SendMessage(GetDlgItem(w,id),BM_GETCHECK,0,0)==BST_CHECKED;if(id==31)f->trim.top=enabled;else if(id==32)f->trim.bottom=enabled;else if(id==33)f->trim.left=enabled;else f->trim.right=enabled;refreshImageSheet(*f);}}
        if(id==IDCANCEL)cancelImageSheet(*f);else if(id==IDOK&&IsWindowEnabled(GetDlgItem(w,IDOK)))f->accepted=f->done=true;return 0;}
    case WM_CLOSE:cancelImageSheet(*f);return 0;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:{auto dc=HDC(wp);SetTextColor(dc,RGB(225,225,225));SetBkColor(dc,m==WM_CTLCOLOREDIT?RGB(30,30,30):RGB(40,40,40));return LRESULT(m==WM_CTLCOLOREDIT?app.fieldBrush:app.panelBrush);}
    case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);int saved=SaveDC(d.hDC);SetDCBrushColor(d.hDC,d.itemState&ODS_SELECTED?RGB(57,78,100):RGB(56,56,56));FillRect(d.hDC,&d.rcItem,HBRUSH(GetStockObject(DC_BRUSH)));SetDCBrushColor(d.hDC,d.itemState&ODS_DISABLED?RGB(65,65,65):RGB(94,94,94));FrameRect(d.hDC,&d.rcItem,HBRUSH(GetStockObject(DC_BRUSH)));SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,d.itemState&ODS_DISABLED?RGB(125,125,125):RGB(225,225,225));SelectObject(d.hDC,app.font);auto caption=text(d.hwndItem);DrawText(d.hDC,caption.c_str(),-1,&d.rcItem,DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);if(d.itemState&ODS_FOCUS)DrawFocusRect(d.hDC,&d.rcItem);RestoreDC(d.hDC,saved);return TRUE;}
    }return DefWindowProc(w,m,wp,lp);
}
static void openImageSheet(ImageSheet& f){
    if(f.kind!=0&&f.kind!=1&&f.kind!=3)throw std::runtime_error("Cannot open dialog.");
    WNDCLASS wc{};wc.lpfnWndProc=ImageSheetProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorImageSheet";wc.hbrBackground=app.panelBrush;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=HICON(GetClassLongPtr(app.window,GCLP_HICON));RegisterClass(&wc);
    RECT parent;GetWindowRect(app.window,&parent);RECT size{0,0,app.u(f.kind==0?490:f.kind==1?400:420),app.u(f.kind==0?480:f.kind==1?368:182)};AdjustWindowRectEx(&size,WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_DLGMODALFRAME);int width=size.right-size.left,height=size.bottom-size.top;
    f.window=CreateWindowEx(WS_EX_DLGMODALFRAME,wc.lpszClassName,tr(f.kind==0?L"Image Size":f.kind==1?L"Trim":f.amountCaption),WS_CAPTION|WS_SYSMENU,(parent.left+parent.right-width)/2,(parent.top+parent.bottom-height)/2,width,height,app.window,nullptr,app.instance,&f);
    if(!f.window)throw std::runtime_error("Cannot open dialog.");EnableWindow(app.window,FALSE);ShowWindow(f.window,SW_SHOW);SetFocus(GetDlgItem(f.window,f.kind==0||f.kind==3?10:f.kind==1?30:IDCANCEL));if(f.kind==3)SendDlgItemMessage(f.window,10,EM_SETSEL,0,-1);
}
static void closeImageSheet(ImageSheet& f){EnableWindow(app.window,TRUE);DestroyWindow(f.window);SetActiveWindow(app.window);SetFocus(app.canvas);}
static bool showImageSheet(ImageSheet& f,const std::function<void(ImageSheet&)>& callback={}){
    openImageSheet(f);try{if(callback)callback(f);MSG msg;while(!f.done){int result=GetMessage(&msg,nullptr,0,0);if(result<=0){if(!result)PostQuitMessage(int(msg.wParam));break;}if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE){cancelImageSheet(f);continue;}if(msg.message==WM_KEYDOWN&&msg.wParam==VK_RETURN){SendMessage(f.window,WM_COMMAND,IDOK,0);continue;}if(!IsDialogMessage(f.window,&msg)){TranslateMessage(&msg);DispatchMessage(&msg);}}}catch(...){closeImageSheet(f);throw;}closeImageSheet(f);return f.accepted;
}
static bool runImageOperation(const std::function<bool(Document&,const std::atomic<bool>*)>& action,const std::function<void(QuietTask&)>& started={}){
    if(app.pixelMoveBusy||activeQuietTask)return false;auto before=app.doc;auto selected=app.selection;
    auto result=runQuietTask<std::pair<Document,bool>>([before,action](const std::atomic<bool>* cancel)mutable{bool changed=action(before,cancel);return std::make_pair(std::move(before),changed);},started);
    if(!result||!result->second)return false;
    app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();commit(std::move(result->first),std::move(selected));fit();refreshBrushPointer();return true;
}
static void imageSizeCommand(){ImageSheet f(0);if(showImageSheet(f)){ImageSizeOptions options{int(std::round(f.draft.width)),int(std::round(f.draft.height)),f.draft.resolution,f.sampling};runImageOperation([options](Document& d,const std::atomic<bool>* c){return resizeImage(d,options,c);});}}
static void trimCommand(){ImageSheet f(1);if(showImageSheet(f))runImageOperation([options=f.trim](Document& d,const std::atomic<bool>* c){return trimImage(d,options,c);});}
