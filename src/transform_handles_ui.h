// Translated TransformOverlay / EditorCanvas / EditorSession transform edits.
static bool transformSuppressAlt=false;
static void clearSnapLines(){app.snapLines={};app.displayedSnapLines={};InvalidateRect(app.canvas,nullptr,FALSE);}
static void refreshSnapMenus(){auto menu=editorMenu();CheckMenuItem(menu,ToggleTransformSnap,MF_BYCOMMAND|(app.snapPreference.enabled?MF_CHECKED:MF_UNCHECKED));CheckMenuItem(menu,SnapToLayers,MF_BYCOMMAND|(app.snapPreference.layers?MF_CHECKED:MF_UNCHECKED));CheckMenuItem(menu,SnapToBounds,MF_BYCOMMAND|(app.snapPreference.bounds?MF_CHECKED:MF_UNCHECKED));CheckMenuItem(menu,SnapToGuides,MF_BYCOMMAND|(app.snapPreference.guides?MF_CHECKED:MF_UNCHECKED));CheckMenuItem(menu,SnapToGrid,MF_BYCOMMAND|(app.snapPreference.grid?MF_CHECKED:MF_UNCHECKED));CheckMenuItem(menu,ShowGrid,MF_BYCOMMAND|(app.showsGrid?MF_CHECKED:MF_UNCHECKED));}
static void updateLegacyMove(double x,double y){
    if(!app.moveBefore)return;app.lastX=x;app.lastY=y;if(!app.dragChanged&&std::hypot(x-app.downX,y-app.downY)<.5)return;
    TransformDrag drag{app.dragBox,{app.downX,app.downY},TransformMode::Move,0};Layer draft=app.dragBox;static_cast<Placement&>(draft)=drag.updated({x,y},false,(GetKeyState(VK_SHIFT)&0x8000)!=0);
    app.snapLines={};if(app.snapPreference.enabled&&!(GetKeyState(VK_CONTROL)&0x8000)&&!samePlacement(draft,app.dragBox)){
        auto moving=selectionTransformMembers(*app.moveBefore,app.selection.ids.empty()?std::set<std::string>{app.active()->id}:app.selection.ids);
        if(moving.empty())moving.push_back(app.moveBefore->active);
        static_cast<Placement&>(draft)=snappedTransformMove(draft,transformSnapTargets(*app.moveBefore,moving,app.snapPreference,app.showsGuides,app.showsGrid,app.layoutGrid),10*app.dpi/std::max(app.zoom,.0001),app.snapLines);
    }
    Document next=*app.moveBefore;applyPlacement(next,app.dragBox,draft);bool changed=!samePlacement(draft,app.dragBox);next.revision=changed?(app.dragChanged?app.doc.revision:app.nextRevision++):app.moveBefore->revision;app.doc=std::move(next);app.dragChanged=changed;requestRender(true);title();
}
static bool transformOverlayVisible(){return app.tool==MoveTool&&(app.handleEdit||app.showsTransformControls)&&canHandleTransform(app.doc,maskSelected(),app.selection.ids);}
static Placement shownHandlePlacement(){
    if(app.handleEdit){if(app.displayedTransformToken==app.handleEdit->token&&app.displayedTransform)return *app.displayedTransform;return app.handleEdit->original;}
    return handleTarget(app.doc,maskSelected(),app.selection.ids)->placement;
}
static TransformGeometry handleGeometry(const Placement& p){double ox,oy;canvasOrigin(ox,oy);return {p,app.zoom,ox,oy,app.dpi};}
static TransformGeometry shownHandleGeometry(){double ox,oy;canvasOrigin(ox,oy);if(app.handleEdit&&app.handleEdit->corners){auto q=app.displayedTransformToken==app.handleEdit->token&&app.displayedCorners?*app.displayedCorners:distort::corners(shownHandlePlacement());return TransformGeometry(q,app.zoom,ox,oy);}return handleGeometry(shownHandlePlacement());}
static void refreshAutoSelectControl(){
    if(!ctl(ToggleAutoSelect))return;bool effective=app.transformAutoSelect!=bool(GetKeyState(VK_CONTROL)&0x8000);
    ShowWindow(ctl(ToggleAutoSelect),app.tool==MoveTool?SW_SHOW:SW_HIDE);set(ToggleAutoSelect,std::wstring(effective?L"✓ ":L"□ ")+tr(L"Auto Select"));
    CheckMenuItem(editorMenu(),ToggleAutoSelect,MF_BYCOMMAND|(app.transformAutoSelect?MF_CHECKED:MF_UNCHECKED));
}
static void refreshHandleControls(){
    refreshAutoSelectControl();
    refreshSnapMenus();
    refreshGuideMenus();
    bool move=app.tool==MoveTool;
    ShowWindow(ctl(TransformRatio),move?SW_SHOW:SW_HIDE);ShowWindow(ctl(TransformCancel),move&&app.handleEdit?SW_SHOW:SW_HIDE);
    set(TransformRatio,std::wstring(app.locksTransformRatio?L"✓ ":L"□ ")+tr(L"Ratio"));EnableWindow(ctl(TransformRatio),canHandleTransform(app.doc,maskSelected(),app.selection.ids)&&!(app.handleEdit&&app.handleEdit->corners));
    if(app.handleEdit){for(int id:{Name,BlendSelect,Opacity})EnableWindow(ctl(id),FALSE);}
    refreshInspector();
    CheckMenuItem(editorMenu(),ShowTransformControls,MF_BYCOMMAND|(app.showsTransformControls?MF_CHECKED:MF_UNCHECKED));
    refreshTransformPermissions();
}
static void finishHandleEdit(bool cancel){
    if(!app.handleEdit)return;
    clearSnapLines();
    std::optional<Document> prepared;
    if(!cancel&&app.doc.id==app.handleEdit->before.id&&app.doc.revision==app.handleEdit->before.revision&&(app.handleEdit->duplicateBefore||!sameTransform(app.handleEdit->original,app.handleEdit->draft)))prepared=app.handleEdit->preview();
    auto edit=std::move(*app.handleEdit);app.handleEdit.reset();
    if(GetCapture()==app.canvas)ReleaseCapture();
    if(app.doc.id!=edit.before.id||app.doc.revision!=edit.before.revision){app.duplicateHandleUI.reset();app.floatingHandleUI.reset();sync();requestRender();return;}
    if(edit.corners&&!edit.floating){
        if(cancel||!edit.distorted()){app.notice=cancel?L"Transform canceled":L"Ready";sync();requestRender();return;}
        sync();requestRender();try{auto result=runQuietTask<Document>([&](const std::atomic<bool>* canceled){return edit.raster(0,canceled);});if(result){auto selected=app.selection;app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();commit(std::move(*result),std::move(selected));app.notice=L"Distortion applied";title();}else{app.notice=L"Transform canceled";sync();requestRender();}}catch(...){sync();requestRender();throw;}return;
    }
    if(edit.floating){
        app.doc=edit.floating->original;
        if(app.floatingHandleUI){app.selection=app.floatingHandleUI->selection;app.maskTarget=app.floatingHandleUI->maskTarget;app.viewsMaskAlone=app.floatingHandleUI->viewsMaskAlone;app.collapsedGroups=app.floatingHandleUI->collapsed;}
        app.floatingHandleUI.reset();
        if(cancel||(!edit.corners&&samePlacement(edit.original,edit.draft))||(edit.corners&&!edit.distorted())){app.notice=cancel?L"Transform canceled":L"Ready";sync();requestRender();return;}
        // The quiet worker pumps native paint/tooltip messages. Publish the
        // restored source row map before it can draw after the temporary row
        // has been removed from app.doc, not only after the merge completes.
        sync();
        try{
            auto next=runQuietTask<Document>([&](const std::atomic<bool>* canceled){return edit.corners?mergedFloatingDistort(*edit.floating,edit.draft,*edit.corners,canceled):mergedFloatingTransform(*edit.floating,edit.draft,true,canceled);});
            if(next){auto selected=app.selection;app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();commit(std::move(*next),std::move(selected));app.notice=L"Selection pixels transformed";title();}
            else{app.notice=L"Transform canceled";sync();requestRender();}
        }catch(...){sync();requestRender();throw;}
        return;
    }
    if(edit.duplicateBefore){
        app.doc=std::move(*edit.duplicateBefore);
        if(cancel&&app.duplicateHandleUI){app.selection=app.duplicateHandleUI->selection;app.maskTarget=app.duplicateHandleUI->maskTarget;app.viewsMaskAlone=app.duplicateHandleUI->viewsMaskAlone;app.collapsedGroups=app.duplicateHandleUI->collapsed;}
        app.duplicateHandleUI.reset();
        if(cancel){app.notice=L"Duplicate drag canceled";sync();requestRender();return;}
        app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();commit(std::move(*prepared),std::move(*edit.duplicateSelection));app.notice=L"Layers duplicated and moved";title();return;
    }
    if(cancel||sameTransform(edit.original,edit.draft)){app.notice=cancel?L"Transform canceled":L"Ready";sync();requestRender();return;}
    auto selected=app.selection;app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();commit(std::move(*prepared),std::move(selected));app.notice=edit.kind==HandleTargetKind::Mask?L"Mask transformed":edit.kind==HandleTargetKind::Group?L"Layers transformed":L"Layer transformed";title();
}
static bool beginHandleEdit(bool persistent,bool fromFields=false){
    if(app.handleEdit)return true;
    if(app.brushBefore||app.moveBefore||app.pixelMove||app.pixelMoveBusy||marquee.drag||marquee.lassoDraft||crop.rect||rangeEdit)return false;
    if(!canHandleTransform(app.doc,maskSelected(),app.selection.ids)){app.notice=L"Select visible image layers or a supported layer mask to transform.";title();return false;}
    app.handleEdit.emplace(app.doc,persistent,++app.transformToken,maskSelected(),app.selection.ids);app.tool=MoveTool;app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();
    app.handleEdit->fromFields=fromFields;if(fromFields)refreshHandleControls();else sync();requestRender();if(!fromFields)SetFocus(app.canvas);app.notice=app.handleEdit->kind==HandleTargetKind::Mask?L"Transform mask: Enter applies; Esc cancels.":app.handleEdit->kind==HandleTargetKind::Group?L"Transform layers: Enter applies; Esc cancels.":L"Transform: drag handles; Enter applies; Esc cancels.";title();return true;
}
static void beginPersistentTransform(){
    if(app.handleEdit)return;
    if(app.doc.pixelSelection&&!maskSelected()&&!multipleLayers()&&app.active()&&!app.active()->isGroup&&!app.active()->adjustment){
        if(!canFloatSelection(app.doc)){app.notice=L"Select visible image pixels with a nonempty selection.";title();return;}
        if(app.brushBefore||app.moveBefore||app.pixelMove||app.pixelMoveBusy||marquee.drag||marquee.lassoDraft||crop.rect||rangeEdit)return;
        const auto original=app.doc;auto prepared=runQuietTask<std::shared_ptr<const FloatingTransform>>([&](const std::atomic<bool>* canceled){return beginFloatingTransform(original,tr(L"Floating Selection"),canceled);});
        if(!prepared||!*prepared)return;auto floating=*prepared;
        LayerHandleEdit edit(floating->working,true,++app.transformToken);edit.floating=floating;
        app.floatingHandleUI=DuplicateHandleUI{app.selection,app.maskTarget,app.viewsMaskAlone,app.collapsedGroups};
        app.doc=floating->working;app.selection.ids={floating->temporaryID};app.selection.primary=floating->temporaryID;app.maskTarget.clear();app.viewsMaskAlone=false;app.effectSelection.reset();
        app.handleEdit=std::move(edit);app.tool=MoveTool;app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();sync();requestRender();SetFocus(app.canvas);app.notice=L"Transform selection pixels: Enter applies; Esc restores the original.";title();return;
    }
    beginHandleEdit(true);
}
static void updateHandleDrag(TransformPoint point){
    if(!app.handleEdit||!app.handleEdit->drag)return;
    if(app.handleEdit->pendingDuplicate&&(point.x!=app.handleEdit->drag->start.x||point.y!=app.handleEdit->drag->start.y)){
        auto start=app.handleEdit->drag->start;
        // A prior persistent draft is a separate edit, as in EditorSession.
        // A mere Alt-click never reaches this branch or creates any copy.
        finishHandleEdit(!app.handleEdit->persistent);normalizeSelection(app.doc,app.selection);
        auto duplicate=duplicateHandleEdit(app.doc,++app.transformToken,app.selection.ids,tr(L" copy"));
        app.duplicateHandleUI=DuplicateHandleUI{app.selection,app.maskTarget,app.viewsMaskAlone,app.collapsedGroups};
        for(const auto& entry:duplicate.duplicateIDs)if(app.collapsedGroups.count(entry.first))app.collapsedGroups.insert(entry.second);
        app.doc=duplicate.before;app.selection=*duplicate.duplicateSelection;app.maskTarget.clear();app.viewsMaskAlone=false;
        app.handleEdit=std::move(duplicate);app.handleEdit->drag=TransformDrag{app.handleEdit->original,start,TransformMode::Move,0};
        sync();SetFocus(app.canvas);SetCapture(app.canvas);app.notice=L"Duplicate layers: drag; Shift constrains; Esc cancels.";title();requestRender();
    }
    auto& edit=*app.handleEdit;edit.pointer=point;auto oldLines=app.snapLines;app.snapLines={};
    if(edit.corners&&edit.dragCorners){auto q=distort::moved(*edit.dragCorners,edit.drag->handle,edit.drag->mode==TransformMode::Move,edit.drag->start,point,(GetKeyState(VK_SHIFT)&0x8000)!=0);if(!distort::usable(q)||q==*edit.corners)return;auto candidate=edit;candidate.corners=q;try{candidate.validateCorners();}catch(const std::exception&){app.notice=L"Distortion exceeds the image budget.";title();return;}edit.corners=q;edit.changedByPointer=true;refreshHandleControls();requestRender(true);return;}
    bool shift=(GetKeyState(VK_SHIFT)&0x8000)!=0,alt=(GetKeyState(VK_MENU)&0x8000)!=0;
    bool snap=app.snapPreference.enabled&&!(GetKeyState(VK_CONTROL)&0x8000)&&(point.x!=edit.drag->start.x||point.y!=edit.drag->start.y);
    auto targets=snap?transformSnapTargets(edit.before,edit.members,app.snapPreference,app.showsGuides,app.showsGrid,app.layoutGrid):SnapTargets{};
    auto target=snap?snappedTransformResize(point,*edit.drag,app.locksTransformRatio,shift,alt,targets,10*app.dpi/std::max(app.zoom,.0001),app.snapLines):point;
    auto next=edit.drag->updated(target,app.locksTransformRatio,shift,alt);
    // EditorCanvas rounds the pointer preview, not just the final commit. Keep
    // an exact no-op for clicking or returning to a fractional original pose.
    if(!samePlacement(next,edit.drag->original))next=roundedHandlePlacement(next);
    if(snap&&edit.drag->mode==TransformMode::Move&&!samePlacement(next,edit.drag->original))next=snappedTransformMove(next,targets,10*app.dpi/std::max(app.zoom,.0001),app.snapLines);
    if(sameTransform(next,edit.draft)){if(!(oldLines==app.snapLines))requestRender(true);return;}auto candidate=edit;candidate.draft=next;candidate.preview();edit.draft=next;edit.changedByPointer=true;refreshHandleControls();requestRender(true);
}
static bool beginHandleDrag(POINT pointer){
    if(app.tool!=MoveTool)return false;bool option=(GetKeyState(VK_MENU)&0x8000)!=0,control=(GetKeyState(VK_CONTROL)&0x8000)!=0,shift=(GetKeyState(VK_SHIFT)&0x8000)!=0;
    double x,y;documentPoint(pointer.x,pointer.y,x,y);
    auto hit=transformOverlayVisible()?shownHandleGeometry().hit({double(pointer.x),double(pointer.y)},10*app.dpi):std::optional<std::pair<TransformMode,int>>{};
    if(!hit&&!app.handleEdit&&beginGuideAt(pointer))return true;
    bool picked=false;
    if(!hit&&!(app.handleEdit&&app.handleEdit->floating)){auto press=movePressTarget(app.doc,app.selection.ids,{x,y},app.transformAutoSelect,control,shift,maskSelected(),app.handleEdit?std::optional<Placement>(app.handleEdit->draft):std::nullopt);
        if(!press){app.notice=L"No visible transform target.";title();return true;}
        if(press->picked){cancelBlend();int previous=app.doc.active;bool solo=maskAloneIndex()>=0;selectMoveTarget(app.doc,app.selection,press->index,control&&shift);picked=true;
            if(previous!=app.doc.active||app.selection.ids.size()>1){app.maskTarget.clear();app.viewsMaskAlone=false;if(solo)requestRender();}sync();SetFocus(app.canvas);}}
    auto target=handleTarget(app.doc,maskSelected(),app.selection.ids);if(!target)return true;
    // The upstream active-layer Move press works even on empty canvas.
    bool duplicateBody=option&&!hit;
    if(!hit&&!app.handleEdit&&!duplicateBody&&!picked&&!app.transformAutoSelect&&!control)return false;
    if(!app.handleEdit&&!beginHandleEdit(false))return true;
    clearSnapLines();
    if(GetKeyState(VK_MENU)&0x8000)transformSuppressAlt=true;
    auto& edit=*app.handleEdit;
    if(hit&&hit->first==TransformMode::Resize&&control){try{edit.beginDistort();edit.validateCorners();}catch(const std::exception& e){edit.corners.reset();app.notice=wide(e.what());title();return true;}}
    edit.dragCorners=edit.corners;if(edit.corners){edit.persistent=true;edit.fromFields=false;refreshHandleControls();app.notice=L"Distort: drag corners or edges; Shift constrains; Enter applies; Esc cancels.";title();}
    edit.pendingDuplicate=duplicateBody;edit.drag=TransformDrag{edit.draft,{x,y},hit?hit->first:TransformMode::Move,hit?hit->second:0};edit.pointer={x,y};SetFocus(app.canvas);SetCapture(app.canvas);handleCursor(pointer);return true;
}
static void finishHandleDrag(POINT pointer){
    if(!app.handleEdit||!app.handleEdit->drag)return;double x,y;documentPoint(pointer.x,pointer.y,x,y);updateHandleDrag({x,y});auto& edit=*app.handleEdit;
    // updateHandleDrag already rounded before snapping; do not round away a
    // canvas half-pixel center alignment at release, or round an exact click.
    clearSnapLines();
    edit.drag.reset();edit.dragCorners.reset();if(GetCapture()==app.canvas)ReleaseCapture();
    if(!edit.persistent)finishHandleEdit();else {refreshHandleControls();requestRender();}
    trackBrushPointer(pointer);if(!app.brushHover)SetCursor(LoadCursor(nullptr,IDC_ARROW));
}
static void applyHandleFields(){
    if(!app.handleEdit)return;if(app.handleEdit->corners){finishHandleEdit();SetFocus(app.canvas);return;}auto p=app.handleEdit->draft;auto typed=[&](int id,double old){return text(ctl(id))==number(old)?old:value(id);};
    p.x=typed(PosX,p.x);p.y=typed(PosY,p.y);p.width=typed(SizeW,p.width);p.height=typed(SizeH,p.height);p.rotation=typed(Angle,p.rotation);
    validatePlacement(p);if(!validHandlePlacement(p))throw std::runtime_error("Transform dimensions must be between 1 and 300000 pixels.");auto candidate=*app.handleEdit;candidate.draft=p;candidate.preview();app.handleEdit->draft=p;finishHandleEdit();SetFocus(app.canvas);
}
static bool handleTransformKey(MSG& msg){
    bool down=msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN,up=msg.message==WM_KEYUP||msg.message==WM_SYSKEYUP;if(!down&&!up)return false;
    if(up&&msg.wParam==VK_MENU&&transformSuppressAlt){transformSuppressAlt=false;if(app.handleEdit&&app.handleEdit->drag)updateHandleDrag(app.handleEdit->pointer);refreshBrushPointer();return true;}
    if(!app.handleEdit)return false;
    if(msg.wParam==VK_MENU||msg.wParam==VK_SHIFT||msg.wParam==VK_CONTROL){if(app.handleEdit->drag)updateHandleDrag(app.handleEdit->pointer);if(msg.wParam==VK_MENU){transformSuppressAlt=true;return true;}return false;}
    if(!down)return false;
    if(msg.wParam==VK_ESCAPE){finishHandleEdit(true);SetFocus(app.canvas);return true;}
    if(msg.wParam==VK_RETURN){applyHandleFields();return true;}
    wchar_t cls[64]={};GetClassName(GetFocus(),cls,64);if(_wcsicmp(cls,L"Edit")==0)return false;
    if(msg.wParam>=VK_LEFT&&msg.wParam<=VK_DOWN&&(GetFocus()==app.canvas||GetFocus()==app.window)){
        double step=(GetKeyState(VK_SHIFT)&0x8000)?10:1;if(app.handleEdit->corners){auto q=*app.handleEdit->corners;for(auto& point:q){if(msg.wParam==VK_LEFT)point.x-=step;if(msg.wParam==VK_RIGHT)point.x+=step;if(msg.wParam==VK_UP)point.y-=step;if(msg.wParam==VK_DOWN)point.y+=step;}auto candidate=*app.handleEdit;candidate.corners=q;try{candidate.validateCorners();app.handleEdit->corners=q;requestRender(true);}catch(const std::exception&){}return true;}auto p=app.handleEdit->draft;
        if(msg.wParam==VK_LEFT)p.x-=step;if(msg.wParam==VK_RIGHT)p.x+=step;if(msg.wParam==VK_UP)p.y-=step;if(msg.wParam==VK_DOWN)p.y+=step;
        if(validHandlePlacement(p)){auto candidate=*app.handleEdit;candidate.draft=p;candidate.preview();app.handleEdit->draft=p;refreshHandleControls();requestRender(true);}return true;
    }
    return false;
}
static bool handleCursor(POINT point){
    if(app.panning||app.dragging&&!app.handleEdit)return false;
    if(app.tool!=MoveTool)return false;auto hit=transformOverlayVisible()?shownHandleGeometry().hit({double(point.x),double(point.y)},10*app.dpi):std::optional<std::pair<TransformMode,int>>{};
    if(app.handleEdit&&app.handleEdit->drag){auto& drag=*app.handleEdit->drag;hit=std::pair<TransformMode,int>{drag.mode,drag.handle};}
    if(app.handleEdit&&app.handleEdit->drag&&app.handleEdit->drag->mode==TransformMode::Move&&(app.handleEdit->pendingDuplicate||app.handleEdit->duplicateBefore)){SetCursor(LoadCursor(nullptr,IDC_CROSS));return true;}
    if(!hit){if(guideCursor(point))return true;double x,y;documentPoint(point.x,point.y,x,y);auto press=movePressTarget(app.doc,app.selection.ids,{x,y},app.transformAutoSelect,(GetKeyState(VK_CONTROL)&0x8000)!=0,(GetKeyState(VK_SHIFT)&0x8000)!=0,maskSelected(),app.handleEdit?std::optional<Placement>(app.handleEdit->draft):std::nullopt);if(!press)return false;SetCursor(LoadCursor(nullptr,(GetKeyState(VK_MENU)&0x8000)?IDC_CROSS:IDC_SIZEALL));return true;}
    if(hit->first==TransformMode::Resize&&(app.handleEdit&&app.handleEdit->corners||GetKeyState(VK_CONTROL)&0x8000))SetCursor(LoadCursor(nullptr,IDC_CROSS));
    else if(hit->first==TransformMode::Rotate)SetCursor(rotationCursor(app.dpi));
    else if(hit->first==TransformMode::Move)SetCursor(LoadCursor(nullptr,IDC_SIZEALL));
    else {auto p=shownHandlePlacement();constexpr double offsets[]={45,90,135,0,45,90,135,0};int direction=(int(std::round((p.rotation+offsets[hit->second])/45))%4+4)%4;const wchar_t* cursors[]={IDC_SIZEWE,IDC_SIZENWSE,IDC_SIZENS,IDC_SIZENESW};SetCursor(LoadCursor(nullptr,cursors[direction]));}
    return true;
}
static void drawSnapLines(ID2D1RenderTarget* target,ID2D1SolidColorBrush* brush){
    bool selection=bool(marquee.drag);if(!app.snapPreference.enabled||!app.shapeDraft&&!selection&&(app.tool!=MoveTool||!(app.moveBefore||app.handleEdit&&app.handleEdit->drag)))return;
    double ox,oy;canvasOrigin(ox,oy);brush->SetColor(D2D1::ColorF(0x65adff));
    auto& lines=selection?marquee.snapLines:app.displayedSnapLines;
    if(lines.x)target->DrawLine(D2D1::Point2F(float(ox+*lines.x*app.zoom),float(oy)),D2D1::Point2F(float(ox+*lines.x*app.zoom),float(oy+app.doc.height*app.zoom)),brush,app.dpi);
    if(lines.y)target->DrawLine(D2D1::Point2F(float(ox),float(oy+*lines.y*app.zoom)),D2D1::Point2F(float(ox+app.doc.width*app.zoom),float(oy+*lines.y*app.zoom)),brush,app.dpi);
}
static void drawTransformHandles(ID2D1RenderTarget* target,ID2D1SolidColorBrush* brush){
    if(!transformOverlayVisible())return;auto geometry=shownHandleGeometry();auto point=[](TransformPoint p){return D2D1::Point2F(float(p.x),float(p.y));};
    brush->SetColor(D2D1::ColorF(0x65adff));
    for(int i=0;i<8;i+=2)target->DrawLine(point(geometry.handles[i]),point(geometry.handles[(i+2)%8]),brush,app.dpi);
    if(geometry.showsRotation)target->DrawLine(point(geometry.handles[1]),point(geometry.rotation),brush,app.dpi);
    float radius=float(3.5*app.dpi);
    for(auto p:geometry.handles){auto box=D2D1::RectF(float(p.x)-radius,float(p.y)-radius,float(p.x)+radius,float(p.y)+radius);brush->SetColor(D2D1::ColorF(0x282828));target->FillRectangle(box,brush);brush->SetColor(D2D1::ColorF(0x65adff));target->DrawRectangle(box,brush,app.dpi);}
    if(geometry.showsRotation)target->FillEllipse(D2D1::Ellipse(point(geometry.rotation),radius,radius),brush);
}
