// MIT CloneStamp.swift / BrushControls.swift / EditorCanvas.swift.
struct BrushToolTip {int diameter=40;double hardness=1,opacity=1,smoothing=0;};
static BrushToolTip normalTip,cloneTip{40,0,1,0},smearTip{40,0,1,0};
static CloneSettings cloneSettings;static CloneSource cloneSource;
static std::shared_ptr<const ClonePrepared> clonePrepared;
static std::optional<BrushPoint> previousCloneMarker;
struct CloneHoverCache {
    std::shared_ptr<Image> source;PixelSelectionPtr selection;std::vector<double> key;
    Image pixels;SoftBrushTip tip;ComPtr<ID2D1Bitmap> bitmap;ComPtr<ID2D1RenderTarget> target;bool uploaded=false;uint64_t builds=0;
};
static CloneHoverCache cloneHover;
// Windows CPU preview budget; actual strokes keep the full source resolution.
static constexpr int CloneHoverSide=256;
static std::optional<BrushPoint> currentCloneMarker(){
    if(app.tool!=CloneTool||!app.brushHover||navigationPanning()||app.samplingColor||app.levelsWindow||selectingColors()||floatingPickerActive()||app.brushTipDrag||(GetKeyState(VK_MENU)&0x8000))return {};
    double x,y;documentPoint(app.brushPointer.x,app.brushPointer.y,x,y);auto p=cloneSource.samplePoint(app.doc.id,{x,y},cloneSettings.aligned,app.brushBefore.has_value());if(!p)return {};
    double ox,oy;canvasOrigin(ox,oy);return BrushPoint{ox+p->x*app.zoom,oy+p->y*app.zoom};
}
static bool refreshClonePointer(){
    auto next=currentCloneMarker();bool changed=next.has_value()!=previousCloneMarker.has_value();
    if(next&&previousCloneMarker)changed=next->x!=previousCloneMarker->x||next->y!=previousCloneMarker->y;
    if(changed){RECT client;GetClientRect(app.canvas,&client);auto invalidate=[&](const std::optional<BrushPoint>& p){if(!p)return;double r=app.u(11);RECT area{LONG(std::floor(std::clamp(p->x-r,0.,double(client.right)))),LONG(std::floor(std::clamp(p->y-r,0.,double(client.bottom)))),LONG(std::ceil(std::clamp(p->x+r,0.,double(client.right)))),LONG(std::ceil(std::clamp(p->y+r,0.,double(client.bottom))))};if(area.right>area.left&&area.bottom>area.top)InvalidateRect(app.canvas,&area,FALSE);};invalidate(previousCloneMarker);invalidate(next);previousCloneMarker=next;}
    static std::vector<double> appearance;std::vector<double> now{double(app.tool==CloneTool),app.brushHardness,app.brushOpacity,double(bool(app.brushBefore)),double(bool(app.brushTipDrag)),double(cloneSettings.aligned),double(cloneSettings.allLayers)};
    if(appearance!=now){if(app.tool==CloneTool){invalidateBrushCircle(app.previousBrushCircle);invalidateBrushCircle(currentBrushCircle());changed=true;}appearance=std::move(now);}
    return changed;
}
static bool cloneHoverVisible(){return app.tool==CloneTool&&currentBrushCircle()&&!app.brushBefore&&!app.brushTipDrag&&!app.dragging&&!maskSelected()&&!multipleLayers()&&app.active()&&canClone(app.doc)&&cloneSource.document==app.doc.id&&cloneSource.point.has_value();}
static bool updateCloneHover(){
    if(!cloneHoverVisible())return false;
    double x,y;documentPoint(app.brushPointer.x,app.brushPointer.y,x,y);auto offset=cloneSource.strokeOffset(app.doc.id,{x,y},cloneSettings.aligned);if(!offset)return false;
    Layer source;
    if(cloneSettings.allLayers){if(!app.display||app.displaySerial!=app.renderSerial||app.viewsMaskAlone)return false;source.width=app.doc.width;source.height=app.doc.height;source.image=app.display;}
    else source=*app.active();
    if(!source.image)return false;
    double ox,oy;canvasOrigin(ox,oy);RECT client;GetClientRect(app.canvas,&client);double radius=app.brushDiameter/2.;
    // Crop to the visible document before rasterizing giant/high-zoom tips.
    double l=std::max({x-radius,0.,(std::max(0,app.showsRulers?app.u(18):0)-ox)/app.zoom}),r=std::min({x+radius,double(app.doc.width),(client.right-ox)/app.zoom});
    double t=std::max({y-radius,0.,(std::max(0,app.showsRulers?app.u(18):0)-oy)/app.zoom}),b=std::min({y+radius,double(app.doc.height),(client.bottom-oy)/app.zoom});if(r<=l||b<=t)return false;
    double scale=std::min(app.zoom,double(CloneHoverSide)/std::max(r-l,b-t));CloneHoverRegion area{l,t,r-l,b-t,std::clamp(int(std::ceil((r-l)*scale)),1,CloneHoverSide),std::clamp(int(std::ceil((b-t)*scale)),1,CloneHoverSide)};
    std::vector<double> key{x,y,double(app.brushDiameter),app.brushHardness,app.brushOpacity,offset->x,offset->y,source.x,source.y,source.width,source.height,source.rotation,double(source.flipX),double(source.flipY),l,t,r,b,double(area.columns),double(area.rows),double(app.doc.width),double(app.doc.height)};
    if(cloneHover.source!=source.image||cloneHover.selection!=app.doc.pixelSelection||cloneHover.key!=key){
        if(cloneHover.tip.hardness!=app.brushHardness)cloneHover.tip=SoftBrushTip(app.brushHardness);
        CloneSample sample{source,*offset,{}};sample.mapping.emplace(source);
        renderCloneHover(cloneHover.pixels,sample,area,{x,y},app.brushDiameter,cloneHover.tip,app.brushOpacity,app.doc.pixelSelection.get(),app.doc.width,app.doc.height);
        cloneHover.source=source.image;cloneHover.selection=app.doc.pixelSelection;cloneHover.key=std::move(key);cloneHover.uploaded=false;++cloneHover.builds;
    }
    return true;
}
static void drawClonePreview(ID2D1RenderTarget* target){
    if(!updateCloneHover())return;
    if(cloneHover.target.Get()!=target){cloneHover.bitmap.Reset();cloneHover.target=target;cloneHover.uploaded=false;}
    if(cloneHover.bitmap){auto size=cloneHover.bitmap->GetPixelSize();if(size.width!=UINT(cloneHover.pixels.width)||size.height!=UINT(cloneHover.pixels.height))cloneHover.bitmap.Reset();}
    if(!cloneHover.bitmap){auto props=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));if(FAILED(target->CreateBitmap(D2D1::SizeU(cloneHover.pixels.width,cloneHover.pixels.height),cloneHover.pixels.pixels.data(),cloneHover.pixels.width*4,props,&cloneHover.bitmap)))return;cloneHover.uploaded=true;}
    else if(!cloneHover.uploaded){if(FAILED(cloneHover.bitmap->CopyFromMemory(nullptr,cloneHover.pixels.pixels.data(),cloneHover.pixels.width*4))){cloneHover.bitmap.Reset();return;}cloneHover.uploaded=true;}
    double ox,oy;canvasOrigin(ox,oy);const auto& k=cloneHover.key;target->DrawBitmap(cloneHover.bitmap.Get(),D2D1::RectF(float(ox+k[14]*app.zoom),float(oy+k[15]*app.zoom),float(ox+k[16]*app.zoom),float(oy+k[17]*app.zoom)),1,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
}
static void setBrushToolTip(const BrushToolTip& tip){app.brushDiameter=tip.diameter;app.brushHardness=tip.hardness;app.brushOpacity=tip.opacity;app.brushSmoothing=tip.smoothing;bool updating=app.updating;app.updating=true;set(BrushSize,std::to_wstring(tip.diameter));set(BrushHardness,std::to_wstring(int(std::lround(tip.hardness*100))));set(BrushOpacity,std::to_wstring(int(std::lround(tip.opacity*100))));set(BrushSmoothing,std::to_wstring(int(tip.smoothing)));app.updating=updating;if(!updating)refreshBrushPointer();}
static void switchCloneTip(int next){
    auto family=[](int tool){return tool==CloneTool?1:tool==SmearTool?2:0;};int from=family(app.tool),to=family(next);if(from==to)return;
    BrushToolTip tip{std::clamp(int(GetDlgItemInt(app.window,BrushSize,nullptr,FALSE)),1,2000),brushHardnessFromField(),brushOpacityFromField(),std::clamp(double(GetDlgItemInt(app.window,BrushSmoothing,nullptr,FALSE)),0.,100.)};
    (from==1?cloneTip:from==2?smearTip:normalTip)=tip;setBrushToolTip(to==1?cloneTip:to==2?smearTip:normalTip);clonePrepared.reset();
}
static void refreshCloneControls(){
    bool shown=app.tool==CloneTool;for(int id:{CloneAligned,CloneSampleLayers,CloneSourceInfo})ShowWindow(ctl(id),shown?SW_SHOW:SW_HIDE);if(!shown)return;
    auto label=[](int id,const std::wstring& value){if(text(ctl(id))!=value)set(id,value);};label(CloneAligned,std::wstring(cloneSettings.aligned?L"✓ ":L"□ ")+tr(L"Aligned"));
    bool updating=app.updating;app.updating=true;auto h=ctl(CloneSampleLayers);if(SendMessage(h,CB_GETCOUNT,0,0)!=2||text(h)!=tr(cloneSettings.allLayers?L"All Layers":L"This Layer")){SendMessage(h,CB_RESETCONTENT,0,0);for(auto text:{L"This Layer",L"All Layers"})SendMessage(h,CB_ADDSTRING,0,LPARAM(tr(text)));SendMessage(h,CB_SETCURSEL,cloneSettings.allLayers?1:0,0);}app.updating=updating;
    label(CloneSourceInfo,cloneSource.document==app.doc.id&&cloneSource.point?std::wstring(tr(L"Source: "))+number(cloneSource.point->x)+L", "+number(cloneSource.point->y):tr(L"Alt-click to set the source"));
}
static bool cloneMouseDown(POINT p){
    if(app.tool!=CloneTool)return false;double x,y;documentPoint(p.x,p.y,x,y);
    if(GetKeyState(VK_MENU)&0x8000){cloneSource.set(app.doc.id,{x,y});app.lastBrushEndpoint.reset();refreshCloneControls();app.notice=L"Clone source set. Paint to copy; Alt-click resets the source.";title();InvalidateRect(app.canvas,nullptr,FALSE);return true;}
    if(!canClone(app.doc,maskSelected(),multipleLayers())){app.notice=L"Select one visible pixel layer for Clone Stamp.";title();return true;}
    BrushPoint from{x,y};if((GetKeyState(VK_SHIFT)&0x8000)&&app.lastBrushDocument==app.doc.id)if(auto prior=shiftBrushStart(app.lastBrushEndpoint,app.active()->id,false))from=*prior;
    if(!cloneSource.strokeOffset(app.doc.id,from,cloneSettings.aligned)){app.notice=L"Alt-click where Clone Stamp should copy from first.";title();return true;}
    auto prepared=std::make_shared<std::shared_ptr<const ClonePrepared>>();auto before=app.doc;auto settings=cloneSettings;auto source=cloneSource;app.pixelMoveBusy=true;
    try{auto done=runWandTask(0,0,{},{},[prepared,before,settings,source,from](const std::atomic<bool>* stop){*prepared=prepareClone(before,settings,source,from,stop);return PixelSelectionPtr{};});app.pixelMoveBusy=false;if(!done)return true;if(!app.smoke&&!(GetAsyncKeyState(VK_LBUTTON)&0x8000))return true;clonePrepared=*prepared;cloneSource.offset=clonePrepared->offset;return false;}catch(...){app.pixelMoveBusy=false;throw;}
}
static bool cloneCommand(int id){if(id==CloneAligned){if(app.brushBefore)return true;cloneSettings.aligned=!cloneSettings.aligned;refreshCloneControls();SetFocus(app.canvas);refreshBrushPointer();InvalidateRect(app.canvas,nullptr,FALSE);return true;}if(id==CloneSampleLayers){if(!app.brushBefore){auto index=SendMessage(ctl(id),CB_GETCURSEL,0,0);if(index>=0&&index<=1)cloneSettings.allLayers=index==1;}refreshCloneControls();SetFocus(app.canvas);refreshBrushPointer();InvalidateRect(app.canvas,nullptr,FALSE);return true;}return false;}
static void drawCloneSource(ID2D1RenderTarget* t,ID2D1SolidColorBrush* brush){
    auto p=currentCloneMarker();if(!p)return;float sx=float(p->x),sy=float(p->y),r=float(app.u(7));
    brush->SetColor(D2D1::ColorF(0xffffff));for(int pass=0;pass<2;++pass){if(pass)brush->SetColor(D2D1::ColorF(0x101010));t->DrawLine(D2D1::Point2F(sx-r,sy),D2D1::Point2F(sx+r,sy),brush,float(app.u(pass?1:3)));t->DrawLine(D2D1::Point2F(sx,sy-r),D2D1::Point2F(sx,sy+r),brush,float(app.u(pass?1:3)));}
}
