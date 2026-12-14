{
    auto previousColor=app.color;auto colorRevision=app.doc.revision;auto colorHistory=app.history.canUndo();
    auto sendPickerMouse=[](ColorPicker& f,UINT event,int x,int y){SendMessage(f.window,event,event==WM_LBUTTONUP?0:MK_LBUTTON,MAKELPARAM(f.u(x),f.u(y)));};
    // Compare incremental drag frames with a freshly composed reference. This
    // catches stale markers, clipped hue lines and accidentally erased previews.
    // Warm the native control/theme caches before measuring dialog ownership.
    showColorPicker([](ColorPicker& f){RedrawWindow(f.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);SendMessage(f.window,WM_COMMAND,IDCANCEL,0);});
    DWORD beforePickerGDI=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
    showColorPicker([&](ColorPicker& f){
        RedrawWindow(f.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);
        auto dc=GetDC(f.window);RECT client;GetClientRect(f.window,&client);
        auto reference=CreateCompatibleDC(dc);auto bitmap=CreateCompatibleBitmap(dc,client.right,client.bottom);auto previous=SelectObject(reference,bitmap);
        bool frames=true;auto compare=[&](){FillRect(reference,&client,app.panelBrush);drawColorPicker(f,reference);
            for(int y=52;y<280;y+=17)for(int x=300;x<610;x+=13)frames&=GetPixel(f.buffer,f.u(x),f.u(y))==GetPixel(reference,f.u(x),f.u(y));
            frames&=GetPixel(f.buffer,f.u(670),f.u(70))==f.working&&GetPixel(f.buffer,f.u(670),f.u(110))==f.original;
        };
        sendPickerMouse(f,WM_LBUTTONDOWN,330,90);
        for(int i=0;i<240;++i){sendPickerMouse(f,WM_MOUSEMOVE,310+(i*37)%250,55+(i*23)%220);UpdateWindow(f.window);if(i%30==0)compare();}
        sendPickerMouse(f,WM_LBUTTONUP,440,150);UpdateWindow(f.window);compare();
        check(frames,"continuous SV drag restores old markers and matches fresh frames without erasing original preview");
        auto exact=PickerHSB{f.hsb.hue,(f.u(440)/double(f.dpi)-300)/269.,1-(f.u(150)/double(f.dpi)-50)/229.}.rgb();
        check(f.working==exact&&text(GetDlgItem(f.window,10))==colorHex(exact)&&GetCapture()!=f.window,"mouse release applies final pointer color and synchronized hex after rapid drag");
        frames=true;sendPickerMouse(f,WM_LBUTTONDOWN,594,55);
        for(int i=0;i<120;++i){sendPickerMouse(f,WM_MOUSEMOVE,594,50+(i*31)%230);UpdateWindow(f.window);if(i%15==0)compare();}
        sendPickerMouse(f,WM_LBUTTONUP,594,279);UpdateWindow(f.window);compare();
        check(frames,"continuous hue drag matches fresh gradients and removes old hue markers");
        auto preview=GetPixel(f.buffer,f.u(670),f.u(70));SendMessage(f.window,WM_ERASEBKGND,WPARAM(f.buffer),0);
        check(GetPixel(f.buffer,f.u(670),f.u(70))==preview,"background erase never exposes a blank frame during picker refresh");
        bool resized=true;for(int dpi:{144,96,120}){RECT r;GetWindowRect(f.window,&r);RECT size{r.left,r.top,r.left+754*dpi/96,r.top+510*dpi/96};AdjustWindowRectEx(&size,WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_DLGMODALFRAME);SendMessage(f.window,WM_DPICHANGED,MAKEWPARAM(dpi,dpi),LPARAM(&size));UpdateWindow(f.window);RECT c;GetClientRect(f.window,&c);resized&=f.bufferWidth==c.right&&f.bufferHeight==c.bottom&&GetPixel(f.buffer,f.u(670),f.u(70))==f.working;}
        check(resized,"picker back buffer resizes across DPI changes and preserves chosen preview color");
        SelectObject(reference,previous);DeleteObject(bitmap);DeleteDC(reference);ReleaseDC(f.window,dc);SendMessage(f.window,WM_COMMAND,IDCANCEL,0);
    });
    auto afterPickerGDI=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);log<<"PICKER GDI before="<<beforePickerGDI<<" after="<<afterPickerGDI<<"\n";
    check(afterPickerGDI<=beforePickerGDI+1,"closing picker releases drag and DPI drawing resources");
    app.commonColors={};
    COLORREF direct=0;showColorPicker([&](ColorPicker& f){
        check(text(f.window)==tr(L"Color Picker (Foreground Color)")&&text(GetDlgItem(f.window,31))==tr(L"Common colors (20 slots)"),"native color picker uses current language and twenty-slot common palette");
        bool twenty=true;for(int i=0;i<20;++i)twenty&=GetDlgItem(f.window,148+i)!=nullptr;check(twenty&&!GetDlgItem(f.window,168),"picker has exactly twenty common color slots");
        SendMessage(f.window,WM_COMMAND,148+4,0);check(f.slot==4&&f.working==f.original,"selecting empty common slot keeps the currently chosen color");
        auto hue=f.hsb.hue;sendPickerMouse(f,WM_LBUTTONDOWN,440,150);sendPickerMouse(f,WM_LBUTTONUP,440,150);direct=PickerHSB{hue,(f.u(440)/double(f.dpi)-300)/269.,1-(f.u(150)/double(f.dpi)-50)/229.}.rgb();
        check(f.working==direct&&text(GetDlgItem(f.window,10))==colorHex(direct)&&f.draft==app.commonColors,"field selection immediately updates preview and RGB hex without saving a swatch");
        PostMessage(f.window,WM_KEYDOWN,VK_RETURN,0);
    });check(app.color==direct&&app.commonColors==CommonColors{},"Enter directly accepts newly selected field color without using common colors");
    check(app.doc.revision==colorRevision&&app.history.canUndo()==colorHistory,"changing paint color leaves document revision and undo unchanged");
    showColorPicker([&](ColorPicker& f){auto old=f.working;sendPickerMouse(f,WM_LBUTTONDOWN,594,150);sendPickerMouse(f,WM_LBUTTONUP,594,150);check(f.working!=old&&f.hsb.hue>200&&f.hsb.hue<205,"hue strip immediately changes working color");
        sendPickerMouse(f,WM_LBUTTONDOWN,400,120);sendPickerMouse(f,WM_MOUSEMOVE,-30,900);sendPickerMouse(f,WM_LBUTTONUP,-30,900);check(f.working==RGB(0,0,0)&&GetCapture()!=f.window,"picker drag outside field clamps safely and releases mouse capture");
        SendMessage(f.window,WM_COMMAND,100+9,0);check(f.working==basicColors()[9],"basic palette click selects color immediately");PostMessage(f.window,WM_KEYDOWN,VK_ESCAPE,0);
    });check(app.color==direct&&app.commonColors==CommonColors{},"Escape cancels new working color and palette changes");
    showColorPicker([&](ColorPicker& f){SetWindowText(GetDlgItem(f.window,10),L"#C2E0FC");check(f.working==RGB(194,224,252)&&text(GetDlgItem(f.window,11))==L"194"&&text(GetDlgItem(f.window,12))==L"224"&&text(GetDlgItem(f.window,13))==L"252","hex input updates RGB and working preview without an Add step");
        SetWindowText(GetDlgItem(f.window,11),L"256");check(!f.valid&&!IsWindowEnabled(GetDlgItem(f.window,IDOK))&&!IsWindowEnabled(GetDlgItem(f.window,20)),"invalid RGB disables OK and swatch save");SendMessage(f.window,WM_COMMAND,IDOK,0);check(!f.done&&app.color==direct,"programmatic OK cannot bypass invalid color entry");
        SetWindowText(GetDlgItem(f.window,11),L"12");SetWindowText(GetDlgItem(f.window,12),L"34");SetWindowText(GetDlgItem(f.window,13),L"56");check(f.valid&&f.working==RGB(12,34,56)&&text(GetDlgItem(f.window,10))==L"#0C2238","RGB fields accept exact color and synchronize hex");
        SetWindowText(GetDlgItem(f.window,10),L"#GG0000");check(!f.valid&&!IsWindowEnabled(GetDlgItem(f.window,IDOK)),"invalid hex is rejected before color acceptance");
        SetWindowText(GetDlgItem(f.window,10),L"abc");check(f.valid&&f.working==RGB(170,187,204),"native hex input supports upstream three-digit shorthand");
        for(int i=0;i<20;++i){SendMessage(f.window,WM_COMMAND,148+i,0);SetWindowText(GetDlgItem(f.window,10),colorHex(basicColors()[i]).c_str());SendMessage(f.window,WM_COMMAND,20,0);}
        check(std::all_of(f.draft.begin(),f.draft.end(),[](auto c){return bool(c);})&&app.commonColors==CommonColors{},"twenty populated slots remain a draft until OK");
        SendMessage(f.window,WM_COMMAND,148+19,0);SetWindowText(GetDlgItem(f.window,10),L"#0C2238");SendMessage(f.window,WM_COMMAND,20,0);check(f.draft[19]==RGB(12,34,56)&&f.draft[18]==basicColors()[18],"full palette explicitly replaces selected slot without evicting other colors");
        SendMessage(f.window,WM_COMMAND,IDOK,0);
    });CommonColors reloaded{};check(app.color==RGB(12,34,56)&&loadCommonColors(commonColorsPath(),reloaded)&&reloaded==app.commonColors,"OK applies chosen color and persists all twenty common colors");
    auto persisted=app.commonColors;
    showColorPicker([&](ColorPicker& f){SendMessage(f.window,WM_COMMAND,148+2,0);check(f.working==*persisted[2],"clicking a remembered color immediately selects it");
        RedrawWindow(f.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".color-picker.png",f.window,true);
        bool inside=true,separate=true;for(int dpi:{96,120,144}){RECT r;GetWindowRect(f.window,&r);RECT resize{r.left,r.top,r.left+754*dpi/96,r.top+510*dpi/96};AdjustWindowRectEx(&resize,WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_DLGMODALFRAME);SendMessage(f.window,WM_DPICHANGED,MAKEWPARAM(dpi,dpi),LPARAM(&resize));RECT client;GetClientRect(f.window,&client);std::vector<RECT> boxes;for(const auto& c:f.controls){RECT b;GetWindowRect(c.window,&b);MapWindowPoints(nullptr,f.window,reinterpret_cast<POINT*>(&b),2);inside&=b.left>=0&&b.top>=0&&b.right<=client.right&&b.bottom<=client.bottom;boxes.push_back(b);}for(size_t a=0;a<boxes.size();++a)for(size_t b=a+1;b<boxes.size();++b){RECT overlap;separate&=!IntersectRect(&overlap,&boxes[a],&boxes[b]);}}
        check(inside&&separate,"color picker controls fit at 100 125 and 150 percent DPI without overlap");
        SendMessage(f.window,WM_COMMAND,148+2,0);SendMessage(f.window,WM_COMMAND,21,0);check(!f.draft[2]&&app.commonColors==persisted,"Clear removes only selected draft slot");SendMessage(f.window,WM_COMMAND,IDCANCEL,0);
    });check(app.commonColors==persisted&&app.color==RGB(12,34,56),"Cancel discards common color deletion and recalled working color");
    showColorPicker([&](ColorPicker& f){SendMessage(f.window,WM_COMMAND,148+2,0);SendMessage(f.window,WM_COMMAND,21,0);SendMessage(f.window,WM_COMMAND,IDOK,0);});check(!app.commonColors[2]&&app.commonColors[19]==persisted[19]&&loadCommonColors(commonColorsPath(),reloaded)&&reloaded==app.commonColors,"cleared common slot stays empty after settings reload while last slot survives");
    auto originalSettings=app.settingsPath;auto beforeFailure=app.commonColors;auto colorBeforeFailure=app.color;app.settingsPath=app.smokePath.parent_path()/L"missing-palette-directory"/L"language";
    showColorPicker([&](ColorPicker& f){SendMessage(f.window,WM_COMMAND,148+3,0);SetWindowText(GetDlgItem(f.window,10),L"#F00");SendMessage(f.window,WM_COMMAND,20,0);SendMessage(f.window,WM_COMMAND,IDOK,0);check(!f.done&&app.color==colorBeforeFailure&&app.commonColors==beforeFailure&&text(f.status)==tr(L"Could not save common colors. Changes have not been applied."),"failed palette persistence retains dialog draft and leaves live settings untouched");SendMessage(f.window,WM_COMMAND,IDCANCEL,0);});app.settingsPath=originalSettings;
    // Exercise the real nonblocking toolbar/menu command and posted Enter through the main message loop.
    SetTimer(app.window,82,40,[](HWND w,UINT,UINT_PTR,DWORD){KillTimer(w,82);auto picker=floatingColor?floatingColor->window:nullptr;SetDlgItemText(picker,10,L"#C2E0FC");PostMessage(picker,WM_KEYDOWN,VK_RETURN,0);});command(Color);auto pickerCommandDeadline=GetTickCount64()+5000;while(floatingColor&&GetTickCount64()<pickerCommandDeadline){MSG pending;while(PeekMessage(&pending,nullptr,0,0,PM_REMOVE))dispatchEditorMessage(pending);std::this_thread::sleep_for(std::chrono::milliseconds(1));}check(!floatingColor&&app.color==RGB(194,224,252),"Color command opens custom picker and Enter accepts hex color directly");
    command(NewPaintLayer);app.brushOpacity=1;set(BrushOpacity,L"100");set(BrushSize,L"10");mouse(WM_LBUTTONDOWN,40,40);mouse(WM_LBUTTONUP,40,40);auto pickedPixel=app.active()->image->at(40,40);check(pickedPixel.r==194&&pickedPixel.g==224&&pickedPixel.b==252&&pickedPixel.a==255,"brush immediately paints the accepted picker color without saving or recalling a common swatch");resetBatch();
    app.commonColorsLoadFailed=true;showColorPicker([&](ColorPicker& f){check(text(f.status).find(tr(L"Could not load common colors; empty slots are shown."))!=std::wstring::npos,"palette load failure is reported inside color picker");SendMessage(f.window,WM_COMMAND,IDOK,0);});check(app.commonColorsLoadFailed,"ordinary color acceptance does not falsely clear an unresolved palette load failure");app.commonColorsLoadFailed=false;
    // Leave slot 20 for verify.ps1's independent new-process startup witness.
    app.commonColors[19]=RGB(12,34,56);check(saveCommonColors(commonColorsPath(),app.commonColors),"common color restart witness saves slot twenty");
    app.color=previousColor;SetKeyboardState(selectionSavedKeys);
}
