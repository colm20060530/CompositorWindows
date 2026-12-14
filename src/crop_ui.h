// Native counterpart of UI/CropControls.swift, Rendering/EditorCanvas.swift
// and TransformOverlay.swift (MIT, Wonder Assembly LLC). No pixels are changed
// until Apply; pointer updates reuse the already uploaded canvas bitmap.
struct CropUI {
    std::optional<CropRect> rect;std::optional<CropDrag> drag;CropSnap snap;
    int ratio=0;std::string document;uint64_t revision=0;POINT pointer{};std::optional<Language> labelsLanguage;
} crop;

// The entire visible document window is prefetched once. Crop-handle movement
// only changes the clip, so it never queues a full composite per pointer event.
static std::optional<PixelRect> cropRenderWindow(){
    if(app.tool!=CropTool||!app.canvas)return {};
    RECT view{};GetClientRect(app.canvas,&view);double ox,oy;canvasOrigin(ox,oy);
    double z=std::max(.0001,app.zoom);
    auto bounded=[](double v){return int(std::clamp(v,-2000000.,2000000.));};
    return PixelRect{bounded(std::floor(-ox/z)-2),bounded(std::floor(-oy/z)-2),bounded(std::ceil((view.right-ox)/z)+2),bounded(std::ceil((view.bottom-oy)/z)+2)};
}
static void ensureCropPreview(){
    static std::string document;static uint64_t revision=0;static int mask=-2;static std::optional<PixelRect> requested;
    auto next=cropRenderWindow();if(!next){requested.reset();return;}
    auto same=[](PixelRect a,PixelRect b){return a.left==b.left&&a.top==b.top&&a.right==b.right&&a.bottom==b.bottom;};
    if(!requested||!same(*requested,*next)||document!=app.doc.id||revision!=app.doc.revision||mask!=maskAloneIndex()){
        requested=next;document=app.doc.id;revision=app.doc.revision;mask=maskAloneIndex();
        if(app.notice==translatedError("Crop preview exceeds its full-resolution budget. Zoom in to preview outside the canvas.")){app.notice=L"Ready";title();}
        requestRender();
    }
}

static CropRect visibleCrop(){return crop.rect.value_or(CropRect{0,0,double(app.doc.width),double(app.doc.height)});}
static void endCropDrag(){crop.drag.reset();if(GetCapture()==app.canvas)ReleaseCapture();}
static void refreshCrop(){
    if(crop.document!=app.doc.id||crop.revision!=app.doc.revision){endCropDrag();crop.rect.reset();crop.document=app.doc.id;crop.revision=app.doc.revision;}
    bool active=app.tool==CropTool;
    // IsWindowVisible includes ancestors: before the main window first shows,
    // it is false even for children still carrying WS_VISIBLE. Compare the
    // child's own style so inactive crop fields are actually hidden on startup.
    for(int id:{CropRatio,CropDimensions,CropApply,CropCancel,CropSnapping})if(bool(GetWindowLongPtr(ctl(id),GWL_STYLE)&WS_VISIBLE)!=active)ShowWindow(ctl(id),active?SW_SHOW:SW_HIDE);
    if(!crop.labelsLanguage||*crop.labelsLanguage!=language()){crop.labelsLanguage=language();SendMessage(ctl(CropRatio),CB_RESETCONTENT,0,0);for(auto label:{L"Free",L"Original",L"1:1",L"4:3",L"3:4",L"16:9",L"9:16"})SendMessage(ctl(CropRatio),CB_ADDSTRING,0,LPARAM(tr(label)));}
    if(SendMessage(ctl(CropRatio),CB_GETCURSEL,0,0)!=crop.ratio)SendMessage(ctl(CropRatio),CB_SETCURSEL,crop.ratio,0);
    auto dimensions=crop.rect?std::to_wstring(int(crop.rect->width))+L" × "+std::to_wstring(int(crop.rect->height))+L" px":L"";if(text(ctl(CropDimensions))!=dimensions)set(CropDimensions,dimensions);
    bool apply=crop.rect&&validCrop(*crop.rect),cancel=crop.rect.has_value();if(bool(IsWindowEnabled(ctl(CropApply)))!=apply)EnableWindow(ctl(CropApply),apply);if(bool(IsWindowEnabled(ctl(CropCancel)))!=cancel)EnableWindow(ctl(CropCancel),cancel);
    auto snapping=std::wstring(app.snapPreference.enabled?L"✓ ":L"□ ")+tr(L"Snap edges");if(text(ctl(CropSnapping))!=snapping)set(CropSnapping,snapping);
    refreshLayerFooter();
}
static void cancelCrop(){endCropDrag();crop.rect.reset();refreshCrop();InvalidateRect(app.canvas,nullptr,FALSE);}
static void changeCropRatio(){
    endCropDrag();crop.ratio=int(SendMessage(ctl(CropRatio),CB_GETCURSEL,0,0));
    if(auto ratio=cropRatio(crop.ratio,app.doc.width,app.doc.height)){auto r=visibleCrop();double h=r.width/ *ratio;auto next=snapCrop({r.x,r.y+r.height/2-h/2,r.width,h});if(validCrop(next))crop.rect=next;}
    refreshCrop();InvalidateRect(app.canvas,nullptr,FALSE);SetFocus(app.canvas);
}
static void applyCrop(){
    endCropDrag();if(!crop.rect)return;Document next=app.doc;auto selection=app.selection;
    bool changed=cropCanvas(next,*crop.rect);crop.rect.reset();
    if(changed){app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();commit(std::move(next),std::move(selection));fit();}
    refreshCrop();InvalidateRect(app.canvas,nullptr,FALSE);SetFocus(app.canvas);
}
static CropPoint cropPoint(POINT p){double x,y;documentPoint(p.x,p.y,x,y);return {x,y};}
static int cropHandle(CropPoint p){auto r=visibleCrop();double radius=app.u(8)/app.zoom;
    for(int i=0;i<8;++i){auto h=CropHandles[i];if(std::abs(p.x-r.x-h.x*r.width)<=radius&&std::abs(p.y-r.y-h.y*r.height)<=radius)return i;}return -1;}
static bool cropCursor(POINT point){
    if(app.tool!=CropTool||app.panning)return false;
    int handle=crop.drag?crop.drag->mode:cropHandle(cropPoint(point));
    if(handle<0||handle>=8)return false;
    const wchar_t* cursors[]={IDC_SIZENWSE,IDC_SIZENS,IDC_SIZENESW,IDC_SIZEWE,IDC_SIZENWSE,IDC_SIZENS,IDC_SIZENESW,IDC_SIZEWE};
    SetCursor(LoadCursor(nullptr,cursors[handle]));return true;
}
static void beginCropDrag(POINT point){
    refreshCrop();SetFocus(app.canvas);crop.pointer=point;auto p=cropPoint(point);auto r=visibleCrop();int mode=cropHandle(p);
    if(mode<0){mode=crop.rect&&!(r==CropRect{0,0,double(app.doc.width),double(app.doc.height)})&&r.contains(p)?-1:-2;if(mode==-2)crop.rect.reset();}
    crop.drag=CropDrag{p,r,mode};
    SetCapture(app.canvas);cropCursor(point);refreshCrop();InvalidateRect(app.canvas,nullptr,FALSE);
}
static void moveCropDrag(POINT point){
    if(!crop.drag)return;crop.pointer=point;auto p=cropPoint(point);
    // A click alone is not a drag. Upstream only updates the crop draft from
    // mouseDragged; don't synthesize a 1x1 crop on the Windows mouse-up event.
    if(!crop.rect&&std::abs(p.x-crop.drag->start.x)<1e-8&&std::abs(p.y-crop.drag->start.y)<1e-8)return;
    auto ratio=cropRatio(crop.ratio,app.doc.width,app.doc.height);bool symmetric=(GetKeyState(VK_MENU)&0x8000)!=0;
    auto next=crop.drag->updated(p,ratio,symmetric);if(app.snapPreference.enabled&&!(GetKeyState(VK_CONTROL)&0x8000)){auto targets=selectionSnapTargets(app.doc,app.snapPreference,app.showsGuides,app.showsGrid,app.layoutGrid);crop.snap={std::move(targets.xs),std::move(targets.ys),app.u(8)/app.zoom};next=crop.snap.apply(next,*crop.drag,p,ratio,symmetric);}
    if(validCrop(next)){crop.rect=next;refreshCrop();InvalidateRect(app.canvas,nullptr,FALSE);}
}
static void drawCrop(ID2D1RenderTarget* t,ID2D1SolidColorBrush* b,RECT canvas){
    if(app.tool!=CropTool)return;auto r=visibleCrop();double ox,oy;canvasOrigin(ox,oy);
    float x=float(ox+r.x*app.zoom),y=float(oy+r.y*app.zoom),w=float(r.width*app.zoom),h=float(r.height*app.zoom);
    float l=std::clamp(x,0.f,float(canvas.right)),top=std::clamp(y,0.f,float(canvas.bottom)),right=std::clamp(x+w,0.f,float(canvas.right)),bottom=std::clamp(y+h,0.f,float(canvas.bottom));
    b->SetColor(D2D1::ColorF(0,0.6f));for(auto region:{D2D1::RectF(0,0,float(canvas.right),top),D2D1::RectF(0,bottom,float(canvas.right),float(canvas.bottom)),D2D1::RectF(0,top,l,bottom),D2D1::RectF(right,top,float(canvas.right),bottom)})t->FillRectangle(region,b);
    b->SetColor(D2D1::ColorF(0xffffff));t->DrawRectangle(D2D1::RectF(x,y,x+w,y+h),b,1);
    b->SetColor(D2D1::ColorF(0xffffff,.4f));for(int i=1;i<3;++i){t->DrawLine(D2D1::Point2F(x+w*i/3,y),D2D1::Point2F(x+w*i/3,y+h),b);t->DrawLine(D2D1::Point2F(x,y+h*i/3),D2D1::Point2F(x+w,y+h*i/3),b);}
    for(auto hnd:CropHandles){float xx=x+float(hnd.x)*w,yy=y+float(hnd.y)*h,s=float(app.u(4));auto box=D2D1::RectF(xx-s,yy-s,xx+s,yy+s);b->SetColor(D2D1::ColorF(0xffffff));t->FillRectangle(box,b);b->SetColor(D2D1::ColorF(0));t->DrawRectangle(box,b);}
}
