// PSDConversionSheet.swift / PSDDocumentBuilder.swift (MIT).
// This is a post-decode review, never a processing/progress window.
struct PSDConversionDialog {HWND window=nullptr;bool done=false,accepted=false;const PSDReadResult* read=nullptr;std::exception_ptr failure;};
static HWND psdConversionWindow=nullptr;
static std::function<void(PSDConversionDialog&)> psdConversionInspector;
static const wchar_t* psdConversionMessage(PSDConversionKind kind){
    switch(kind){
    case PSDConversionKind::ConvertDepth:return L"16-bit channels will be converted to 8-bit for editing.";
    case PSDConversionKind::ConvertGray:return L"Grayscale will be converted to RGB for editing.";
    case PSDConversionKind::LayerExtraChannelsSkipped:return L"Additional layer channels, including spot or auxiliary channels, will not be imported. Their appearance or data may be lost.";
    case PSDConversionKind::DocumentExtraChannelsSkipped:return L"Additional document composite channels will not be imported. Spot color or auxiliary data may be lost.";
    case PSDConversionKind::InvertedMask:return L"This Photoshop mask uses an inverted blending flag. Its mask pixels will be inverted for editing.";
    case PSDConversionKind::CropToCanvas:return L"To fit the memory budget, pixels outside the canvas will not be imported.";
    case PSDConversionKind::CroppedTextPixels:return L"The cropped text layer uses Photoshop's saved pixels. It can be edited as pixels.";
    case PSDConversionKind::CroppedVectorPixels:return L"The cropped vector layer uses Photoshop's saved pixels. It can be edited as pixels.";
    case PSDConversionKind::AdjustmentSkipped:return L"This Photoshop adjustment layer is unsupported and will be skipped. The appearance may change.";
    case PSDConversionKind::ClippingSkipped:return L"The clipping base is unavailable. Clipping will be removed from this layer and the appearance may change.";
    case PSDConversionKind::VectorRaster:return L"This vector shape or vector mask will use pixels. Its path nodes cannot be edited; ordinary pixel editing remains available.";
    case PSDConversionKind::VectorStroke:return L"The fill remains an editable shape. Its Photoshop stroke will be omitted; the appearance may differ.";
    case PSDConversionKind::SmartObjectPixels:return L"The smart object will use its cached pixels. Linked contents and smart filters cannot be edited.";
    case PSDConversionKind::DiscardedEffects:return L"Photoshop layer effects will be discarded. The appearance may differ; recreate effects in Compositor if needed.";
    case PSDConversionKind::NormalBlend:return L"This blend mode is not supported and will be applied as Normal. The appearance may differ.";
    case PSDConversionKind::PassThroughGroup:return L"This folder blend mode will become pass-through. Group isolation and the appearance may differ.";
    case PSDConversionKind::TextRaster:return L"This text uses cached pixels because its layout cannot be represented. It cannot be retyped.";
    case PSDConversionKind::TextFirstStyle:return L"Only the first text style and paragraph alignment will be kept.";
    case PSDConversionKind::TextWarp:return L"The Photoshop text warp will be omitted.";
    case PSDConversionKind::TextFaux:return L"Faux bold or faux italic will be omitted.";
    case PSDConversionKind::TextJustify:return L"Full justification will be imported as left alignment.";
    case PSDConversionKind::TextMissingFont:return L"The original font is not installed. Editable text will use Segoe UI with Windows fallback for missing glyphs.";
    }return L"";
}
static std::wstring psdReportName(std::wstring value){
    for(auto& c:value)if(c<L' ')c=L' ';if(value.size()>256){value.resize(255);if(value.back()>=0xd800&&value.back()<=0xdbff)value.pop_back();value+=L"…";}return value;
}
static std::wstring psdConversionText(const PSDReadResult& read){
    std::wstring result;size_t number=0;
    for(const auto& item:read.conversions){result+=std::to_wstring(++number)+L". "+psdReportName(item.kind==PSDConversionKind::DocumentExtraChannelsSkipped?tr(L"Photoshop document"):item.layerName)+L"\r\n";result+=tr(psdConversionMessage(item.kind));
        if(item.kind==PSDConversionKind::NormalBlend||item.kind==PSDConversionKind::PassThroughGroup){result+=L" [";static const wchar_t hex[]=L"0123456789ABCDEF";for(unsigned char c:item.originalBlend){if(c>=32&&c<=126)result+=wchar_t(c);else {result+=L"\\x";result+=hex[c>>4];result+=hex[c&15];}}result+=L"]";}result+=L"\r\n\r\n";
    }return result;
}
static LRESULT CALLBACK PSDConversionProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto f=reinterpret_cast<PSDConversionDialog*>(GetWindowLongPtr(w,GWLP_USERDATA));if(m==WM_NCCREATE){f=static_cast<PSDConversionDialog*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);f->window=w;SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(f));}if(!f)return DefWindowProc(w,m,wp,lp);
    try{switch(m){
    case WM_CREATE:{darkFrame(w);auto add=[&](const wchar_t* cls,const wchar_t* caption,int id,int x,int y,int width,int height,DWORD style){auto control=CreateWindowEx(0,cls,caption,WS_CHILD|WS_VISIBLE|style,app.u(x),app.u(y),app.u(width),app.u(height),w,HMENU(INT_PTR(id)),app.instance,nullptr);if(!control)throw std::runtime_error("Cannot create Windows control.");SendMessage(control,WM_SETFONT,WPARAM(app.font),TRUE);SetWindowTheme(control,L"",L"");return control;};
        add(L"STATIC",tr(L"The following Photoshop features will be converted. Nothing is applied until you continue."),30,24,18,592,50,0);
        auto report=add(L"EDIT",L"",10,24,80,592,270,WS_BORDER|WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|WS_TABSTOP);SendMessage(report,EM_SETLIMITTEXT,1024*1024,0);SetWindowText(report,psdConversionText(*f->read).c_str());
        add(L"STATIC",tr(L"Source PSD/PSB stays unchanged. Save the converted document as a .comp project."),31,24,366,592,32,0);
        add(L"BUTTON",tr(L"Cancel"),IDCANCEL,364,408,120,34,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",tr(L"Continue import"),IDOK,496,408,120,34,BS_OWNERDRAW|WS_TABSTOP);dialogButtonFooter(w,app.dpi,616,408,34);return 0;}
    case WM_COMMAND:if(LOWORD(wp)==IDOK||LOWORD(wp)==IDCANCEL){f->accepted=LOWORD(wp)==IDOK;f->done=true;return 0;}break;
    case WM_CLOSE:f->accepted=false;f->done=true;return 0;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:SetTextColor(HDC(wp),RGB(225,225,225));SetBkColor(HDC(wp),GetDlgCtrlID(HWND(lp))==10?RGB(30,30,30):RGB(40,40,40));return LRESULT(GetDlgCtrlID(HWND(lp))==10?app.fieldBrush:app.panelBrush);
    case WM_DRAWITEM:chrome::drawButton(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;
    case WM_ERASEBKGND:{RECT r{};GetClientRect(w,&r);FillRect(HDC(wp),&r,app.panelBrush);return 1;}
    }}catch(...){f->failure=std::current_exception();f->done=true;return m==WM_CREATE?-1:0;}return DefWindowProc(w,m,wp,lp);
}
static bool showPSDConversions(const PSDReadResult& read,const fs::path& path){
    if(read.conversions.empty())return true;if(psdConversionWindow)return false;PSDConversionDialog f;f.read=&read;
    const auto originalID=app.doc.id;const auto originalRevision=app.doc.revision;const bool enabled=IsWindowEnabled(app.window)!=0,busy=app.pixelMoveBusy;bool quit=false,closeOwner=false;int quitCode=0;
    auto close=[&]{psdConversionWindow=nullptr;app.pixelMoveBusy=busy;if(f.window)DestroyWindow(f.window);EnableWindow(app.window,enabled);if(!quit){SetActiveWindow(app.window);SetFocus(app.canvas);}if(closeOwner)PostMessage(app.window,WM_CLOSE,0,0);if(quit)PostQuitMessage(quitCode);};
    try{WNDCLASS wc{};wc.lpfnWndProc=PSDConversionProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorPSDConversions";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=app.panelBrush;wc.hIcon=HICON(GetClassLongPtr(app.window,GCLP_HICON));RegisterClass(&wc);
        RECT parent{},r{0,0,app.u(640),app.u(466)};GetWindowRect(app.window,&parent);AdjustWindowRectEx(&r,WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_DLGMODALFRAME);int width=r.right-r.left,height=r.bottom-r.top;auto caption=std::wstring(tr(L"PSD conversion report"))+L" — "+psdReportName(path.filename().wstring());
        f.window=CreateWindowEx(WS_EX_DLGMODALFRAME,wc.lpszClassName,caption.c_str(),WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,std::max(0L,(parent.left+parent.right-width)/2),std::max(0L,(parent.top+parent.bottom-height)/2),width,height,app.window,nullptr,app.instance,&f);if(!f.window)throw std::runtime_error("Cannot open dialog.");
        psdConversionWindow=f.window;app.pixelMoveBusy=true;EnableWindow(app.window,FALSE);ShowWindow(f.window,SW_SHOW);SetFocus(GetDlgItem(f.window,IDCANCEL));if(app.smoke&&psdConversionInspector)psdConversionInspector(f);
        MSG message{};while(!f.done){int n=GetMessage(&message,nullptr,0,0);if(n<=0){quit=n==0;quitCode=int(message.wParam);break;}
            if(message.hwnd==app.window&&(message.message==WM_CLOSE||message.message==WM_SYSCOMMAND&&(message.wParam&0xfff0)==SC_CLOSE)){closeOwner=true;break;}
            if(message.message==WM_KEYDOWN&&message.wParam==VK_ESCAPE){f.done=true;continue;}
            if(message.message==WM_KEYDOWN&&message.wParam==VK_RETURN){if(GetFocus()==GetDlgItem(f.window,IDOK))SendMessage(f.window,WM_COMMAND,IDOK,0);else if(GetFocus()==GetDlgItem(f.window,IDCANCEL))SendMessage(f.window,WM_COMMAND,IDCANCEL,0);continue;}
            if(!IsDialogMessage(f.window,&message)){TranslateMessage(&message);DispatchMessage(&message);}
        }
    }catch(...){close();throw;}close();if(f.failure)std::rethrow_exception(f.failure);if(f.accepted&&(app.doc.id!=originalID||app.doc.revision!=originalRevision))throw std::runtime_error("Document changed during image operation.");return f.accepted&&!quit&&!closeOwner;
}
