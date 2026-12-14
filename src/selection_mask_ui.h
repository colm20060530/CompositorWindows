// MaskTracing.swift, LayerMask.swift, NativeLayerList.swift (MIT).
static void loadSourceSelection(int index,bool mask,PixelSelectionMode mode=PixelSelectionMode::Replace){
    cancelBlend();finishVisibility();finishOpacity();finishDrag();cancelMarquee();if(selectingColors())return;
    auto before=app.doc;bool antialiased=marquee.antialiased;
    auto result=runQuietSelectionTask([before,index,mask,antialiased](const std::atomic<bool>* cancel){return tracedLayerSelection(before,index,mask,antialiased,cancel);});
    if(!result)return;if(!*result){MessageBeep(MB_OK);app.notice=L"No matching source pixels; selection unchanged.";title();return;}
    commitPixelSelection(combinePixelSelection(before.pixelSelection,*result,mode));app.notice=L"Selection loaded";title();SetFocus(app.canvas);
}
static void copySelectionLayer(){
    if(multipleLayers()||!app.active()||!app.doc.pixelSelection)return;
    struct Result{Document document;bool changed=false;};auto next=std::make_shared<Result>();next->document=app.doc;bool mask=maskSelected();
    int number=1;std::wstring name;for(;;++number){name=std::wstring(tr(L"Layer "))+std::to_wstring(number);bool used=false;for(const auto& layer:app.doc.layers)used|=layer.name==name;if(!used)break;}
    auto result=runQuietSelectionTask([next,mask,name](const std::atomic<bool>* cancel){next->changed=layerViaSelectionCopy(next->document,mask,name,cancel);return PixelSelectionPtr{};});
    if(!result||!next->changed)return;app.maskTarget.clear();app.viewsMaskAlone=false;
    app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();commit(std::move(next->document));SetFocus(app.canvas);
}
static void selectionMaskCommand(bool revealing){
    if(multipleLayers()||!app.active()||app.active()->mask)return;
    struct Result {Document document;bool changed=false;};auto next=std::make_shared<Result>();next->document=app.doc;
    auto result=runQuietSelectionTask([next,revealing](const std::atomic<bool>* cancel){next->changed=addSelectionMask(next->document,revealing,cancel);return PixelSelectionPtr{};});
    if(!result||!next->changed)return;app.maskTarget=next->document.layers[next->document.active].id;
    app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();commit(std::move(next->document));SetFocus(app.canvas);
}
