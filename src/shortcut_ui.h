// Native replacement for KeyboardShortcutsSheet/ShortcutRecorder (MIT upstream).
static std::wstring historyCaption(int id){
    std::wstring label=tr(id==Undo?L"&Undo\tCtrl+Z":L"&Redo\tCtrl+Y");
    label=label.substr(0,label.find(L'\t'));
    int action=id==Undo?app.history.undoCommand():app.history.redoCommand();
    const wchar_t* title=nullptr;
    switch(action){
        case BrushTool:title=L"Brush";break;
        case EraseTool:title=L"Eraser";break;
        case MoveTool:title=L"Move";break;
        case Opacity:title=L"Opacity";break;
        case ShowGuides:title=L"Guides";break;
        case LayerEffectsMenu:title=L"Layer Effects";break;
        case TransformControls:title=L"Transform";break;
        default:if(auto definition=shortcutDefinition(action))title=definition->title;
    }
    if(title){
        std::wstring name=tr(title);
        while(!name.empty()&&(name.back()==L'…'||name.back()==L'.'))name.pop_back();
        label+=L" "+name;
    }
    return label;
}
static void refreshShortcutMenus(HMENU menu){
    for(int i=0;i<GetMenuItemCount(menu);++i){
        if(auto sub=GetSubMenu(menu,i)){refreshShortcutMenus(sub);continue;}
        int id=GetMenuItemID(menu,i);auto definition=shortcutDefinition(id);if(!definition)continue;
        MENUITEMINFO mi{sizeof(mi)};mi.fMask=MIIM_DATA|MIIM_STRING;wchar_t buffer[512]={};mi.dwTypeData=buffer;mi.cch=512;GetMenuItemInfo(menu,i,TRUE,&mi);
        auto label=mi.dwItemData?reinterpret_cast<darkmenu::Item*>(mi.dwItemData)->label:std::wstring(buffer);label=label.substr(0,label.find(L'\t'));
        if(id==Undo||id==Redo)label=historyCaption(id);
        auto chord=shortcutLabel(shortcutChord(*definition,app.shortcuts));if(!chord.empty())label+=L"\t"+chord;darkmenu::label(menu,id,label.c_str());
    }
}
static fs::path shortcutsPath(){auto p=app.settingsPath;p+=L".shortcuts.json";return p;}
struct ShortcutEditor {HWND window=nullptr,commands=nullptr,record=nullptr,status=nullptr;ShortcutOverrides draft;bool recording=false,done=false,saved=false;};
static int shortcutRow(ShortcutEditor& f){return int(SendMessage(f.commands,CB_GETCURSEL,0,0));}
static void refreshShortcutEditor(ShortcutEditor& f){
    int row=shortcutRow(f);if(row<0)return;auto chord=shortcutLabel(shortcutChord(shortcutDefinitions()[row],f.draft));
    SetWindowText(f.record,f.recording?tr(L"Press keys; Esc cancels recording"):chord.empty()?tr(L"Unassigned"):chord.c_str());
    auto problem=shortcutProblem(f.draft);if(problem.rfind(L"Shortcut conflict: ",0)==0){std::map<ShortcutChord,const wchar_t*> assigned;for(const auto& d:shortcutDefinitions()){auto c=shortcutChord(d,f.draft);if(!c.key)continue;auto it=assigned.find(c);if(it!=assigned.end()){problem=std::wstring(tr(L"Shortcut conflict: "))+tr(it->second)+L" / "+tr(d.title);break;}assigned[c]=d.title;}}
    else if(!problem.empty())problem=tr(problem.c_str());
    SetWindowText(f.status,problem.empty()?tr(L"Changes take effect after Save. Text fields keep normal editing keys."):problem.c_str());EnableWindow(GetDlgItem(f.window,IDOK),problem.empty()&&!f.recording);
}
static bool recordShortcut(ShortcutEditor& f,int key){
    if(key==VK_ADD)key=VK_OEM_PLUS;if(key==VK_SUBTRACT)key=VK_OEM_MINUS;
    if(!f.recording)return false;if(key==VK_ESCAPE){f.recording=false;refreshShortcutEditor(f);return true;}
    if(key==VK_CONTROL||key==VK_MENU||key==VK_SHIFT||key==VK_LWIN||key==VK_RWIN)return true;
    auto c=currentShortcut(key);if((GetKeyState(VK_LWIN)&0x8000)||(GetKeyState(VK_RWIN)&0x8000)||!supportedShortcutKey(key)||(reservedShortcut(c)&&!(shortcutDefinitions()[shortcutRow(f)].command==PixelSelectAll&&c==ShortcutChord{'A',1}))){
        SetWindowText(f.status,tr(L"This key combination is reserved for Windows or navigation."));return true;
    }
    f.draft[shortcutDefinitions()[shortcutRow(f)].stableID]=c;f.recording=false;refreshShortcutEditor(f);return true;
}
static LRESULT CALLBACK ShortcutRecorderProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data){
    auto& f=*reinterpret_cast<ShortcutEditor*>(data);
    if(m==WM_GETDLGCODE&&f.recording)return DLGC_WANTALLKEYS;
    if((m==WM_KEYDOWN||m==WM_SYSKEYDOWN)&&recordShortcut(f,int(wp)))return 0;
    if(m==WM_NCDESTROY)RemoveWindowSubclass(w,ShortcutRecorderProc,1);return DefSubclassProc(w,m,wp,lp);
}
static LRESULT CALLBACK ShortcutEditorProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto f=reinterpret_cast<ShortcutEditor*>(GetWindowLongPtr(w,GWLP_USERDATA));
    if(m==WM_NCCREATE){f=static_cast<ShortcutEditor*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);f->window=w;SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(f));}if(!f)return DefWindowProc(w,m,wp,lp);
    switch(m){
    case WM_CREATE:{darkFrame(w);
        auto add=[&](const wchar_t* cls,const wchar_t* label,int id,int x,int y,int width,int height,DWORD style=0){HWND h=CreateWindowEx(0,cls,tr(label),WS_CHILD|WS_VISIBLE|style,app.u(x),app.u(y),app.u(width),app.u(height),w,HMENU(INT_PTR(id)),app.instance,nullptr);SendMessage(h,WM_SETFONT,WPARAM(app.font),TRUE);SetWindowTheme(h,L"",L"");darkcombo::attach(h);return h;};
        add(L"STATIC",L"Choose a command, click Record, then press its shortcut.",20,20,18,580,36);
        f->commands=add(L"COMBOBOX",L"",10,20,60,570,420,WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL);
        for(const auto& d:shortcutDefinitions())SendMessage(f->commands,CB_ADDSTRING,0,LPARAM(tr(d.title)));SendMessage(f->commands,CB_SETCURSEL,0,0);
        f->record=add(L"EDIT",L"",11,20,104,370,30,ES_READONLY|ES_AUTOHSCROLL|WS_BORDER|WS_TABSTOP);SetWindowSubclass(f->record,ShortcutRecorderProc,1,DWORD_PTR(f));
        add(L"BUTTON",L"Record",12,404,102,86,32,WS_TABSTOP|BS_OWNERDRAW);add(L"BUTTON",L"Clear",13,504,102,86,32,WS_TABSTOP|BS_OWNERDRAW);
        f->status=add(L"STATIC",L"",14,20,154,570,56);
        add(L"STATIC",L"List arrows, Ctrl+A and mouse modifier gestures retain their contextual behavior. Ctrl+Alt letter chords are reserved for AltGr except Ctrl+Alt+C / Ctrl+Alt+I / Ctrl+Alt+G.",21,20,220,570,72);
        add(L"BUTTON",L"Restore Defaults",15,20,310,156,34,WS_TABSTOP|BS_OWNERDRAW);
        add(L"BUTTON",L"Cancel",IDCANCEL,392,310,90,34,WS_TABSTOP|BS_OWNERDRAW);add(L"BUTTON",L"Save",IDOK,498,310,92,34,WS_TABSTOP|BS_OWNERDRAW);dialogButtonRow(w,app.dpi,404,102,186,32,{12,13});dialogButtonFooter(w,app.dpi,590,310,34,100);
        refreshShortcutEditor(*f);return 0;}
    case WM_COMMAND:{int id=LOWORD(wp);if(id==10&&HIWORD(wp)==CBN_SELCHANGE){f->recording=false;refreshShortcutEditor(*f);}
        else if(id==12){f->recording=true;refreshShortcutEditor(*f);SetFocus(f->record);}
        else if(id==13){f->recording=false;f->draft[shortcutDefinitions()[shortcutRow(*f)].stableID]={};refreshShortcutEditor(*f);}
        else if(id==15){f->recording=false;f->draft.clear();refreshShortcutEditor(*f);}
        else if(id==IDCANCEL){f->done=true;}
        else if(id==IDOK&&!f->recording&&shortcutProblem(f->draft).empty()){
            if(!saveShortcuts(shortcutsPath(),f->draft)){SetWindowText(f->status,tr(L"Could not save shortcut settings. Changes have not been applied."));return 0;}
            app.shortcuts=f->draft;refreshShortcutMenus(editorMenu());DrawMenuBar(app.window);refreshTools();f->saved=f->done=true;
        }return 0;}
    case WM_CLOSE:f->done=true;return 0;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:{auto dc=HDC(wp);SetTextColor(dc,RGB(224,224,224));SetBkColor(dc,m==WM_CTLCOLOREDIT?RGB(30,30,30):RGB(40,40,40));return LRESULT(m==WM_CTLCOLOREDIT?app.fieldBrush:app.panelBrush);}
    case WM_DRAWITEM:{auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);int savedDC=SaveDC(d.hDC);SetDCBrushColor(d.hDC,d.itemState&ODS_SELECTED?RGB(57,78,100):RGB(56,56,56));FillRect(d.hDC,&d.rcItem,HBRUSH(GetStockObject(DC_BRUSH)));SetDCBrushColor(d.hDC,d.itemState&ODS_DISABLED?RGB(65,65,65):RGB(94,94,94));FrameRect(d.hDC,&d.rcItem,HBRUSH(GetStockObject(DC_BRUSH)));SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,d.itemState&ODS_DISABLED?RGB(135,135,135):RGB(225,225,225));SelectObject(d.hDC,app.font);auto label=text(d.hwndItem);RECT r=d.rcItem;DrawText(d.hDC,label.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_CENTER|DT_NOPREFIX);if(d.itemState&ODS_FOCUS)DrawFocusRect(d.hDC,&r);RestoreDC(d.hDC,savedDC);return TRUE;}
    }return DefWindowProc(w,m,wp,lp);
}
static void showShortcuts(const std::function<void(ShortcutEditor&)>& onCreated={}){
    ShortcutEditor f;f.draft=app.shortcuts;RECT r;GetWindowRect(app.window,&r);
    WNDCLASS wc{};wc.lpfnWndProc=ShortcutEditorProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorShortcuts";wc.hbrBackground=app.panelBrush;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=HICON(GetClassLongPtr(app.window,GCLP_HICON));RegisterClass(&wc);
    RECT size{0,0,app.u(610),app.u(370)};AdjustWindowRectEx(&size,WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_DLGMODALFRAME);int width=size.right-size.left,height=size.bottom-size.top;
    f.window=CreateWindowEx(WS_EX_DLGMODALFRAME,L"CompositorShortcuts",tr(L"Keyboard shortcuts"),WS_CAPTION|WS_SYSMENU,(r.left+r.right-width)/2,(r.top+r.bottom-height)/2,width,height,app.window,nullptr,app.instance,&f);
    if(!f.window)throw std::runtime_error("Cannot open dialog.");EnableWindow(app.window,FALSE);ShowWindow(f.window,SW_SHOW);SetFocus(f.commands);
    try{if(onCreated)onCreated(f);MSG msg;while(!f.done){int result=GetMessage(&msg,nullptr,0,0);if(result<=0){if(!result)PostQuitMessage(int(msg.wParam));break;}if(f.recording&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)){recordShortcut(f,int(msg.wParam));continue;}if(msg.message==WM_KEYDOWN&&msg.wParam==VK_RETURN){SendMessage(f.window,WM_COMMAND,IDOK,0);continue;}if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE){f.done=true;continue;}if(!IsDialogMessage(f.window,&msg)){TranslateMessage(&msg);DispatchMessage(&msg);}}}
    catch(...){EnableWindow(app.window,TRUE);DestroyWindow(f.window);SetActiveWindow(app.window);throw;}
    EnableWindow(app.window,TRUE);DestroyWindow(f.window);SetActiveWindow(app.window);SetFocus(app.canvas);
}
