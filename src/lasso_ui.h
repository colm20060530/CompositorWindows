// Selection.swift, EditorCanvas.swift and TransformOverlay.drawLassoDraft
// (Wonder Assembly LLC, MIT). Drafts never submit compositor work.
static LassoPoint lassoPoint(POINT point){double x,y;documentPoint(point.x,point.y,x,y);return {x,y};}
static void finishLasso(){
    if(!marquee.lassoDraft)return;auto draft=std::move(*marquee.lassoDraft);auto origin=marquee.lassoOrigin;cancelMarquee();
    if(draft.usable())commitPixelSelection(combinePixelSelection(origin,lassoSelection(draft.points,marquee.antialiased,app.doc.width,app.doc.height),draft.mode));
    else if(draft.mode==PixelSelectionMode::Replace)commitPixelSelection({});refreshMarquee();
}
static void removeLassoCorner(){if(!marquee.lassoDraft)return;marquee.lassoDraft->removeLast();++marquee.draftSerial;if(marquee.lassoDraft->points.empty())cancelMarquee();refreshMarquee();InvalidateRect(app.canvas,nullptr,FALSE);}
static void beginLasso(POINT point,bool doubleClick=false){
    auto p=lassoPoint(point);
    if(marquee.lassoDraft&&marquee.lassoDraft->kind==LassoKind::Polygonal){auto& draft=*marquee.lassoDraft;auto first=draft.points.front();
        if(doubleClick||(draft.points.size()>=3&&std::hypot(p.x-first.x,p.y-first.y)*app.zoom<=app.u(8))){finishLasso();return;}
        if(draft.extend(p))++marquee.draftSerial;draft.cursor=p;marquee.lassoPressed=true;SetCapture(app.canvas);refreshMarquee();InvalidateRect(app.canvas,nullptr,FALSE);return;
    }
    auto mode=(GetKeyState(VK_MENU)&0x8000)?PixelSelectionMode::Subtract:(GetKeyState(VK_SHIFT)&0x8000)?PixelSelectionMode::Add:marquee.mode;
    if(mode==PixelSelectionMode::Replace&&app.doc.pixelSelection&&app.doc.pixelSelection->contains(p.x,p.y)){beginMarquee(point);return;}
    cancelMarquee();LassoDraft draft;draft.mode=mode;draft.kind=marquee.lassoKind;draft.extend(p);marquee.lassoDraft=std::move(draft);marquee.lassoOrigin=app.doc.pixelSelection;marquee.lassoPressed=true;++marquee.draftSerial;SetCapture(app.canvas);refreshMarquee();
}
static void moveLasso(POINT point){if(!marquee.lassoDraft)return;auto p=lassoPoint(point);auto& draft=*marquee.lassoDraft;
    if(draft.kind==LassoKind::Freehand){if(marquee.lassoPressed&&draft.extend(p))++marquee.draftSerial;}else draft.cursor=p;InvalidateRect(app.canvas,nullptr,FALSE);
}
static void releaseLasso(POINT point){if(!marquee.lassoDraft)return;
    if(marquee.lassoDraft->kind==LassoKind::Freehand){moveLasso(point);finishLasso();}
    else {marquee.lassoPressed=false;if(GetCapture()==app.canvas)ReleaseCapture();refreshMarquee();}
}
static void selectionCaptureLost(){
    // A polygon draft spans individual clicks and survives loss of focus,
    // unlike a freehand stroke or an outline move (upstream cancelOperation).
    if(marquee.lassoDraft&&marquee.lassoDraft->kind==LassoKind::Polygonal){marquee.lassoPressed=false;marquee.lassoDraft->cursor.reset();if(GetCapture()==app.canvas)ReleaseCapture();InvalidateRect(app.canvas,nullptr,FALSE);return;}
    cancelMarquee();
}
static bool lassoKey(MSG& msg){
    if(msg.message!=WM_KEYDOWN&&msg.message!=WM_SYSKEYDOWN&&msg.message!=WM_KEYUP&&msg.message!=WM_SYSKEYUP)return false;
    if(app.tool!=LassoTool||GetFocus()!=app.canvas)return false;
    bool down=msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN;
    if(marquee.lassoDraft&&down){if(msg.wParam==VK_ESCAPE){cancelMarquee();refreshMarquee();return true;}if(msg.wParam==VK_RETURN){finishLasso();return true;}
        if(msg.wParam==VK_BACK||msg.wParam==VK_DELETE){removeLassoCorner();return true;}if(msg.wParam>=VK_LEFT&&msg.wParam<=VK_DOWN)return true;}
    if(msg.wParam==VK_SHIFT||msg.wParam==VK_MENU){refreshMarquee();return true;}
    if(down&&msg.wParam==VK_TAB&&shortcutCommand({VK_TAB,0},app.shortcuts)==CycleToolMode&&!(GetKeyState(VK_CONTROL)&0x8000)&&!(GetKeyState(VK_MENU)&0x8000)){cancelMarquee();marquee.lassoKind=marquee.lassoKind==LassoKind::Freehand?LassoKind::Polygonal:LassoKind::Freehand;refreshMarquee();InvalidateRect(ctl(LassoTool),nullptr,FALSE);return true;}return false;
}
static void drawLassoDraft(ID2D1RenderTarget* target,ID2D1SolidColorBrush* brush){
    if(!marquee.lassoDraft||marquee.lassoDraft->points.empty())return;const auto& draft=*marquee.lassoDraft;
    if(marquee.pathSerial!=marquee.draftSerial||!marquee.draftPath){marquee.draftPath.Reset();app.factory->CreatePathGeometry(&marquee.draftPath);
        if(marquee.draftPath){ComPtr<ID2D1GeometrySink> sink;if(SUCCEEDED(marquee.draftPath->Open(&sink))){auto first=draft.points.front();sink->BeginFigure(D2D1::Point2F(float(first.x),float(first.y)),D2D1_FIGURE_BEGIN_HOLLOW);for(size_t i=1;i<draft.points.size();++i)sink->AddLine(D2D1::Point2F(float(draft.points[i].x),float(draft.points[i].y)));sink->EndFigure(D2D1_FIGURE_END_OPEN);if(SUCCEEDED(sink->Close()))marquee.pathSerial=marquee.draftSerial;}}}
    double ox,oy;canvasOrigin(ox,oy);target->SetTransform(D2D1::Matrix3x2F::Scale(float(app.zoom),float(app.zoom))*D2D1::Matrix3x2F::Translation(float(ox),float(oy)));
    for(int pass=0;pass<2;++pass){brush->SetColor(D2D1::ColorF(pass?0xffffff:0));float strokeWidth=float((pass?1:2)*app.dpi/app.zoom);if(marquee.draftPath)target->DrawGeometry(marquee.draftPath.Get(),brush,strokeWidth);
        if(draft.kind==LassoKind::Polygonal&&draft.cursor){auto p=draft.points.back(),q=*draft.cursor;target->DrawLine(D2D1::Point2F(float(p.x),float(p.y)),D2D1::Point2F(float(q.x),float(q.y)),brush,strokeWidth);}}
    target->SetTransform(D2D1::Matrix3x2F::Identity());
    if(draft.kind==LassoKind::Polygonal){auto first=draft.points.front();float x=float(ox+first.x*app.zoom),y=float(oy+first.y*app.zoom),radius=float(app.u(4));auto box=D2D1::RectF(x-radius,y-radius,x+radius,y+radius);brush->SetColor(D2D1::ColorF(0xffffff));target->FillRectangle(box,brush);brush->SetColor(D2D1::ColorF(0));target->DrawRectangle(box,brush,app.dpi);}
}
