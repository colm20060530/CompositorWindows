// Windows interaction requested by the user: dismiss selection, preserve pixels.
{
    resetSelection();auto outline=marqueeSelection({80,40,400,240},MarqueeShape::Rectangle,false,640,400);
    auto repeatedDelete=[&]{MSG event{};event.message=WM_KEYDOWN;event.wParam=VK_DELETE;event.lParam=LPARAM(1)<<30;return key(event);};
    for(int tool:{MoveTool,BrushTool,EraseTool,EyedropperTool,CropTool,MarqueeTool,LassoTool,WandTool}){
        command(tool);
        for(HWND focus:{app.canvas,app.list}){
            commitPixelSelection(outline);SetFocus(focus);auto imageBefore=app.active()->image;auto serialBefore=app.renderSerial;
            check(pixelKey(VK_DELETE)&&!app.doc.pixelSelection&&app.doc.layers.size()==1&&app.active()->image==imageBefore&&app.renderSerial==serialBefore,
                "Delete dismisses selection after tool switch on canvas/list without pixel edits or composite");
            check(repeatedDelete()&&app.doc.layers.size()==1&&!app.doc.pixelSelection,"holding Delete after dismiss cannot fall through to layer deletion");
            command(Undo);check(app.doc.pixelSelection==outline&&app.active()->image==imageBefore,"undo dismissal restores outline only");
            command(Redo);check(!app.doc.pixelSelection&&app.active()->image==imageBefore,"redo dismissal preserves source image");
        }
    }
    command(MoveTool);SetFocus(app.canvas);check(pixelKey(VK_DELETE)&&app.doc.layers.empty(),"a new Delete press without selection still deletes layer");
    command(Undo);commitPixelSelection(outline);SetFocus(ctl(Name));set(Name,L"ABCDE");SendMessage(ctl(Name),EM_SETSEL,1,3);
    MSG nativeDelete{};nativeDelete.hwnd=ctl(Name);nativeDelete.message=WM_KEYDOWN;nativeDelete.wParam=VK_DELETE;
    check(!key(nativeDelete)&&app.doc.pixelSelection==outline,"Delete in text input does not dismiss selection");DispatchMessage(&nativeDelete);
    wchar_t edited[64]={};GetWindowText(ctl(Name),edited,64);check(std::wstring(edited)==L"ADE"&&app.doc.layers.size()==1,"native Delete removes selected text only");sync();
    SetFocus(app.canvas);check(pixelKey('D',1)&&!app.doc.pixelSelection,"Ctrl+D still dismisses selection");
    commitPixelSelection(outline);SetFocus(ctl(DeleteLayer));check(pixelKey(VK_DELETE)&&!app.doc.pixelSelection&&app.doc.layers.size()==1,"Delete from editor button focus dismisses outline first");
    commitPixelSelection(outline);SetFocus(ctl(Opacity));auto layerOpacity=app.active()->opacity;
    check(pixelKey(VK_DELETE)&&!app.doc.pixelSelection&&app.active()->opacity==layerOpacity,"Delete after adjusting opacity dismisses selection without changing opacity");
    commitPixelSelection(outline);SetFocus(app.canvas);check(pixelKey(VK_ESCAPE)&&!app.doc.pixelSelection,"idle canvas Escape dismisses completed selection");
    auto empty=combinePixelSelection(outline,outline,PixelSelectionMode::Subtract);commitPixelSelection(empty);
    check(pixelKey(VK_DELETE)&&!app.doc.pixelSelection&&app.doc.layers.size()==1,"Delete also dismisses explicit empty selection");
    command(AddRevealMask);command(SelectMask);auto maskBefore=app.active()->mask;auto maskImage=app.active()->image;
    commitPixelSelection(outline);check(pixelKey(VK_DELETE)&&!app.doc.pixelSelection&&app.active()->mask==maskBefore&&app.active()->image==maskImage,"Delete on mask target preserves mask and image");
    check(repeatedDelete()&&app.active()->mask==maskBefore,"held Delete cannot delete mask after dismissing selection");
    check(pixelKey(VK_DELETE)&&!app.active()->mask&&app.active()->image==maskImage,"new Delete press without selection keeps explicit mask-target behavior");command(Undo);
    auto overrides=app.shortcuts;app.shortcuts["delete"]={VK_F8,0};app.shortcuts["deselect"]={VK_F9,0};commitPixelSelection(outline);title();
    wchar_t hint[2048]={};GetWindowText(ctl(Status),hint,2048);
    check(std::wstring(hint).find(L"F9 / F8")!=std::wstring::npos&&std::wstring(hint).find(L"Ctrl+D")==std::wstring::npos,"status hint follows custom bindings instead of hard-coded keys");
    check(!pixelKey(VK_DELETE)&&app.doc.pixelSelection==outline,"unassigned Delete respects custom shortcuts");
    check(pixelKey(VK_F8)&&!app.doc.pixelSelection&&app.active()->mask==maskBefore,"custom delete command dismisses selection consistently");
    commitPixelSelection(outline);check(pixelKey(VK_F9)&&!app.doc.pixelSelection,"custom deselect shortcut still works");
    app.shortcuts=overrides;refreshShortcutMenus(editorMenu());resetSelection();command(BrushTool);commitPixelSelection(outline);
    selectionMouse(WM_LBUTTONDOWN,100,100);check(pixelKey(VK_DELETE)&&app.doc.pixelSelection==outline&&app.brushBefore,"Delete cannot dismiss clipping while a brush stroke is in progress");
    check(pixelKey(VK_ESCAPE)&&!app.brushBefore&&app.doc.pixelSelection==outline,"Escape cancels brush stroke before dismissing selection");
    check(pixelKey(VK_ESCAPE)&&!app.doc.pixelSelection,"next Escape dismisses remaining outline after stroke cancellation");
    command(MarqueeTool);commitPixelSelection(outline);selectionMouse(WM_LBUTTONDOWN,20,20);selectionMouse(WM_MOUSEMOVE,60,60);
    check(pixelKey(VK_DELETE)&&marquee.drag&&app.doc.pixelSelection==outline,"Delete during marquee drag preserves pending and committed selections");
    pixelKey(VK_ESCAPE);command(BrushTool);title();UpdateWindow(app.window);UpdateWindow(app.canvas);
    GetWindowText(ctl(Status),hint,2048);check(std::wstring(hint).find(L"Ctrl+D / Delete")!=std::wstring::npos,"default cancel hint remains visible after switching to brush");
    check(waitForDisplay()&&app.display->at(20,300).a==255,"selection cancel screenshot waits for restored source pixels");UpdateWindow(app.canvas);
    smokeCapture(app.smokePath.wstring()+L".selection-dismiss.png",app.window,true);
    pixelKey(VK_DELETE);selectionMouse(WM_LBUTTONDOWN,20,300);selectionMouse(WM_LBUTTONUP,20,300);finishDrag();
    check(app.active()->image->at(20,300).r==240&&!app.doc.pixelSelection,"dismissing selection lets the next brush stroke paint outside the old outline");
}
