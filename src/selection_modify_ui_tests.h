{
    auto savedDoc=app.doc;auto savedTarget=app.maskTarget;auto savedTool=app.tool;auto savedColor=app.color;auto modifySavedKeys=app.shortcuts;
    BYTE keyboard[256],clearKeys[256]={};GetKeyboardState(keyboard);SetKeyboardState(clearKeys);
    Document fixture;fixture.id=newID();fixture.width=640;fixture.height=400;fixture.active=0;Layer paint;paint.id=newID();paint.name=L"Feather / 羽化效果";paint.width=640;paint.height=400;paint.image=std::make_shared<Image>(640,400);fixture.layers={paint};
    app.doc=fixture;app.selection={};app.maskTarget.clear();app.viewsMaskAlone=false;app.history.clear();app.tool=MarqueeTool;sync();fit();requestRender();
    check(GetMenuState(editorMenu(),FeatherSelection,MF_BYCOMMAND)&MF_GRAYED,"feather is disabled with no selection");
    auto hard=marqueeSelection({170,90,470,310},MarqueeShape::Rectangle,true,640,400);commitPixelSelection(hard);app.history.clear();
    check(!(GetMenuState(editorMenu(),ExpandSelection,MF_BYCOMMAND)&MF_GRAYED),"expand enabled for a nonempty selection");
    auto modifyRevision=app.doc.revision;promptSelectionAmount(FeatherSelection,[&](ImageSheet& f){
        check(text(f.window)==tr(L"Feather Selection")&&GetFocus()==GetDlgItem(f.window,10),"localized dark feather dialog focuses radius field");
        for(auto invalid:{L"",L"0",L"251",L"-1",L"3.5",L"abc"}){SetDlgItemText(f.window,10,invalid);check(!IsWindowEnabled(GetDlgItem(f.window,IDOK)),"invalid feather amount disables confirmation");}
        SetDlgItemText(f.window,10,L"36");check(IsWindowEnabled(GetDlgItem(f.window,IDOK)),"valid feather radius enables confirmation");
        RedrawWindow(f.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".selection-amount.png",f.window,true);SendMessage(f.window,WM_COMMAND,IDCANCEL,0);
    });check(app.doc.pixelSelection==hard&&app.doc.revision==modifyRevision&&!app.history.canUndo(),"cancel leaves selection revision and history unchanged");
    promptSelectionAmount(FeatherSelection,[&](ImageSheet& f){SetDlgItemText(f.window,10,L"36");SendMessage(f.window,WM_COMMAND,IDOK,0);});auto soft=app.doc.pixelSelection;
    check(soft->feather==36&&soft->mask==hard->mask&&app.history.canUndo(),"confirmed feather commits only coverage in one history step");
    command(Undo);check(app.doc.pixelSelection==hard&&!app.history.canUndo(),"one undo restores hard selection");command(Redo);check(app.doc.pixelSelection==soft,"redo restores exact feather snapshot");
    app.color=RGB(235,90,40);command(Fill);check(app.active()->image->at(169,200).a>100&&app.active()->image->at(169,200).a<140,"native fill actually fades outside marching ants");
    check(waitForDisplay(),"feather fill render finishes");RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".selection-feather.png",app.window,true);
    command(Undo);check(app.active()->image->at(169,200).a==0&&app.doc.pixelSelection==soft,"undo fill retains active soft selection");
    promptSelectionAmount(ExpandSelection,[&](ImageSheet& f){SetDlgItemText(f.window,10,L"501");check(!IsWindowEnabled(GetDlgItem(f.window,IDOK)),"expand rejects amounts above 500");SetDlgItemText(f.window,10,L"12");SendMessage(f.window,WM_COMMAND,IDOK,0);});
    check(app.doc.pixelSelection->feather==36&&app.doc.pixelSelection->contains(160,200),"native expand preserves feather and changes hard outline");command(Undo);check(app.doc.pixelSelection==soft,"expand undo restores original geometry and coverage");
    promptSelectionAmount(ContractSelection,[&](ImageSheet& f){SetDlgItemText(f.window,10,L"500");SendMessage(f.window,WM_COMMAND,IDOK,0);});
    check(app.doc.pixelSelection&&app.doc.pixelSelection->empty()&&(GetMenuState(editorMenu(),FeatherSelection,MF_BYCOMMAND)&MF_GRAYED),"over-contract keeps explicit empty state and disables modify menu");auto emptyRev=app.doc.revision;command(Fill);check(app.doc.revision==emptyRev,"fill on explicit empty selection is a no-op");command(Undo);
    app.shortcuts["expand-selection"]={VK_F9,0};refreshShortcutMenus(editorMenu());SetFocus(app.canvas);
    SetTimer(app.window,805,30,[](HWND w,UINT,UINT_PTR id,DWORD){HWND sheet=FindWindowEx(nullptr,nullptr,L"CompositorImageSheet",nullptr);if(sheet&&GetWindow(sheet,GW_OWNER)==w){KillTimer(w,id);SetDlgItemText(sheet,10,L"5");SendMessage(sheet,WM_COMMAND,IDOK,0);}});
    MSG event{};event.message=WM_KEYDOWN;event.wParam=VK_F9;bool handled=key(event);KillTimer(app.window,805);check(handled&&app.doc.pixelSelection->contains(166,200),"custom F9 dispatch opens and confirms expand dialog");command(Undo);
    app.doc.pixelSelection=soft;SetFocus(app.canvas);event.wParam=VK_DELETE;check(key(event)&&!app.doc.pixelSelection&&app.doc.layers.size()==1,"Delete still dismisses a feathered selection without deleting layer");command(Undo);
    command(RevealSelectionMask);check(app.active()->mask&&app.active()->mask->at(169,200)>100&&app.active()->mask->at(169,200)<140&&!app.doc.pixelSelection,"native mask from selection uses soft fringe and consumes selection");command(Undo);
    app.doc.pixelSelection=soft;app.maskTarget.clear();app.active()->image=std::make_shared<Image>(640,400);std::fill(app.active()->image->pixels.begin(),app.active()->image->pixels.end(),solid(70,140,220));sync();command(LayerViaCopy);
    check(app.doc.layers.size()==2&&app.active()->x<170&&!app.doc.pixelSelection,"native layer via copy includes feather bounds");auto saved=app.smokePath.parent_path()/L"ui-feather.comp";saveProject(app.doc,saved);auto modifyRestored=loadProject(saved);check(modifyRestored.layers.size()==2&&modifyRestored.layers.back().image->width==app.active()->image->width,"native feather copy project reopens");
    app.doc=std::move(savedDoc);app.maskTarget=savedTarget;app.tool=savedTool;app.color=savedColor;app.shortcuts=modifySavedKeys;SetKeyboardState(keyboard);app.history.clear();sync();fit();requestRender();
}
