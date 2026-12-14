#include "marquee_autoscroll.h"
// UI/LassoControls.swift, Selection.swift, EditorCanvas.swift (upstream MIT).
struct MarqueeUI {
    MarqueeShape shape=MarqueeShape::Rectangle;PixelSelectionMode mode=PixelSelectionMode::Replace;bool antialiased=true;
    LassoKind lassoKind=LassoKind::Freehand;std::optional<LassoDraft> lassoDraft;PixelSelectionPtr lassoOrigin;bool lassoPressed=false;int labelsTool=0;uint64_t draftSerial=0,pathSerial=~uint64_t(0);ComPtr<ID2D1PathGeometry> draftPath;
    struct Drag {double x,y;POINT pointer{};PixelSelectionMode mode;bool squareArmed=true,moving=false;SelectionBox box;PixelSelectionPtr origin,preview;bool moved=false;};
    std::optional<Drag> drag;SnapLines snapLines;std::string document;std::optional<Language> labelsLanguage;
    bool autoscroll=false;std::chrono::steady_clock::time_point scrollTime;
    std::vector<std::vector<OutlinePoint>> outlinePaths;std::optional<DistortQuad> warpedCorners;Placement warpedDraft;uint64_t warpedToken=0;ComPtr<ID2D1PathGeometry> warpedOutline;
    std::shared_ptr<const SelectionMask> outlineMask;ComPtr<ID2D1PathGeometry> outline;ComPtr<ID2D1StrokeStyle> dash;int phase=-1;
} marquee;
static bool pixelSelectionTool(){return app.tool==MarqueeTool||app.tool==LassoTool||app.tool==WandTool;}
static constexpr UINT_PTR MarqueeScrollTimer=99;
static void stopMarqueeAutoscroll(){KillTimer(app.canvas,MarqueeScrollTimer);marquee.autoscroll=false;}
static void cancelMarquee(){stopMarqueeAutoscroll();marquee.drag.reset();marquee.snapLines={};marquee.lassoDraft.reset();marquee.lassoOrigin.reset();marquee.lassoPressed=false;++marquee.draftSerial;if(GetCapture()==app.canvas)ReleaseCapture();InvalidateRect(app.canvas,nullptr,FALSE);}
static void refreshMarquee(){
    if(marquee.document!=app.doc.id){cancelMarquee();marquee.document=app.doc.id;marquee.shape=MarqueeShape::Rectangle;marquee.lassoKind=LassoKind::Freehand;marquee.mode=PixelSelectionMode::Replace;}
    // Use the child's visibility flag, independent of the hidden startup parent.
    bool active=pixelSelectionTool(),lasso=app.tool==LassoTool,wandTool=app.tool==WandTool;auto show=[&](int id,bool shown){if(bool(GetWindowLongPtr(ctl(id),GWL_STYLE)&WS_VISIBLE)!=shown)ShowWindow(ctl(id),shown?SW_SHOW:SW_HIDE);};
    show(MarqueeShapeSelect,active&&!wandTool);show(MarqueeInfo,active&&!wandTool);show(MarqueeModeSelect,active);show(PixelDeselect,active);show(MarqueeAntialias,active&&(lasso||wandTool||marquee.shape==MarqueeShape::Ellipse));
    if(!marquee.labelsLanguage||*marquee.labelsLanguage!=language()||marquee.labelsTool!=app.tool){marquee.labelsLanguage=language();marquee.labelsTool=app.tool;
        SendMessage(ctl(MarqueeShapeSelect),CB_RESETCONTENT,0,0);for(auto s:lasso?std::initializer_list<const wchar_t*>{L"Freehand",L"Polygonal"}:std::initializer_list<const wchar_t*>{L"Rectangle",L"Ellipse"})SendMessage(ctl(MarqueeShapeSelect),CB_ADDSTRING,0,LPARAM(tr(s)));
        SendMessage(ctl(MarqueeModeSelect),CB_RESETCONTENT,0,0);for(auto s:{L"New selection",L"Add to selection",L"Subtract from selection"})SendMessage(ctl(MarqueeModeSelect),CB_ADDSTRING,0,LPARAM(tr(s)));}
    auto heldMode=(GetFocus()==app.canvas&&(GetKeyState(VK_MENU)&0x8000))?PixelSelectionMode::Subtract:(GetFocus()==app.canvas&&(GetKeyState(VK_SHIFT)&0x8000))?PixelSelectionMode::Add:marquee.mode;
    auto shownMode=marquee.drag?marquee.drag->mode:marquee.lassoDraft?marquee.lassoDraft->mode:heldMode;
    int shape=lasso?int(marquee.lassoKind):int(marquee.shape);if(SendMessage(ctl(MarqueeShapeSelect),CB_GETCURSEL,0,0)!=shape)SendMessage(ctl(MarqueeShapeSelect),CB_SETCURSEL,shape,0);if(SendMessage(ctl(MarqueeModeSelect),CB_GETCURSEL,0,0)!=int(shownMode))SendMessage(ctl(MarqueeModeSelect),CB_SETCURSEL,int(shownMode),0);
    setIfChanged(MarqueeAntialias,std::wstring(marquee.antialiased?L"✓ ":L"□ ")+tr(L"Anti-alias"));
    EnableWindow(ctl(PixelDeselect),!app.handleEdit&&bool(app.doc.pixelSelection));
    auto info=marquee.lassoDraft?tr(marquee.lassoDraft->kind==LassoKind::Polygonal?L"Enter closes; Backspace removes a corner; Esc cancels.":L"Release to close; Esc cancels."):app.doc.pixelSelection?tr(app.doc.pixelSelection->empty()?L"Empty selection":L"Selection active"):tr(lasso?L"Draw an outline; Shift adds, Alt subtracts.":L"Drag to select; Shift adds, Alt subtracts.");setIfChanged(MarqueeInfo,info);
    for(int id:{PixelDeselect,PixelInverse,ClearSelectedPixels})EnableMenuItem(editorMenu(),id,MF_BYCOMMAND|(!app.handleEdit&&app.doc.pixelSelection?MF_ENABLED:MF_GRAYED));
    for(int id:{ExpandSelection,ContractSelection,FeatherSelection})EnableMenuItem(editorMenu(),id,MF_BYCOMMAND|(!app.handleEdit&&app.doc.pixelSelection&&!app.doc.pixelSelection->empty()&&!marquee.lassoDraft&&!marquee.drag?MF_ENABLED:MF_GRAYED));
    if(app.doc.pixelSelection&&!app.doc.pixelSelection->empty())SetTimer(app.canvas,95,120,nullptr);else KillTimer(app.canvas,95);
}
static void commitPixelSelection(PixelSelectionPtr selected){
    if(app.handleEdit)return;
    if(samePixelSelection(app.doc.pixelSelection,selected)){refreshMarquee();return;}
    // Selection changes have history/revisions but do not change the compositor.
    auto selectionNext=app.doc;selectionNext.pixelSelection=std::move(selected);app.history.push(app.doc,selectionNext,currentEditCommand?currentEditCommand:app.tool);app.doc=std::move(selectionNext);app.doc.revision=app.nextRevision++;app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();sync();
}
static bool selectedPixelCommand(SelectionPixelEdit action,bool background=false,double exposure=0){
    if(app.handleEdit||multipleLayers()||!app.active())return false;bool mask=maskSelected();bool visible=false;for(const auto& e:layerEntries(app.doc))if(e.index==app.doc.active)visible=e.visible;if(!visible)return false;
    COLORREF c=paletteColor(app.color,app.backgroundColor,mask,app.maskPaintWhite,background);
    if(action==SelectionPixelEdit::Fill){if(!canGradient(app.doc,mask))return false;auto snapshot=app.doc;auto selection=app.selection;auto color=solid(GetRValue(c),GetGValue(c),GetBValue(c));
        auto result=runQuietTask<std::optional<Document>>([snapshot,mask,color](const std::atomic<bool>* cancel){return fillSelectionCanvas(snapshot,mask,color,cancel);});
        if(result&&*result){commit(std::move(**result),std::move(selection));return true;}return false;}
    if(!mask&&!app.active()->image)return false;
    Document next=app.doc;auto selection=app.selection;bool changed=editSelectedPixels(next,mask,action,solid(GetRValue(c),GetGValue(c),GetBValue(c)),exposure);
    if(changed)commit(std::move(next),std::move(selection));return changed;
}
static void beginMarquee(POINT point){
    cancelMarquee();double x,y;documentPoint(point.x,point.y,x,y);bool shift=(GetKeyState(VK_SHIFT)&0x8000)!=0,alt=(GetKeyState(VK_MENU)&0x8000)!=0;
    auto mode=alt?PixelSelectionMode::Subtract:shift?PixelSelectionMode::Add:marquee.mode;
    bool moving=mode==PixelSelectionMode::Replace&&app.doc.pixelSelection&&app.doc.pixelSelection->contains(x,y);
    if(!moving&&app.snapPreference.enabled&&!(GetKeyState(VK_CONTROL)&0x8000)){auto p=snappedSelectionPoint({x,y},selectionSnapTargets(app.doc,app.snapPreference,app.showsGuides,app.showsGrid,app.layoutGrid),10*app.dpi/app.zoom,marquee.snapLines);x=p.x;y=p.y;}
    marquee.drag=MarqueeUI::Drag{x,y,point,mode,!shift,moving,{},app.doc.pixelSelection,app.doc.pixelSelection};SetFocus(app.canvas);SetCapture(app.canvas);refreshMarquee();
}
static void updateMarquee(POINT point){
    if(!marquee.drag)return;auto& d=*marquee.drag;
    // EditorCanvas only snaps after mouseDragged. A click or modifier change
    // before any pointer travel must not pull an existing outline to a target.
    if(!d.moved&&point.x==d.pointer.x&&point.y==d.pointer.y)return;d.moved=true;d.pointer=point;double x,y;documentPoint(point.x,point.y,x,y);bool shift=(GetKeyState(VK_SHIFT)&0x8000)!=0;
    marquee.snapLines={};bool snapping=app.snapPreference.enabled&&!(GetKeyState(VK_CONTROL)&0x8000);auto targets=snapping?selectionSnapTargets(app.doc,app.snapPreference,app.showsGuides,app.showsGrid,app.layoutGrid):SnapTargets{};
    if(!shift)d.squareArmed=true;if(d.moving){TransformPoint offset{x-d.x,y-d.y};bool horizontal=true,vertical=true;if(shift){if(std::abs(offset.x)>=std::abs(offset.y)){offset.y=0;vertical=false;}else{offset.x=0;horizontal=false;}}
        if(snapping)offset=snappedSelectionOffset(d.origin,offset,targets,10*app.dpi/app.zoom,marquee.snapLines,horizontal,vertical);d.preview=movedPixelSelection(d.origin,int(std::round(offset.x)),int(std::round(offset.y)),true);
    }else {if(snapping){auto p=snappedSelectionPoint({x,y},targets,10*app.dpi/app.zoom,marquee.snapLines);x=p.x;y=p.y;}d.box=marqueeBox(d.x,d.y,x,y,d.squareArmed&&shift);}InvalidateRect(app.canvas,nullptr,FALSE);
}
static MarqueeScrollDelta marqueeAutoscrollDelta(){
    if(!marquee.drag||!marquee.drag->moved||!pixelSelectionTool()||GetCapture()!=app.canvas||GetFocus()!=app.canvas||IsIconic(app.window))return {};
    RECT r{};GetClientRect(app.canvas,&r);double inset=effectiveRulers()?app.u(18):0;auto p=marquee.drag->pointer;
    return marqueeScrollDelta(p.x,p.y,inset,inset,r.right,r.bottom,app.dpi);
}
// Only actual left-drag mouse messages arm the timer. Modifier changes and a
// stationary click near the border must never pan the document.
static void updateMarqueeAutoscroll(){
    auto delta=marqueeAutoscrollDelta();if(!delta.x&&!delta.y){stopMarqueeAutoscroll();return;}
    if(!marquee.autoscroll){marquee.scrollTime=std::chrono::steady_clock::now();marquee.autoscroll=SetTimer(app.canvas,MarqueeScrollTimer,16,nullptr)!=0;}
}
static void stepMarqueeAutoscroll(){
    if(!marquee.autoscroll)return;auto delta=marqueeAutoscrollDelta();if(!delta.x&&!delta.y){stopMarqueeAutoscroll();return;}
    auto now=std::chrono::steady_clock::now();double frames=marqueeScrollFrames(std::chrono::duration<double>(now-marquee.scrollTime).count());marquee.scrollTime=now;
    app.autoFit=false;app.panX+=delta.x*frames;app.panY+=delta.y*frames;
    updateMarquee(marquee.drag->pointer); // same client point, new document point
    InvalidateRect(app.canvas,nullptr,FALSE); // bitmap and outline geometry reused
}
static void finishMarquee(POINT point){
    if(!marquee.drag)return;updateMarquee(point);auto d=*marquee.drag;cancelMarquee();
    if(d.moving)commitPixelSelection(rebuildFeather(d.preview,app.doc.width,app.doc.height));
    else if(d.box.empty()){if(d.mode==PixelSelectionMode::Replace)commitPixelSelection({});}
    else commitPixelSelection(combinePixelSelection(d.origin,marqueeSelection(d.box,marquee.shape,marquee.antialiased,app.doc.width,app.doc.height),d.mode));
    refreshMarquee();
}
static void marqueeChoice(int id){cancelMarquee();if(id==MarqueeShapeSelect){if(app.tool==LassoTool)marquee.lassoKind=LassoKind(int(SendMessage(ctl(id),CB_GETCURSEL,0,0)));else marquee.shape=MarqueeShape(int(SendMessage(ctl(id),CB_GETCURSEL,0,0)));}else marquee.mode=PixelSelectionMode(int(SendMessage(ctl(id),CB_GETCURSEL,0,0)));refreshMarquee();InvalidateRect(ctl(LassoTool),nullptr,FALSE);SetFocus(app.canvas);}
static void nudgePixelSelection(int id){if(!app.doc.pixelSelection)return;int step=id>=NudgeLeft10?10:1,dx=0,dy=0;
    if(id==NudgeLeft||id==NudgeLeft10)dx=-step;if(id==NudgeRight||id==NudgeRight10)dx=step;if(id==NudgeUp||id==NudgeUp10)dy=-step;if(id==NudgeDown||id==NudgeDown10)dy=step;
    commitPixelSelection(movedPixelSelection(app.doc.pixelSelection,dx,dy));}
static void drawPixelSelection(ID2D1RenderTarget* t,ID2D1SolidColorBrush* brush){
    // Outline and pixels use the same completed frame; pointer messages may be
    // ahead of the background worker, particularly on large layered documents.
    bool shownMove=app.pixelMove&&app.displayedMove==app.pixelMove;
    auto selection=app.pixelMove?movedPixelSelection(app.pixelMove->before.pixelSelection,shownMove?app.displayedMoveX:0,shownMove?app.displayedMoveY:0,true):marquee.drag&&marquee.drag->moving?marquee.drag->preview:app.doc.pixelSelection;
    double ox,oy;canvasOrigin(ox,oy);int phase=int((GetTickCount64()/120)%8);
    if(phase!=marquee.phase||!marquee.dash){marquee.phase=phase;D2D1_STROKE_STYLE_PROPERTIES style=D2D1::StrokeStyleProperties();style.dashStyle=D2D1_DASH_STYLE_CUSTOM;style.dashOffset=float(phase);float dashes[]={4,4};marquee.dash.Reset();app.factory->CreateStrokeStyle(style,dashes,2,&marquee.dash);}
    if(selection&&!selection->empty()){
        if(marquee.outlineMask!=selection->mask){marquee.outlineMask=selection->mask;marquee.outlinePaths=selectionOutlines(*selection->mask);marquee.warpedOutline.Reset();marquee.outline.Reset();app.factory->CreatePathGeometry(&marquee.outline);
            if(marquee.outline){ComPtr<ID2D1GeometrySink> sink;if(SUCCEEDED(marquee.outline->Open(&sink))){for(const auto& path:marquee.outlinePaths){sink->BeginFigure(D2D1::Point2F(float(path[0].first),float(path[0].second)),D2D1_FIGURE_BEGIN_HOLLOW);for(size_t i=1;i<path.size();++i)sink->AddLine(D2D1::Point2F(float(path[i].first),float(path[i].second)));sink->EndFigure(D2D1_FIGURE_END_CLOSED);}sink->Close();}}}
        auto placement=D2D1::Matrix3x2F::Translation(float(selection->offsetX),float(selection->offsetY));
        bool perspective=app.handleEdit&&app.handleEdit->floating&&app.displayedTransformToken==app.handleEdit->token&&app.displayedCorners.has_value();
        if(app.handleEdit&&app.handleEdit->floating&&!perspective){auto m=floatingSelectionMap(app.handleEdit->floating->placement,shownHandlePlacement());placement=placement*D2D1::Matrix3x2F(float(m.a),float(m.b),float(m.c),float(m.d),float(m.tx),float(m.ty));}
        if(perspective){
            const auto& q=*app.displayedCorners;auto draft=shownHandlePlacement();
            if(!distort::convex(q))return; // Upstream mapPath returns nil for folds.
            if(!marquee.warpedOutline||marquee.warpedToken!=app.handleEdit->token||marquee.warpedCorners!=app.displayedCorners||!samePlacement(marquee.warpedDraft,draft)){
                marquee.warpedToken=app.handleEdit->token;marquee.warpedCorners=q;marquee.warpedDraft=draft;marquee.warpedOutline.Reset();app.factory->CreatePathGeometry(&marquee.warpedOutline);
                if(marquee.warpedOutline){ComPtr<ID2D1GeometrySink> sink;if(SUCCEEDED(marquee.warpedOutline->Open(&sink))){for(const auto& path:marquee.outlinePaths){bool begun=false;for(const auto& vertex:path){auto p=floatingDistortPoint(*app.handleEdit->floating,draft,q,{double(vertex.first+selection->offsetX),double(vertex.second+selection->offsetY)});if(!std::isfinite(p.x)||!std::isfinite(p.y))break;if(!begun){sink->BeginFigure(D2D1::Point2F(float(p.x),float(p.y)),D2D1_FIGURE_BEGIN_HOLLOW);begun=true;}else sink->AddLine(D2D1::Point2F(float(p.x),float(p.y)));}if(begun)sink->EndFigure(D2D1_FIGURE_END_CLOSED);}sink->Close();}}
            }
        }
        // Transform geometry, not the stroke: zoom and asymmetric resizing must
        // not turn the marching ants into thick, stretched dash marks.
        ComPtr<ID2D1TransformedGeometry> outline;if(perspective&&marquee.warpedOutline)app.factory->CreateTransformedGeometry(marquee.warpedOutline.Get(),D2D1::Matrix3x2F::Identity(),&outline);else if(marquee.outline)app.factory->CreateTransformedGeometry(marquee.outline.Get(),placement,&outline);
        t->SetTransform(D2D1::Matrix3x2F::Scale(float(app.zoom),float(app.zoom))*D2D1::Matrix3x2F::Translation(float(ox),float(oy)));
        if(outline){brush->SetColor(D2D1::ColorF(0));t->DrawGeometry(outline.Get(),brush,float(app.dpi/app.zoom));brush->SetColor(D2D1::ColorF(0xffffff));t->DrawGeometry(outline.Get(),brush,float(app.dpi/app.zoom),marquee.dash.Get());}t->SetTransform(D2D1::Matrix3x2F::Identity());
    }
    if(marquee.drag&&!marquee.drag->moving&&!marquee.drag->box.empty()){
        auto box=marquee.drag->box;auto r=D2D1::RectF(float(ox+box.left*app.zoom),float(oy+box.top*app.zoom),float(ox+box.right*app.zoom),float(oy+box.bottom*app.zoom));
        for(int pass=0;pass<2;++pass){brush->SetColor(D2D1::ColorF(pass?0xffffff:0));auto dash=pass?marquee.dash.Get():nullptr;if(marquee.shape==MarqueeShape::Ellipse)t->DrawEllipse(D2D1::Ellipse(D2D1::Point2F((r.left+r.right)/2,(r.top+r.bottom)/2),(r.right-r.left)/2,(r.bottom-r.top)/2),brush,app.dpi,dash);else t->DrawRectangle(r,brush,app.dpi,dash);}
    }
}
