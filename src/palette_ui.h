// CommandPalette.swift / CommandPaletteView.swift (MIT). Real menu snapshots,
// tool modes, fuzzy search and nonmodal keyboard launcher; Win32 implementation.
constexpr UINT PaletteExecute=WM_APP+19;
struct PaletteUI {
    HWND window=nullptr,search=nullptr,list=nullptr,empty=nullptr;HFONT font=nullptr,searchFont=nullptr;
    PaletteModel model;float dpi=1;bool updating=false,composing=false;int u(int n)const{return int(std::round(n*dpi));}
};
static PaletteUI palette;
static void closePalette(bool focus=true){
    auto window=palette.window;if(!window)return;palette.window=nullptr;DestroyWindow(window);
    if(focus&&IsWindow(app.window)){SetActiveWindow(app.window);SetFocus(app.canvas);}
}
static std::wstring paletteMenuLabel(HMENU menu,int index){
    wchar_t name[512]{};MENUITEMINFO item{sizeof(item)};item.fMask=MIIM_STRING|MIIM_DATA;item.dwTypeData=name;item.cch=512;GetMenuItemInfo(menu,index,TRUE,&item);
    return paletteCaption(item.dwItemData?reinterpret_cast<darkmenu::Item*>(item.dwItemData)->label:std::wstring(name));
}
static std::vector<PaletteEntry> paletteEntries(){
    refreshLayerMenus();refreshClipboardMenus();refreshSnapMenus();refreshGuideMenus();refreshWorkspaceMenus();std::vector<PaletteEntry> entries;
    std::function<void(HMENU,std::wstring,std::wstring)> collect=[&](HMENU menu,std::wstring path,std::wstring english){
        for(int index=0;index<GetMenuItemCount(menu);++index){MENUITEMINFO item{sizeof(item)};item.fMask=MIIM_FTYPE|MIIM_STATE|MIIM_ID|MIIM_SUBMENU;GetMenuItemInfo(menu,index,TRUE,&item);if(item.fType&MFT_SEPARATOR)continue;
            auto name=paletteMenuLabel(menu,index);if(name.empty())continue;auto title=path.empty()?name:path+L" › "+name;
            if(item.hSubMenu){if(path.empty()&&index==8)continue;static const wchar_t* roots[]={L"File",L"Edit",L"Layer",L"Adjust",L"Select",L"Filter",L"View",L"Language",L"Help"};auto alias=path.empty()&&index<9?std::wstring(roots[index]):english+L" › "+name;collect(item.hSubMenu,title,alias);continue;}
            if(item.wID==CommandPalette||item.wID==About||item.wID==Exit)continue;
            PaletteEntry entry;entry.command=int(item.wID);entry.title=title;entry.enabled=!(item.fState&(MFS_DISABLED|MFS_GRAYED));entry.checked=(item.fState&MFS_CHECKED)!=0;
            if(auto definition=shortcutDefinition(entry.command)){entry.shortcut=shortcutLabel(shortcutChord(*definition,app.shortcuts));entry.alias=english+L" › "+paletteCaption(definition->title);}
            if(entry.command==AddLayerMask){entry.command=RevealSelectionMask;auto label=app.doc.pixelSelection?L"Add Layer Mask from Selection":L"Add layer mask";entry.title=path+L" › "+tr(label);entry.alias=english+L" › "+label;}
            if(entry.command==HideSelectionMask){auto label=app.doc.pixelSelection?L"Add Layer Mask Hiding Selection":L"Add Layer Mask (Hide All)";entry.title=path+L" › "+tr(label);entry.alias=english+L" › "+label;}
            entries.push_back(std::move(entry));
        }
    };collect(editorMenu(),{},{});
    auto tool=[&](const wchar_t* title,int id,int mode=-1){PaletteEntry entry;entry.title=std::wstring(tr(L"Tool"))+L" › "+tr(title);entry.alias=L"Tool › "+std::wstring(title);entry.command=id;entry.mode=mode;entry.enabled=!app.doc.id.empty();if(auto d=shortcutDefinition(id))entry.shortcut=shortcutLabel(shortcutChord(*d,app.shortcuts));entries.push_back(std::move(entry));};
    tool(L"Move / Transform",MoveTool);tool(L"Rectangular Marquee",MarqueeTool,0);tool(L"Elliptical Marquee",MarqueeTool,1);tool(L"Lasso",LassoTool,0);tool(L"Polygonal Lasso",LassoTool,1);tool(L"Magic Wand",WandTool,0);tool(L"Object Selection",WandTool,1);tool(L"Crop",CropTool);tool(L"Brush",BrushTool);tool(L"Eraser",EraseTool);tool(L"Spot Healing",HealingTool);tool(L"Clone Stamp",CloneTool);tool(L"Liquify",SmearTool,0);tool(L"Blur",SmearTool,1);tool(L"Smudge",SmearTool,2);tool(L"Gradient",GradientTool);tool(L"Rectangle",ShapeTool,0);tool(L"Ellipse",ShapeTool,1);tool(L"Line",ShapeTool,2);tool(L"Eyedropper",EyedropperTool);tool(L"Hand",HandTool);tool(L"Zoom",ZoomTool);
    return entries;
}
static void executePalette(int id,int mode){
    if(workspaceBusy())return;
    if(auto state=GetMenuState(editorMenu(),id,MF_BYCOMMAND);state!=UINT(-1)&&(state&(MF_DISABLED|MF_GRAYED)))return;
    command(id);if(app.tool!=id||mode<0)return;
    if(id==ShapeTool&&mode<=2)app.shapeKind=ShapeKind(mode);
    else if(id==SmearTool&&mode<=2)smearMode=SmearMode(mode);
    else if(id==MarqueeTool&&mode<=1)marquee.shape=mode?MarqueeShape::Ellipse:MarqueeShape::Rectangle;
    else if(id==LassoTool&&mode<=1)marquee.lassoKind=mode?LassoKind::Polygonal:LassoKind::Freehand;
    else if(id==WandTool&&mode<=1)wandObjectMode=mode!=0;
    refreshTools();SetFocus(app.canvas);
}
static void runPaletteSelection(){
    const auto* selected=palette.model.selected();if(!selected)return;if(!selected->enabled){MessageBeep(MB_OK);return;}
    auto entry=*selected;closePalette();PostMessage(app.window,PaletteExecute,WPARAM(entry.command),LPARAM(entry.mode));
}
static void refreshPaletteResults(){
    if(!palette.list)return;palette.updating=true;SendMessage(palette.list,WM_SETREDRAW,FALSE,0);SendMessage(palette.list,LB_RESETCONTENT,0,0);
    for(auto index:palette.model.results)SendMessage(palette.list,LB_ADDSTRING,0,LPARAM(palette.model.entries[index].title.c_str()));
    SendMessage(palette.list,LB_SETCURSEL,palette.model.selection,0);SendMessage(palette.list,WM_SETREDRAW,TRUE,0);InvalidateRect(palette.list,nullptr,FALSE);UpdateWindow(palette.list);
    ShowWindow(palette.empty,palette.model.results.empty()?SW_SHOW:SW_HIDE);palette.updating=false;
}
static bool paletteKey(MSG& msg){
    if(!palette.window||(msg.message!=WM_KEYDOWN&&msg.message!=WM_SYSKEYDOWN))return false;
    if(palette.composing)return false;
    if(shortcutCommand(currentShortcut(int(msg.wParam)),app.shortcuts)==CommandPalette){if(!(msg.lParam&(LPARAM(1)<<30)))closePalette();return true;}
    if(msg.wParam==VK_ESCAPE){closePalette();return true;}
    if(msg.wParam==VK_UP||msg.wParam==VK_DOWN){palette.model.move(msg.wParam==VK_UP?-1:1);SendMessage(palette.list,LB_SETCURSEL,palette.model.selection,0);InvalidateRect(palette.list,nullptr,FALSE);return true;}
    if(msg.wParam==VK_RETURN){runPaletteSelection();return true;}return false;
}
static LRESULT CALLBACK PaletteControlProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(window==palette.search){if(message==WM_IME_STARTCOMPOSITION)palette.composing=true;if(message==WM_IME_ENDCOMPOSITION)palette.composing=false;}
    if(message==WM_KEYDOWN||message==WM_SYSKEYDOWN){MSG msg{};msg.hwnd=window;msg.message=message;msg.wParam=wp;msg.lParam=lp;if(paletteKey(msg))return 0;}
    if(window==palette.list&&message==WM_ERASEBKGND)return 1;
    if(window==palette.list&&message==WM_PAINT){PAINTSTRUCT paint{};HDC dc=BeginPaint(window,&paint);RECT r{};GetClientRect(window,&r);HDC mem=CreateCompatibleDC(dc);HBITMAP bitmap=CreateCompatibleBitmap(dc,std::max(1L,r.right),std::max(1L,r.bottom));auto old=SelectObject(mem,bitmap);FillRect(mem,&r,app.fieldBrush);DefSubclassProc(window,WM_PRINTCLIENT,WPARAM(mem),PRF_CLIENT);BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);SelectObject(mem,old);DeleteObject(bitmap);DeleteDC(mem);EndPaint(window,&paint);return 0;}
    if(window==palette.list&&message==WM_LBUTTONUP){auto result=DefSubclassProc(window,message,wp,lp);auto hit=SendMessage(window,LB_ITEMFROMPOINT,0,lp);if(!HIWORD(hit)&&LOWORD(hit)<palette.model.results.size()){palette.model.selection=LOWORD(hit);runPaletteSelection();}return result;}
    return DefSubclassProc(window,message,wp,lp);
}
static void layoutPalette(){
    RECT r{};GetClientRect(palette.window,&r);MoveWindow(palette.search,palette.u(14),palette.u(12),std::max(1,int(r.right)-palette.u(28)),palette.u(32),TRUE);
    MoveWindow(palette.list,palette.u(6),palette.u(55),std::max(1,int(r.right)-palette.u(12)),std::max(1,int(r.bottom)-palette.u(61)),TRUE);MoveWindow(palette.empty,palette.u(12),palette.u(132),std::max(1,int(r.right)-palette.u(24)),palette.u(32),TRUE);
}
static void paletteFonts(){
    auto old=palette.font,oldSearch=palette.searchFont;palette.font=CreateFont(-palette.u(13),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,fontName());palette.searchFont=CreateFont(-palette.u(17),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,fontName());
    SendMessage(palette.search,WM_SETFONT,WPARAM(palette.searchFont),TRUE);for(auto h:{palette.list,palette.empty})SendMessage(h,WM_SETFONT,WPARAM(palette.font),TRUE);if(old)DeleteObject(old);if(oldSearch)DeleteObject(oldSearch);SendMessage(palette.list,LB_SETITEMHEIGHT,0,palette.u(28));
}
static LRESULT CALLBACK PaletteProc(HWND window,UINT message,WPARAM wp,LPARAM lp){
    switch(message){
    case WM_NCCREATE:palette.window=window;break;
    case WM_CREATE:{darkFrame(window);auto child=[&](const wchar_t* cls,const wchar_t* label,int id,DWORD style){auto h=CreateWindowEx(0,cls,tr(label),WS_CHILD|WS_VISIBLE|style,0,0,1,1,window,HMENU(INT_PTR(id)),app.instance,nullptr);if(!h)throw std::runtime_error("Cannot create Windows control.");SetWindowTheme(h,L"",L"");return h;};
        palette.search=child(L"EDIT",L"",10,WS_TABSTOP|ES_AUTOHSCROLL);SendMessage(palette.search,EM_SETCUEBANNER,TRUE,LPARAM(tr(L"Search commands and tools")));SendMessage(palette.search,EM_SETLIMITTEXT,256,0);
        palette.list=child(L"LISTBOX",L"",11,LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOINTEGRALHEIGHT|WS_VSCROLL);palette.empty=child(L"STATIC",L"No commands match",12,SS_CENTER);
        for(auto h:{palette.search,palette.list})SetWindowSubclass(h,PaletteControlProc,1,0);paletteFonts();palette.model.rank();refreshPaletteResults();layoutPalette();return 0;}
    case WM_SIZE:layoutPalette();return 0;
    case WM_DPICHANGED:{palette.dpi=HIWORD(wp)/96.f;paletteFonts();auto r=reinterpret_cast<RECT*>(lp);SetWindowPos(window,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);layoutPalette();return 0;}
    case WM_ACTIVATE:if(LOWORD(wp)==WA_INACTIVE){closePalette(false);return 0;}break;
    case WM_CLOSE:closePalette();return 0;
    case WM_COMMAND:if(LOWORD(wp)==10&&HIWORD(wp)==EN_CHANGE&&!palette.updating){palette.model.search(text(palette.search));refreshPaletteResults();}else if(LOWORD(wp)==11&&HIWORD(wp)==LBN_SELCHANGE){auto row=SendMessage(palette.list,LB_GETCURSEL,0,0);if(row!=LB_ERR)palette.model.selection=int(row);}return 0;
    case WM_MEASUREITEM:reinterpret_cast<MEASUREITEMSTRUCT*>(lp)->itemHeight=palette.u(28);return TRUE;
    case WM_DRAWITEM:{const auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);if(d.itemID>=palette.model.results.size())return TRUE;const auto& entry=palette.model.entries[palette.model.results[d.itemID]];int saved=SaveDC(d.hDC);SetDCBrushColor(d.hDC,d.itemState&ODS_SELECTED?RGB(57,78,100):RGB(30,30,30));FillRect(d.hDC,&d.rcItem,HBRUSH(GetStockObject(DC_BRUSH)));SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,entry.enabled?RGB(222,222,222):RGB(110,110,110));SelectObject(d.hDC,palette.font);
        RECT title=d.rcItem;title.left+=palette.u(8);title.right-=palette.u(8);SIZE shortcut{};if(!entry.shortcut.empty()){GetTextExtentPoint32(d.hDC,entry.shortcut.c_str(),int(entry.shortcut.size()),&shortcut);DrawText(d.hDC,entry.shortcut.c_str(),-1,&title,DT_RIGHT|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);title.right-=shortcut.cx+palette.u(14);}if(entry.checked){RECT mark=title;mark.right=mark.left+palette.u(16);DrawText(d.hDC,L"✓",-1,&mark,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);title.left+=palette.u(18);}DrawText(d.hDC,entry.title.c_str(),-1,&title,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);RestoreDC(d.hDC,saved);return TRUE;}
    case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:case WM_CTLCOLORSTATIC:SetBkColor(HDC(wp),RGB(30,30,30));SetTextColor(HDC(wp),RGB(222,222,222));return LRESULT(app.fieldBrush);
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT p;HDC dc=BeginPaint(window,&p);RECT r{};GetClientRect(window,&r);FillRect(dc,&r,app.fieldBrush);HPEN pen=CreatePen(PS_SOLID,1,RGB(65,65,65));auto old=SelectObject(dc,pen);MoveToEx(dc,0,palette.u(50),nullptr);LineTo(dc,r.right,palette.u(50));SelectObject(dc,old);DeleteObject(pen);EndPaint(window,&p);return 0;}
    case WM_NCDESTROY:if(palette.window==window)palette.window=nullptr;if(palette.font)DeleteObject(palette.font);if(palette.searchFont)DeleteObject(palette.searchFont);palette.font=palette.searchFont=nullptr;break;
    }return DefWindowProc(window,message,wp,lp);
}
static void togglePalette(){
    if(palette.window){closePalette();return;}if(workspaceBusy())return;palette.model={};palette.model.entries=paletteEntries();palette.dpi=app.dpi;palette.composing=false;
    WNDCLASS cls{};cls.hInstance=app.instance;cls.lpfnWndProc=PaletteProc;cls.lpszClassName=L"CompositorCommandPalette";cls.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClass(&cls);
    RECT editor{};GetWindowRect(app.window,&editor);int width=palette.u(410),height=palette.u(290);HWND window=CreateWindowEx(WS_EX_TOOLWINDOW,cls.lpszClassName,tr(L"Command Palette"),WS_POPUP|WS_BORDER|WS_CLIPCHILDREN,(editor.left+editor.right-width)/2,(editor.top+editor.bottom-height)/2,width,height,app.window,nullptr,app.instance,nullptr);
    if(!window)throw std::runtime_error("Cannot create Windows control.");ShowWindow(window,SW_SHOW);SetActiveWindow(window);SetFocus(palette.search);
}
