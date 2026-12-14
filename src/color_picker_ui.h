// Native Windows adaptation of ColorPickerSheet.swift. Twenty remembered
// common-color slots are a user-requested extension, independent of projects.
static fs::path commonColorsPath(){auto p=app.settingsPath;p+=L".colors.json";return p;}
struct ColorPicker {
    HWND window=nullptr,status=nullptr;HFONT font=nullptr;float dpi=1;
    COLORREF original=0,working=0;COLORREF* output=nullptr;PickerHSB hsb;CommonColors draft;
    bool updating=false,valid=true,done=false,accepted=false,background=false,floating=false,closing=false,closeQueued=false,composing=false;uint64_t token=0;POINT dragStart{};COLORREF dragBase=0;int slot=0,drag=0;double cachedHue=-1;
    std::function<void(COLORREF)> previewColor;std::function<void(bool)> finished;
    Image field{270,230},hue{20,230};
    HDC buffer=nullptr;HBITMAP bitmap=nullptr;int bufferWidth=0,bufferHeight=0;
    bool displayed=false;COLORREF displayedColor=0;PickerHSB displayedHSB;int displayedSlot=0;CommonColors displayedDraft;
    ~ColorPicker(){if(buffer)DeleteDC(buffer);if(bitmap)DeleteObject(bitmap);}
    struct Control{HWND window;int x,y,w,h;};std::vector<Control> controls;
    int u(double n)const{return int(std::lround(n*dpi));}
};
static std::shared_ptr<ColorPicker> floatingColor;
static std::optional<POINT> pickerPosition;static uint64_t nextPickerToken=0;
constexpr UINT FloatingPickerClose=WM_APP+20;
static bool floatingPickerActive(){return floatingColor&&!floatingColor->closing;}
static void queuePickerClose(ColorPicker& picker){if(picker.floating&&picker.done&&!picker.closeQueued){picker.closeQueued=true;PostMessage(app.window,FloatingPickerClose,WPARAM(picker.token),0);}}
static const std::array<COLORREF,48>& basicColors(){
    static const std::array<COLORREF,48> colors={
        RGB(255,128,128),RGB(255,255,128),RGB(128,255,128),RGB(0,255,128),RGB(128,255,255),RGB(0,128,255),RGB(255,128,192),RGB(255,128,255),
        RGB(255,0,0),RGB(255,255,0),RGB(128,255,0),RGB(0,255,64),RGB(0,255,255),RGB(0,128,192),RGB(128,128,192),RGB(255,0,255),
        RGB(128,64,64),RGB(255,128,64),RGB(0,255,0),RGB(0,128,128),RGB(0,64,128),RGB(128,128,255),RGB(128,0,64),RGB(255,0,128),
        RGB(128,0,0),RGB(255,128,0),RGB(0,128,0),RGB(0,128,64),RGB(0,0,255),RGB(0,0,160),RGB(128,0,128),RGB(128,0,255),
        RGB(64,0,0),RGB(128,64,0),RGB(0,64,0),RGB(0,64,64),RGB(0,0,128),RGB(0,0,64),RGB(64,0,64),RGB(64,0,128),
        RGB(0,0,0),RGB(128,128,0),RGB(128,128,64),RGB(128,128,128),RGB(64,128,128),RGB(192,192,192),RGB(64,0,64),RGB(255,255,255)};return colors;
}
static void colorPickerLayout(ColorPicker& f){
    auto old=f.font;f.font=CreateFont(-f.u(13),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,fontName());
    for(auto& c:f.controls){MoveWindow(c.window,f.u(c.x),f.u(c.y),f.u(c.w),f.u(c.h),TRUE);SendMessage(c.window,WM_SETFONT,WPARAM(f.font),TRUE);}if(old)DeleteObject(old);
}
static void refreshColorPicker(ColorPicker& f,bool inputs=true){
    auto setText=[](HWND window,const std::wstring& value){if(text(window)!=value)SetWindowText(window,value.c_str());};
    auto enable=[](HWND window,bool value){if(bool(IsWindowEnabled(window))!=value)EnableWindow(window,value);};
    f.updating=true;
    if(inputs){setText(GetDlgItem(f.window,10),colorHex(f.working));setText(GetDlgItem(f.window,11),std::to_wstring(GetRValue(f.working)));setText(GetDlgItem(f.window,12),std::to_wstring(GetGValue(f.working)));setText(GetDlgItem(f.window,13),std::to_wstring(GetBValue(f.working)));f.valid=true;}
    enable(GetDlgItem(f.window,IDOK),f.valid);enable(GetDlgItem(f.window,20),f.valid);enable(GetDlgItem(f.window,21),bool(f.draft[f.slot]));
    std::wstring status=f.valid?std::wstring(tr(L"Selected slot: "))+std::to_wstring(f.slot+1)+L" · "+tr(L"Common colors are saved with OK; Cancel discards changes."):tr(L"Enter RGB values from 0 to 255, or a valid hex color.");if(app.commonColorsLoadFailed&&f.valid)status=std::wstring(tr(L"Could not load common colors; empty slots are shown."))+L"\n"+status;setText(f.status,status);
    f.updating=false;
    auto invalidate=[&](double x,double y,double width,double height){RECT r{f.u(x),f.u(y),f.u(x+width),f.u(y+height)};InvalidateRect(f.window,&r,FALSE);};
    if(!f.displayed)InvalidateRect(f.window,nullptr,FALSE);
    else {
        if(f.displayedColor!=f.working)invalidate(630,50,100,42);
        if(f.displayedHSB.hue!=f.hsb.hue){invalidate(300,50,270,230);invalidate(580,48,32,234);}
        else if(f.displayedHSB.saturation!=f.hsb.saturation||f.displayedHSB.brightness!=f.hsb.brightness){
            // Restore the old marker from the gradient and draw the new one.
            for(auto h:{f.displayedHSB,f.hsb})invalidate(300+h.saturation*269-8,50+(1-h.brightness)*229-8,16,16);
        }
    }
    for(int i=0;i<68;++i){
        auto before=i<48?std::optional<COLORREF>(basicColors()[i]):f.displayedDraft[i-48];
        auto after=i<48?std::optional<COLORREF>(basicColors()[i]):f.draft[i-48];
        bool oldSelected=i==48+f.displayedSlot,newSelected=i==48+f.slot;
        bool oldMatch=before&&*before==f.displayedColor,newMatch=after&&*after==f.working;
        if(!f.displayed||before!=after||oldSelected!=newSelected||oldMatch!=newMatch)InvalidateRect(GetDlgItem(f.window,100+i),nullptr,FALSE);
    }
    f.displayed=true;f.displayedColor=f.working;f.displayedHSB=f.hsb;f.displayedSlot=f.slot;f.displayedDraft=f.draft;
    if(f.previewColor&&f.valid)f.previewColor(f.working);
}
static bool colorPickerInputs(ColorPicker& f,int id){
    std::optional<COLORREF> color;if(id==10)color=parseColorHex(text(GetDlgItem(f.window,10)));
    else {int values[3]={};bool good=true;for(int i=0;i<3;++i){auto s=text(GetDlgItem(f.window,11+i));if(s.empty()||s.size()>3){good=false;break;}for(auto ch:s)if(ch<L'0'||ch>L'9')good=false;if(!good)break;values[i]=std::stoi(s);if(values[i]>255)good=false;}if(good)color=RGB(values[0],values[1],values[2]);}
    f.valid=bool(color);if(color){f.working=*color;f.hsb.setRGB(*color);f.updating=true;if(id==10){for(int i=0;i<3;++i)SetDlgItemInt(f.window,11+i,i==0?GetRValue(*color):i==1?GetGValue(*color):GetBValue(*color),FALSE);}else SetDlgItemText(f.window,10,colorHex(*color).c_str());f.updating=false;}refreshColorPicker(f,false);return f.valid;
}
static void pickColorPoint(ColorPicker& f,POINT point){
    double x=point.x/f.dpi,y=point.y/f.dpi;
    if(f.drag==1){f.hsb.saturation=std::clamp((x-300)/269.,0.,1.);f.hsb.brightness=1-std::clamp((y-50)/229.,0.,1.);}
    else if(f.drag==2)f.hsb.hue=(1-std::clamp((y-50)/229.,0.,1.))*360;
    if(f.drag>=3&&f.drag<=5){f.working=steppedPickerChannel(f.dragBase,f.drag-3,(point.x-f.dragStart.x)/f.dpi);f.hsb.setRGB(f.working);}else f.working=f.hsb.rgb();refreshColorPicker(f);
}
static bool colorPickerKey(ColorPicker& f,MSG& message){
    if(f.composing)return false;
    if(message.message!=WM_KEYDOWN&&message.message!=WM_SYSKEYDOWN)return false;
    if(message.wParam==VK_ESCAPE){SendMessage(f.window,WM_COMMAND,IDCANCEL,0);return true;}
    if(message.wParam==VK_RETURN){SendMessage(f.window,WM_COMMAND,IDOK,0);return true;}
    int channel=GetDlgCtrlID(GetFocus())-11;
    if(channel>=0&&channel<3&&(message.wParam==VK_UP||message.wParam==VK_DOWN)){
        double delta=(message.wParam==VK_UP?1:-1)*((GetKeyState(VK_SHIFT)&0x8000)?10:1);f.working=steppedPickerChannel(f.working,channel,delta);f.hsb.setRGB(f.working);refreshColorPicker(f);SendMessage(GetFocus(),EM_SETSEL,0,-1);return true;
    }
    return false;
}
static LRESULT CALLBACK pickerControlProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data){
    auto& f=*reinterpret_cast<ColorPicker*>(data);int id=GetDlgCtrlID(window);
    if(message==WM_IME_STARTCOMPOSITION)f.composing=true;if(message==WM_IME_ENDCOMPOSITION)f.composing=false;
    if(id>=34&&id<=36){
        if(message==WM_SETCURSOR){SetCursor(LoadCursor(nullptr,IDC_SIZEWE));return TRUE;}
        if(message==WM_LBUTTONDOWN){POINT point{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};MapWindowPoints(window,f.window,&point,1);f.drag=3+id-34;f.dragStart=point;f.dragBase=f.working;SetFocus(f.window);SetCapture(f.window);SetCursor(LoadCursor(nullptr,IDC_SIZEWE));return 0;}
    }
    return DefSubclassProc(window,message,wp,lp);
}
static void drawColorPicker(ColorPicker& f,HDC dc){
    int drawingState=SaveDC(dc);
    auto blit=[&](Image& image,int x,int y,int width,int height){BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=image.width;info.bmiHeader.biHeight=-image.height;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;StretchDIBits(dc,f.u(x),f.u(y),f.u(width),f.u(height),0,0,image.width,image.height,image.pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);};
    if(f.cachedHue!=f.hsb.hue){for(int y=0;y<230;++y)for(int x=0;x<270;++x){auto c=PickerHSB{f.hsb.hue,x/269.,1-y/229.}.rgb();f.field.at(x,y)=solid(GetRValue(c),GetGValue(c),GetBValue(c));}f.cachedHue=f.hsb.hue;}
    blit(f.field,300,50,270,230);blit(f.hue,586,50,20,230);
    auto rect=[&](int x,int y,int w,int h){return RECT{f.u(x),f.u(y),f.u(x+w),f.u(y+h)};};
    auto fill=[&](RECT r,COLORREF c){SetDCBrushColor(dc,c);FillRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));};
    fill(rect(630,50,100,42),f.working);fill(rect(630,92,100,42),f.original);
    SelectObject(dc,f.font);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(200,200,200));
    auto label=[&](int x,int y,int w,int h,const wchar_t* s){auto r=rect(x,y,w,h);DrawText(dc,tr(s),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_CENTER|DT_NOPREFIX);};
    // Labels beside previews avoid changing perceived swatch color with text.
    label(630,30,100,18,L"New / Current");label(300,292,306,22,f.floating?L"Click or drag on the canvas to sample.":L"Pick a color, then click OK.");
    int mx=f.u(300+f.hsb.saturation*269),my=f.u(50+(1-f.hsb.brightness)*229),radius=f.u(6);
    int saved=SaveDC(dc);IntersectClipRect(dc,f.u(300),f.u(50),f.u(570),f.u(280));SelectObject(dc,GetStockObject(NULL_BRUSH));
    for(int i=0;i<2;++i){auto pen=CreatePen(PS_SOLID,f.u(1),i?RGB(255,255,255):RGB(0,0,0));auto old=SelectObject(dc,pen);Ellipse(dc,mx-radius+i,my-radius+i,mx+radius-i,my+radius-i);SelectObject(dc,old);DeleteObject(pen);}RestoreDC(dc,saved);
    int hy=f.u(50+(1-f.hsb.hue/360)*229);auto pen=CreatePen(PS_SOLID,f.u(2),RGB(255,255,255));auto old=SelectObject(dc,pen);MoveToEx(dc,f.u(582),hy,nullptr);LineTo(dc,f.u(610),hy);SelectObject(dc,old);DeleteObject(pen);RestoreDC(dc,drawingState);
}
static void paintColorPicker(ColorPicker& f,HDC dc,const RECT& dirty){
    RECT client;GetClientRect(f.window,&client);int width=client.right,height=client.bottom;
    if(width<=0||height<=0)return;
    if(!f.buffer||width!=f.bufferWidth||height!=f.bufferHeight){
        auto buffer=CreateCompatibleDC(dc);auto bitmap=CreateCompatibleBitmap(dc,width,height);
        if(buffer&&bitmap){SelectObject(buffer,bitmap);if(f.buffer)DeleteDC(f.buffer);if(f.bitmap)DeleteObject(f.bitmap);f.buffer=buffer;f.bitmap=bitmap;f.bufferWidth=width;f.bufferHeight=height;}
        else {if(buffer)DeleteDC(buffer);if(bitmap)DeleteObject(bitmap);FillRect(dc,&client,app.panelBrush);drawColorPicker(f,dc);return;}
    }
    // Compose only the dirty bounding area off screen. The destination DC clips
    // child controls and disjoint dirty regions, so no erased frame is visible.
    int saved=SaveDC(f.buffer);IntersectClipRect(f.buffer,dirty.left,dirty.top,dirty.right,dirty.bottom);
    FillRect(f.buffer,&dirty,app.panelBrush);drawColorPicker(f,f.buffer);RestoreDC(f.buffer,saved);
    BitBlt(dc,dirty.left,dirty.top,dirty.right-dirty.left,dirty.bottom-dirty.top,f.buffer,dirty.left,dirty.top,SRCCOPY);
}
static LRESULT CALLBACK ColorPickerProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto f=reinterpret_cast<ColorPicker*>(GetWindowLongPtr(w,GWLP_USERDATA));if(m==WM_NCCREATE){f=static_cast<ColorPicker*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);f->window=w;SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(f));}if(!f)return DefWindowProc(w,m,wp,lp);
    try {switch(m){
    case WM_CREATE:{darkFrame(w);
        auto add=[&](const wchar_t* cls,const wchar_t* label,int id,int x,int y,int width,int height,DWORD style=0){auto h=CreateWindowEx(0,cls,tr(label),WS_CHILD|WS_VISIBLE|style,f->u(x),f->u(y),f->u(width),f->u(height),w,HMENU(INT_PTR(id)),app.instance,nullptr);if(!h)throw std::runtime_error("Cannot create Windows control.");SetWindowTheme(h,L"",L"");f->controls.push_back({h,x,y,width,height});return h;};
        add(L"STATIC",L"Basic colors",30,20,22,250,24);
        for(int i=0;i<48;++i){auto label=colorHex(basicColors()[i]);add(L"BUTTON",label.c_str(),100+i,20+(i%8)*30,50+(i/8)*30,26,26,WS_TABSTOP|BS_OWNERDRAW);}
        add(L"STATIC",L"Common colors (20 slots)",31,20,246,250,24);
        for(int i=0;i<20;++i){auto label=std::to_wstring(i+1);add(L"BUTTON",label.c_str(),148+i,20+(i%5)*48,280+(i/5)*32,42,27,WS_TABSTOP|BS_OWNERDRAW);}
        add(L"BUTTON",L"Save swatch",20,20,422,116,34,WS_TABSTOP|BS_OWNERDRAW);add(L"BUTTON",L"Clear swatch",21,148,422,116,34,WS_TABSTOP|BS_OWNERDRAW);
        add(L"STATIC",L"Select a slot to save or replace its color.",32,20,460,250,36);
        add(L"STATIC",L"Hex",33,630,142,100,20);add(L"EDIT",L"",10,630,166,100,28,WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL);SendMessage(GetDlgItem(w,10),EM_SETLIMITTEXT,9,0);
        for(int i=0;i<3;++i){add(L"STATIC",i==0?L"R":i==1?L"G":L"B",34+i,630,206+i*34,18,24,SS_NOTIFY);add(L"EDIT",L"",11+i,656,202+i*34,74,28,WS_BORDER|WS_TABSTOP|ES_NUMBER);SendMessage(GetDlgItem(w,11+i),EM_SETLIMITTEXT,3,0);}
        f->status=add(L"STATIC",L"",37,300,326,430,66);
        add(L"BUTTON",L"Cancel",IDCANCEL,478,422,120,34,WS_TABSTOP|BS_OWNERDRAW);add(L"BUTTON",L"OK",IDOK,610,422,120,34,WS_TABSTOP|BS_OWNERDRAW);
        for(int y=0;y<230;++y){auto c=PickerHSB{(1-y/229.)*360,1,1}.rgb();for(int x=0;x<20;++x)f->hue.at(x,y)=solid(GetRValue(c),GetGValue(c),GetBValue(c));}
        for(int id:{10,11,12,13,34,35,36})SetWindowSubclass(GetDlgItem(w,id),pickerControlProc,54,DWORD_PTR(f));
        colorPickerLayout(*f);refreshColorPicker(*f);return 0;}
    case WM_COMMAND:{int id=LOWORD(wp),event=HIWORD(wp);if(f->updating)return 0;
        if((id>=10&&id<=13)&&event==EN_CHANGE){colorPickerInputs(*f,id);return 0;}
        if(id>=100&&id<148){f->working=basicColors()[id-100];f->hsb.setRGB(f->working);refreshColorPicker(*f);}
        else if(id>=148&&id<168){f->slot=id-148;if(f->draft[f->slot]){f->working=*f->draft[f->slot];f->hsb.setRGB(f->working);}refreshColorPicker(*f);}
        else if(id==20&&f->valid){f->draft[f->slot]=f->working;refreshColorPicker(*f);}
        else if(id==21){f->draft[f->slot].reset();refreshColorPicker(*f);}
        else if(id==IDCANCEL)f->done=true;
        else if(id==IDOK&&f->valid){
            if(f->draft!=app.commonColors){if(!saveCommonColors(commonColorsPath(),f->draft)){SetWindowText(f->status,tr(L"Could not save common colors. Changes have not been applied."));return 0;}app.commonColorsLoadFailed=false;}
            app.commonColors=f->draft;if(f->output)*f->output=f->working;else if(f->background)app.backgroundColor=f->working;else app.color=f->working;f->accepted=f->done=true;if(!f->output)InvalidateRect(ctl(f->background?BackgroundColor:Color),nullptr,FALSE);
        }queuePickerClose(*f);return 0;}
    case WM_LBUTTONDOWN:{POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};RECT field{f->u(300),f->u(50),f->u(570),f->u(280)},hue{f->u(578),f->u(50),f->u(614),f->u(280)};f->drag=PtInRect(&field,p)?1:PtInRect(&hue,p)?2:0;if(f->drag){SetFocus(w);SetCapture(w);pickColorPoint(*f,p);}return 0;}
    case WM_SETCURSOR:if(f->drag>=3){SetCursor(LoadCursor(nullptr,IDC_SIZEWE));return TRUE;}break;
    case WM_MOUSEMOVE:if(f->drag){if(f->drag>=3)SetCursor(LoadCursor(nullptr,IDC_SIZEWE));pickColorPoint(*f,{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}break;
    case WM_LBUTTONUP:if(f->drag)pickColorPoint(*f,{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});f->drag=0;if(GetCapture()==w)ReleaseCapture();return 0;
    case WM_CAPTURECHANGED:case WM_CANCELMODE:f->drag=0;return 0;
    case WM_GETDLGCODE:if(GetFocus()==w)return DLGC_WANTARROWS;break;
    case WM_KEYDOWN:if(GetFocus()==w&&(wp==VK_LEFT||wp==VK_RIGHT||wp==VK_UP||wp==VK_DOWN)){double step=(GetKeyState(VK_SHIFT)&0x8000)?.1:.01;f->hsb.saturation=std::clamp(f->hsb.saturation+(wp==VK_RIGHT?step:wp==VK_LEFT?-step:0),0.,1.);f->hsb.brightness=std::clamp(f->hsb.brightness+(wp==VK_UP?step:wp==VK_DOWN?-step:0),0.,1.);f->working=f->hsb.rgb();refreshColorPicker(*f);return 0;}break;
    case WM_DPICHANGED:{f->dpi=HIWORD(wp)/96.f;auto r=reinterpret_cast<RECT*>(lp);SetWindowPos(w,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOACTIVATE|SWP_NOZORDER);colorPickerLayout(*f);InvalidateRect(w,nullptr,TRUE);return 0;}
    case WM_ERASEBKGND:return 1; // Background and content are presented together.
    case WM_PAINT:{PAINTSTRUCT ps;auto dc=BeginPaint(w,&ps);paintColorPicker(*f,dc,ps.rcPaint);EndPaint(w,&ps);return 0;}
    case WM_PRINTCLIENT:{RECT r;GetClientRect(w,&r);FillRect(HDC(wp),&r,app.panelBrush);drawColorPicker(*f,HDC(wp));return 0;}
    case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:{SetTextColor(HDC(wp),RGB(224,224,224));SetBkColor(HDC(wp),m==WM_CTLCOLOREDIT?RGB(30,30,30):RGB(40,40,40));return LRESULT(m==WM_CTLCOLOREDIT?app.fieldBrush:app.panelBrush);}
    case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);int saved=SaveDC(d.hDC);int id=int(d.CtlID);auto r=d.rcItem;std::optional<COLORREF> color;bool swatch=id>=100&&id<168;if(id>=100&&id<148)color=basicColors()[id-100];else if(id>=148&&id<168)color=f->draft[id-148];
        SetDCBrushColor(d.hDC,color.value_or(d.itemState&ODS_SELECTED?RGB(57,78,100):RGB(56,56,56)));FillRect(d.hDC,&r,HBRUSH(GetStockObject(DC_BRUSH)));
        if(!color){SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,d.itemState&ODS_DISABLED?RGB(125,125,125):RGB(225,225,225));SelectObject(d.hDC,f->font);auto label=text(d.hwndItem);DrawText(d.hDC,label.c_str(),-1,&r,DT_SINGLELINE|DT_CENTER|DT_VCENTER|DT_NOPREFIX);}
        if(!swatch){SetDCBrushColor(d.hDC,d.itemState&ODS_DISABLED?RGB(65,65,65):RGB(94,94,94));FrameRect(d.hDC,&r,HBRUSH(GetStockObject(DC_BRUSH)));}
        if(swatch){SetDCBrushColor(d.hDC,id==148+f->slot?RGB(100,165,231):color&&*color==f->working?RGB(255,255,255):RGB(85,85,85));FrameRect(d.hDC,&r,HBRUSH(GetStockObject(DC_BRUSH)));if(id==148+f->slot){InflateRect(&r,-1,-1);FrameRect(d.hDC,&r,HBRUSH(GetStockObject(DC_BRUSH)));}}
        if(d.itemState&ODS_FOCUS){InflateRect(&r,-3,-3);DrawFocusRect(d.hDC,&r);}RestoreDC(d.hDC,saved);return TRUE;}
    case WM_CLOSE:f->done=true;queuePickerClose(*f);return 0;
    case WM_DESTROY:if(f->font){DeleteObject(f->font);f->font=nullptr;}return 0;
    }}catch(const std::exception& e){error(e);}return DefWindowProc(w,m,wp,lp);
}
static bool showColorPicker(const std::function<void(ColorPicker&)>& onCreated={},bool background=false,COLORREF* output=nullptr,HWND owner=nullptr,const wchar_t* outputTitle=L"Extension Color"){
    if(!owner)owner=app.window;ColorPicker f;f.output=output;f.background=background;f.original=f.working=output?*output:background?app.backgroundColor:app.color;f.hsb.setRGB(f.working);f.draft=app.commonColors;f.dpi=app.dpi;
    WNDCLASS wc{};wc.lpfnWndProc=ColorPickerProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorColorPicker";wc.hbrBackground=app.panelBrush;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=HICON(GetClassLongPtr(app.window,GCLP_HICON));RegisterClass(&wc);
    RECT size{0,0,f.u(754),f.u(510)},parent;GetWindowRect(owner,&parent);AdjustWindowRectEx(&size,WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_DLGMODALFRAME);int width=size.right-size.left,height=size.bottom-size.top;
    f.window=CreateWindowEx(WS_EX_DLGMODALFRAME,L"CompositorColorPicker",tr(output?outputTitle:background?L"Color Picker (Background Color)":L"Color Picker (Foreground Color)"),WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,(parent.left+parent.right-width)/2,(parent.top+parent.bottom-height)/2,width,height,owner,nullptr,app.instance,&f);
    if(!f.window)throw std::runtime_error("Cannot open dialog.");EnableWindow(owner,FALSE);ShowWindow(f.window,SW_SHOW);SetFocus(GetDlgItem(f.window,IDOK));
    try{if(onCreated)onCreated(f);MSG msg;while(!f.done){int result=GetMessage(&msg,nullptr,0,0);if(result<=0){if(!result)PostQuitMessage(int(msg.wParam));break;}
        if(colorPickerKey(f,msg))continue;
        if(f.composing||!IsDialogMessage(f.window,&msg)){TranslateMessage(&msg);DispatchMessage(&msg);}}
    }catch(...){EnableWindow(owner,TRUE);DestroyWindow(f.window);SetActiveWindow(owner);throw;}
    if(GetCapture()==f.window)ReleaseCapture();EnableWindow(owner,TRUE);DestroyWindow(f.window);SetActiveWindow(owner);SetFocus(owner==app.window?app.canvas:GetDlgItem(owner,IDOK));return f.accepted;
}
// Floating ColorPickerState lifetime is independent of the command that opened
// it. Output colors in nested dialogs keep the stack-bound modal helper above.
static bool floatingPickerCursor(){
    if(!floatingPickerActive()||navigationPanning())return false;
    SetCursor(LoadCursor(nullptr,IDC_CROSS));return true;
}
static void closeFloatingColorPicker(bool focus){
    if(!floatingColor)return;auto picker=floatingColor;picker->closing=true;
    if(app.samplingColor)finishColorSampling(true);
    floatingColor.reset();RECT rect{};if(IsWindow(picker->window)){GetWindowRect(picker->window,&rect);pickerPosition=POINT{rect.left,rect.top};if(GetCapture()==picker->window)ReleaseCapture();DestroyWindow(picker->window);}
    refreshGradient();refreshTools();refreshBrushPointer();
    if(focus&&IsWindow(app.canvas)){SetActiveWindow(app.window);SetFocus(app.canvas);}if(picker->finished)picker->finished(picker->accepted);
}
static void openFloatingColorPicker(bool background){
    if(maskSelected()||app.brushBefore||app.pixelMoveBusy)return;
    closeFloatingColorPicker(false);auto picker=std::make_shared<ColorPicker>();picker->floating=true;picker->background=background;picker->original=picker->working=background?app.backgroundColor:app.color;picker->hsb.setRGB(picker->working);picker->draft=app.commonColors;picker->dpi=app.dpi;picker->token=++nextPickerToken;
    WNDCLASS wc{};wc.lpfnWndProc=ColorPickerProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorColorPicker";wc.hbrBackground=app.panelBrush;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=HICON(GetClassLongPtr(app.window,GCLP_HICON));RegisterClass(&wc);
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN;DWORD extended=WS_EX_TOOLWINDOW;RECT size{0,0,picker->u(754),picker->u(510)},canvas{};GetWindowRect(app.canvas,&canvas);AdjustWindowRectEx(&size,style,FALSE,extended);int width=size.right-size.left,height=size.bottom-size.top;
    POINT origin=pickerPosition.value_or(POINT{(canvas.left+canvas.right-width)/2,(canvas.top+canvas.bottom-height)/2});RECT proposed{origin.x,origin.y,origin.x+width,origin.y+height};MONITORINFO monitor{sizeof(monitor)};GetMonitorInfo(MonitorFromRect(&proposed,MONITOR_DEFAULTTONEAREST),&monitor);auto placed=pickerPlacement(origin,width,height,monitor.rcWork);
    floatingColor=picker;picker->window=CreateWindowEx(extended,wc.lpszClassName,tr(background?L"Color Picker (Background Color)":L"Color Picker (Foreground Color)"),style,placed.left,placed.top,width,height,app.window,nullptr,app.instance,picker.get());
    if(!picker->window){floatingColor.reset();throw std::runtime_error("Cannot open dialog.");}
    ShowWindow(picker->window,SW_SHOWNORMAL);SetFocus(picker->window);refreshBrushPointer();
}
static bool floatingPickerMessage(MSG& message){
    if(!floatingColor)return false;auto picker=floatingColor;
    bool own=message.hwnd==picker->window||IsChild(picker->window,message.hwnd);
    bool down=message.message==WM_KEYDOWN||message.message==WM_SYSKEYDOWN;
    if(own){
        if(picker->composing)return false;
        if(down){
            int code=int(message.wParam);if(code==VK_ADD)code=VK_OEM_PLUS;if(code==VK_SUBTRACT)code=VK_OEM_MINUS;auto chord=currentShortcut(code);int action=shortcutCommand(chord,app.shortcuts);
            if(!action&&chord==ShortcutChord{VK_OEM_PLUS,5}&&shortcutChord(*shortcutDefinition(ZoomIn),app.shortcuts)==ShortcutChord{VK_OEM_PLUS,1})action=ZoomIn;
            if((chord.modifiers&(ShortcutCtrl|ShortcutAlt))&&(action==Fit||action==Actual||action==ZoomIn||action==ZoomOut)){command(action);return true;}
        }
        if(down&&message.wParam==VK_SPACE&&GetFocus()==picker->window&&!(GetKeyState(VK_CONTROL)&0x8000)&&!(GetKeyState(VK_MENU)&0x8000)){SetFocus(app.canvas);return navigationKey(message);}
        if(colorPickerKey(*picker,message))return true;
        if(message.message>=WM_KEYFIRST&&message.message<=WM_KEYLAST)return IsDialogMessage(picker->window,&message)!=FALSE;
        return false;
    }
    if(down&&!app.samplingColor&&GetCapture()==nullptr&&GetFocus()==app.canvas&&(message.wParam==VK_RETURN||message.wParam==VK_ESCAPE))return colorPickerKey(*picker,message);
    return false;
}
static void sampleFloatingPicker(COLORREF color){if(!floatingColor||floatingColor->closing)return;floatingColor->working=color;floatingColor->hsb.setRGB(color);refreshColorPicker(*floatingColor);}
static void refocusFloatingPicker(){if(!floatingPickerActive()||floatingColor->done)return;SetActiveWindow(floatingColor->window);SetFocus(floatingColor->window);}
