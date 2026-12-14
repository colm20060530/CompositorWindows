// MIT Compositor GridSettingsSheet / TransformOverlay.drawLayoutGrid.
static COLORREF gridSwatch(const GridAppearance& appearance){auto c=appearance.color();return RGB(int(std::round(c[0]*255)),int(std::round(c[1]*255)),int(std::round(c[2]*255)));}
static const std::array<const wchar_t*,10> gridPresetNames{{L"Light Gray",L"Light Blue",L"Light Red",L"Green",L"Medium Blue",L"Yellow",L"Magenta",L"Cyan",L"Black",L"Custom"}};
static void drawLayoutGrid(ID2D1RenderTarget* target,ID2D1SolidColorBrush* brush){
    if(!app.showsGrid)return;double ox,oy;canvasOrigin(ox,oy);auto box=D2D1::RectF(float(ox),float(oy),float(ox+app.doc.width*app.zoom),float(oy+app.doc.height*app.zoom));target->PushAxisAlignedClip(box,D2D1_ANTIALIAS_MODE_ALIASED);
    auto c=app.gridAppearance.color();auto draw=[&](bool major){std::vector<double> pattern=major?app.gridAppearance.dashes():std::vector<double>{1,2};ComPtr<ID2D1StrokeStyle> stroke;
        if(!pattern.empty()){std::vector<float> dashes;for(double n:pattern)dashes.push_back(float(n*app.dpi));auto props=D2D1::StrokeStyleProperties();props.dashStyle=D2D1_DASH_STYLE_CUSTOM;app.factory->CreateStrokeStyle(props,dashes.data(),UINT32(dashes.size()),&stroke);}
        brush->SetColor(D2D1::ColorF(float(c[0]),float(c[1]),float(c[2]),float(major?app.gridAppearance.majorAlpha():app.gridAppearance.minorAlpha())));
        RECT client{};GetClientRect(app.canvas,&client);
        for(double x:app.layoutGrid.lines(app.doc.width))if(app.layoutGrid.isMajor(x)==major&&ox+x*app.zoom>=0&&ox+x*app.zoom<=client.right)target->DrawLine(D2D1::Point2F(float(ox+x*app.zoom),float(oy)),D2D1::Point2F(float(ox+x*app.zoom),box.bottom),brush,1,stroke.Get());
        for(double y:app.layoutGrid.lines(app.doc.height))if(app.layoutGrid.isMajor(y)==major&&oy+y*app.zoom>=0&&oy+y*app.zoom<=client.bottom)target->DrawLine(D2D1::Point2F(float(ox),float(oy+y*app.zoom)),D2D1::Point2F(box.right,float(oy+y*app.zoom)),brush,1,stroke.Get());
    };
    if(app.layoutGrid.step()*app.zoom/app.dpi>=4)draw(false);draw(true);target->PopAxisAlignedClip();
}
struct GridSheet {
    HWND window=nullptr;LayoutGrid grid;GridAppearance appearance;bool updating=false,valid=true,done=false,accepted=false;
    GridSheet():grid(app.layoutGrid),appearance(app.gridAppearance){}
};
static bool gridInteger(HWND window,int id,int& result){auto s=text(GetDlgItem(window,id));if(s.empty()||s.size()>4||!std::all_of(s.begin(),s.end(),[](wchar_t c){return c>=L'0'&&c<=L'9';}))return false;result=std::stoi(s);return true;}
static void previewGridSheet(GridSheet& sheet){app.layoutGrid=sheet.grid;app.gridAppearance=sheet.appearance;InvalidateRect(app.canvas,nullptr,FALSE);}
static void refreshGridSheet(GridSheet& f,bool read=true){
    if(f.updating)return;f.updating=true;
    if(read){int gap=0,parts=0,opacity=0;bool geometry=gridInteger(f.window,10,gap)&&gridInteger(f.window,11,parts)&&validGridDraft(gap,parts);bool alpha=gridInteger(f.window,14,opacity)&&opacity>=1&&opacity<=100;
        f.appearance.preset=GridPreset(SendDlgItemMessage(f.window,12,CB_GETCURSEL,0,0));f.appearance.style=GridStyle(SendDlgItemMessage(f.window,13,CB_GETCURSEL,0,0));if(geometry)f.grid=LayoutGrid(gap,parts);if(alpha)f.appearance.opacity=opacity;
        auto hex=parseColorHex(text(GetDlgItem(f.window,16)));if(hex)f.appearance.custom=*hex;f.valid=geometry&&alpha&&f.appearance.valid()&&(f.appearance.preset!=GridPreset::Custom||hex.has_value());
    }else {SetDlgItemInt(f.window,10,f.grid.spacing,FALSE);SetDlgItemInt(f.window,11,f.grid.subdivisions,FALSE);SetDlgItemInt(f.window,14,f.appearance.opacity,FALSE);SetDlgItemText(f.window,16,colorHex(f.appearance.custom).c_str());SendDlgItemMessage(f.window,12,CB_SETCURSEL,int(f.appearance.preset),0);SendDlgItemMessage(f.window,13,CB_SETCURSEL,int(f.appearance.style),0);f.valid=true;}
    EnableWindow(GetDlgItem(f.window,IDOK),f.valid);EnableWindow(GetDlgItem(f.window,16),f.appearance.preset==GridPreset::Custom);
    if(int(SendDlgItemMessage(f.window,Opacity,TBM_GETPOS,0,0))!=f.appearance.opacity)SendDlgItemMessage(f.window,Opacity,TBM_SETPOS,TRUE,f.appearance.opacity);InvalidateRect(GetDlgItem(f.window,Opacity),nullptr,FALSE);InvalidateRect(GetDlgItem(f.window,17),nullptr,FALSE);
    auto status=f.valid?std::wstring(tr(L"Subdivision spacing: "))+number(f.grid.step())+L" px":std::wstring(tr(L"Use spacing 2–4096, subdivisions 1–64 (no more than spacing), opacity 1–100 and a valid custom color."));SetDlgItemText(f.window,19,status.c_str());f.updating=false;if(f.appearance.valid())previewGridSheet(f);
}
static void pickGridColor(GridSheet& f,const std::function<void(ColorPicker&)>& inspect={}){
    auto before=f.appearance;COLORREF baseline=gridSwatch(before),picked=baseline;
    showColorPicker([&](ColorPicker& picker){picker.previewColor=[&](COLORREF color){if(color==baseline)f.appearance=before;else {f.appearance.preset=GridPreset::Custom;f.appearance.custom=color;}refreshGridSheet(f,false);};if(inspect)inspect(picker);},false,&picked,f.window,L"Grid Color");
    if(picked==baseline)f.appearance=before;else {f.appearance.preset=GridPreset::Custom;f.appearance.custom=picked;}refreshGridSheet(f,false);
}
static LRESULT CALLBACK GridSheetProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto f=reinterpret_cast<GridSheet*>(GetWindowLongPtr(w,GWLP_USERDATA));if(m==WM_NCCREATE){f=static_cast<GridSheet*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);f->window=w;SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(f));}if(!f)return DefWindowProc(w,m,wp,lp);
    switch(m){
    case WM_CREATE:{darkFrame(w);f->updating=true;auto add=[&](const wchar_t* cls,const wchar_t* caption,int id,int x,int y,int width,int height,DWORD style=0){auto h=CreateWindowEx(0,cls,tr(caption),WS_CHILD|WS_VISIBLE|style,app.u(x),app.u(y),app.u(width),app.u(height),w,HMENU(INT_PTR(id)),app.instance,nullptr);if(!h)throw std::runtime_error("Cannot create Windows control.");SendMessage(h,WM_SETFONT,WPARAM(app.font),TRUE);SetWindowTheme(h,L"",L"");darkcombo::attach(h);return h;};
        add(L"STATIC",L"Gridline every",20,18,24,155,24);add(L"EDIT",L"",10,180,20,180,30,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);add(L"STATIC",L" pixels",21,370,24,70,24);
        add(L"STATIC",L"Subdivisions",22,18,66,155,24);add(L"EDIT",L"",11,180,62,250,30,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);
        add(L"STATIC",L"Color",23,18,110,155,24);auto preset=add(L"COMBOBOX",L"",12,180,104,200,280,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);for(auto name:gridPresetNames)SendMessage(preset,CB_ADDSTRING,0,LPARAM(tr(name)));add(L"BUTTON",L"",17,390,104,40,30,BS_OWNERDRAW|WS_TABSTOP);
        add(L"STATIC",L"Custom hex",24,18,152,155,24);add(L"EDIT",L"",16,180,146,250,30,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);
        add(L"STATIC",L"Style",25,18,194,155,24);auto style=add(L"COMBOBOX",L"",13,180,188,250,140,CBS_DROPDOWNLIST|WS_TABSTOP);for(auto name:{L"Lines",L"Dashed Lines",L"Dots"})SendMessage(style,CB_ADDSTRING,0,LPARAM(tr(name)));
        add(L"STATIC",L"Opacity",26,18,238,155,24);auto slider=add(TRACKBAR_CLASS,L"",Opacity,176,230,170,32,WS_TABSTOP|TBS_NOTICKS);themeControl(slider);SendMessage(slider,TBM_SETRANGE,FALSE,MAKELPARAM(1,100));add(L"EDIT",L"",14,354,230,55,30,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);add(L"STATIC",L"%",27,414,236,22,24);
        add(L"STATIC",L"",19,18,280,414,58);add(L"BUTTON",L"Cancel",IDCANCEL,18,350,90,34,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"Restore Defaults",18,120,350,175,34,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"OK",IDOK,330,350,100,34,BS_OWNERDRAW|WS_TABSTOP);dialogButtonRow(w,app.dpi,18,350,412,34,{18,IDCANCEL,IDOK});f->updating=false;refreshGridSheet(*f,false);return 0;}
    case WM_COMMAND:{if(f->updating)return 0;int id=LOWORD(wp),event=HIWORD(wp);if(id==IDCANCEL)f->done=true;else if(id==IDOK&&f->valid)f->accepted=f->done=true;else if(id==18){f->grid={};f->appearance.restoreDefaults();refreshGridSheet(*f,false);}else if(id==17)pickGridColor(*f);else if(((id==10||id==11||id==14||id==16)&&event==EN_CHANGE)||((id==12||id==13)&&event==CBN_SELCHANGE))refreshGridSheet(*f);return 0;}
    case WM_HSCROLL:if(HWND(lp)==GetDlgItem(w,Opacity)){f->updating=true;SetDlgItemInt(w,14,UINT(SendMessage(HWND(lp),TBM_GETPOS,0,0)),FALSE);f->updating=false;refreshGridSheet(*f);return 0;}break;
    case WM_CLOSE:f->done=true;return 0;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORBTN:SetTextColor(HDC(wp),RGB(225,225,225));SetBkColor(HDC(wp),m==WM_CTLCOLOREDIT?RGB(30,30,30):RGB(40,40,40));return LRESULT(m==WM_CTLCOLOREDIT?app.fieldBrush:app.panelBrush);
    case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);if(d.CtlID==17){SetDCBrushColor(d.hDC,gridSwatch(f->appearance));FillRect(d.hDC,&d.rcItem,HBRUSH(GetStockObject(DC_BRUSH)));FrameRect(d.hDC,&d.rcItem,HBRUSH(GetStockObject(GRAY_BRUSH)));return TRUE;}chrome::drawButton(d);return TRUE;}
    }return DefWindowProc(w,m,wp,lp);
}
static bool showGridSheet(const std::function<void(GridSheet&)>& inspect={}){
    GridSheet f;auto originalGrid=app.layoutGrid;auto originalAppearance=app.gridAppearance;bool originalShown=app.showsGrid;app.showsGrid=true;
    WNDCLASS wc{};wc.lpfnWndProc=GridSheetProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorGridSettings";wc.hbrBackground=app.panelBrush;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=HICON(GetClassLongPtr(app.window,GCLP_HICON));RegisterClass(&wc);
    auto close=[&]{if(!f.accepted){app.layoutGrid=originalGrid;app.gridAppearance=originalAppearance;}app.showsGrid=originalShown;if(f.window){EnableWindow(app.window,TRUE);DestroyWindow(f.window);SetActiveWindow(app.window);SetFocus(app.canvas);}InvalidateRect(app.canvas,nullptr,FALSE);};
    try{RECT parent{};GetWindowRect(app.window,&parent);RECT bounds{0,0,app.u(450),app.u(402)};AdjustWindowRectEx(&bounds,WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_DLGMODALFRAME);int width=bounds.right-bounds.left,height=bounds.bottom-bounds.top;f.window=CreateWindowEx(WS_EX_DLGMODALFRAME,wc.lpszClassName,tr(L"Grid Settings"),WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,(parent.left+parent.right-width)/2,(parent.top+parent.bottom-height)/2,width,height,app.window,nullptr,app.instance,&f);if(!f.window)throw std::runtime_error("Cannot open dialog.");EnableWindow(app.window,FALSE);ShowWindow(f.window,SW_SHOW);SetFocus(GetDlgItem(f.window,10));if(inspect)inspect(f);
        MSG message{};while(!f.done){int result=GetMessage(&message,nullptr,0,0);if(result<=0){if(!result)PostQuitMessage(int(message.wParam));break;}if(message.message==WM_KEYDOWN&&message.wParam==VK_ESCAPE){f.done=true;continue;}if(message.message==WM_KEYDOWN&&message.wParam==VK_RETURN){SendMessage(f.window,WM_COMMAND,IDOK,0);continue;}if(!IsDialogMessage(f.window,&message)){TranslateMessage(&message);DispatchMessage(&message);}}
    }catch(...){f.accepted=false;close();throw;}close();if(f.accepted)chrome::saveWidth();return f.accepted;
}
