// SelectionClipboard.swift / ProjectWorkspace.swift (MIT).
static bool clipboardBusy=false;
static bool clipboardTextFocus(){wchar_t cls[64]={};GetClassName(GetFocus(),cls,64);return _wcsicmp(cls,L"Edit")==0;}
static bool canCutClipboard(){
    if(!canCopyPixels(app.doc,maskSelected())||!app.doc.pixelSelection||multipleLayers())return false;
    if(maskSelected()&&!app.active()->maskEnabled)return false;for(const auto& row:layerEntries(app.doc))if(row.index==app.doc.active)return row.visible;return false;
}
static void refreshClipboardMenus(){
    if(!app.clipboard)return;bool textFocus=clipboardTextFocus();auto enable=[&](int id,bool yes){EnableMenuItem(editorMenu(),id,MF_BYCOMMAND|(yes?MF_ENABLED:MF_GRAYED));};
    bool busy=clipboardBusy||app.handleEdit||app.pixelMove||app.pixelMoveBusy||app.brushBefore||marquee.drag||marquee.lassoDraft||rangeEdit||crop.rect;
    bool whole=app.active()&&!app.doc.pixelSelection&&!maskSelected();bool pixels=canCopyPixels(app.doc,maskSelected());
    bool merged=!(app.doc.pixelSelection&&app.doc.pixelSelection->empty())&&std::any_of(app.doc.layers.begin(),app.doc.layers.end(),[](const Layer& l){return bool(l.image);});
    bool references=app.copied.document==app.doc.id&&std::any_of(app.copied.roots.begin(),app.copied.roots.end(),[](const std::string& id){return layerIndex(app.doc,id)>=0;});
    bool cached=app.copied.sequence&&app.copied.sequence==app.clipboard->sequence()&&(app.copied.pixels||references);
    enable(CopyClipboard,!busy&&(textFocus||pixels||whole));enable(CutClipboard,!busy&&(textFocus||canCutClipboard()));enable(CopyMergedClipboard,!busy&&!textFocus&&merged);enable(PasteClipboard,!busy&&(textFocus||cached||workspaceHasCopiedLayers()||app.clipboard->hasImage()));
}
struct ClipboardUITransaction {ClipboardUITransaction(){clipboardBusy=true;refreshClipboardMenus();}~ClipboardUITransaction(){clipboardBusy=false;refreshClipboardMenus();}};
static std::wstring clipboardLayerName(){int n=1;for(;;++n){auto name=std::wstring(tr(L"Layer "))+std::to_wstring(n);if(std::none_of(app.doc.layers.begin(),app.doc.layers.end(),[&](const Layer& l){return l.name==name;}))return name;}}
static void copyClipboardCommand(bool cut,bool merged){
    if(clipboardBusy)return;bool mask=maskSelected(),whole=!merged&&app.active()&&!app.doc.pixelSelection&&!mask;
    if(cut&&!canCutClipboard())return;if(!merged&&!whole&&!canCopyPixels(app.doc,mask))return;
    ClipboardUITransaction transaction;Document before=app.doc;auto ids=app.selection.ids;if(app.active())ids.insert(app.active()->id);
    struct Prepared{ClipboardPacket packet;ClipboardCache cache;Document cutDocument;bool changed=false;};auto result=std::make_shared<Prepared>();result->cutDocument=before;
    COLORREF background=paletteColor(app.color,app.backgroundColor,mask,app.maskPaintWhite,true);
    auto completed=runWandTask(0,0,{},{},[before,mask,cut,merged,whole,ids,background,result](const std::atomic<bool>* cancel){
        struct COMScope{HRESULT value=CoInitializeEx(nullptr,COINIT_MULTITHREADED);~COMScope(){if(SUCCEEDED(value))CoUninitialize();}} scope;
        if(FAILED(scope.value)&&scope.value!=RPC_E_CHANGED_MODE)throw std::runtime_error("Could not initialize the clipboard.");
        result->cache.pixels=renderClipboardPixels(before,mask,merged,cancel);
        if(result->cache.pixels){const auto& image=*result->cache.pixels->image;result->packet.png=encodePNG(image);selectionOperationCanceled(cancel);result->packet.dibV5=clipboardDIBV5(image);result->packet.dib=clipboardDIB(image);}
        if(whole){result->cache.document=before.id;for(const auto& id:draggedLayerRoots(before,ids))result->cache.roots.insert(id);auto token=utf8(wide(newID()));result->packet.marker.assign(token.begin(),token.end());result->packet.marker.push_back(0);}
        if(cut&&result->cache.pixels)result->changed=editSelectedPixels(result->cutDocument,mask,mask?SelectionPixelEdit::Fill:SelectionPixelEdit::Clear,solid(GetRValue(background),GetGValue(background),GetBValue(background)));
        selectionOperationCanceled(cancel);return PixelSelectionPtr{};
    });
    if(!completed||(!result->cache.pixels&&result->cache.roots.empty()))return;
    uint64_t sequence=app.clipboard->write(result->packet);if(!sequence)throw std::runtime_error("Could not write the clipboard. Original pixels were retained.");result->cache.sequence=sequence;app.copied=std::move(result->cache);
    if(cut&&result->changed){auto selection=app.selection;commit(std::move(result->cutDocument),std::move(selection));}app.notice=merged?L"Merged pixels copied":cut?L"Selection cut":L"Copied";title();refreshClipboardMenus();SetFocus(app.canvas);
}
static void pasteClipboardCommand(){
    if(clipboardBusy)return;if(pasteWorkspaceLayers())return;ClipboardUITransaction transaction;
    bool current=app.copied.sequence&&app.copied.sequence==app.clipboard->sequence();
    if(current&&app.copied.document==app.doc.id&&!app.copied.roots.empty()){
        Document next=app.doc;auto selected=pasteClipboardLayers(next,app.copied,tr(L" copy"));if(!selected.ids.empty()){app.maskTarget.clear();app.viewsMaskAlone=false;commit(std::move(next),std::move(selected));SetFocus(app.canvas);return;}}
    std::optional<ClipboardPixels> pixels;bool original=false;
    if(current&&app.copied.pixels){pixels=app.copied.pixels;original=true;}
    else {auto snapshot=std::make_shared<ClipboardSnapshot>(app.clipboard->read());auto output=std::make_shared<std::optional<Image>>();auto completed=runWandTask(0,0,{},{},[snapshot,output](const std::atomic<bool>* cancel){
        struct COMScope{HRESULT value=CoInitializeEx(nullptr,COINIT_MULTITHREADED);~COMScope(){if(SUCCEEDED(value))CoUninitialize();}} scope;if(FAILED(scope.value)&&scope.value!=RPC_E_CHANGED_MODE)throw std::runtime_error("Could not initialize the clipboard.");
        selectionOperationCanceled(cancel);*output=decodeClipboardPacket(snapshot->packet);selectionOperationCanceled(cancel);return PixelSelectionPtr{};});if(!completed)return;if(*output)pixels=ClipboardPixels{std::make_shared<Image>(std::move(**output)),0,0};}
    if(!pixels){MessageBeep(MB_OK);return;}Document next=app.doc;if(!pasteClipboardPixels(next,*pixels,original,clipboardLayerName()))return;
    app.maskTarget.clear();app.viewsMaskAlone=false;commit(std::move(next));SetFocus(app.canvas);
}
