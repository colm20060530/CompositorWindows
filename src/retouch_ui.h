// MIT BrushControls / EditorSession+Brush / SmudgeLiquify / EditorCanvas.
static HealingMode healingMode=HealingMode::ContentAware;
static SmearMode smearMode=SmearMode::Liquify;
static double blurBrushRadius=5;
static bool retouchTool(){return app.tool==HealingTool||app.tool==SmearTool;}
static const wchar_t* retouchNotice(){return app.tool==HealingTool?L"Paint over a blemish; release to rebuild it from nearby texture. Tab switches types.":smearMode==SmearMode::Liquify?L"Liquify: drag to push pixels. Tab switches modes.":smearMode==SmearMode::Blur?L"Blur: paint to soften locally. Radius sets the softening distance.":L"Smudge: drag to carry color along. Tab switches modes.";}
static const wchar_t* retouchHelp(int id){
    if(id==RetouchMode)return tr(app.tool==SmearTool?L"Liquify pushes pixels; Blur softens; Smudge drags color along. Tab switches modes.":L"Paint over a blemish; release to rebuild it from nearby texture. Tab switches types.");
    if(id==RetouchRadius||id==RetouchRadiusSlider||id==RetouchRadiusLabel)return tr(L"How far the blur softens, in canvas pixels. Slider: 0.5-20; typing: 0.5-50.");
    if(id==RetouchHardnessSlider)return tr(L"Brush hardness: 0-100%. Shift+right-drag also changes hardness.");
    if(id==RetouchOpacitySlider)return tr(L"Press 1-9 for 10-90%, 0 for 100%. Two digits set an exact percentage.");
    return nullptr;
}
static const wchar_t* healingNames[]={L"Content-Aware",L"Create Texture",L"Proximity Match"};
static const wchar_t* smearNames[]={L"Liquify",L"Blur",L"Smudge"};
struct RetouchUI {
    Document before;RetouchSettings settings;SmearMode mode=SmearMode::Liquify;bool mask=false;
    std::unique_ptr<RasterRetouch> raster;std::unique_ptr<RetouchWarp> warp;Layer preview;BrushPoint last;
    std::optional<BrushEndpoint> endpoint;std::string endpointDocument;
};
static std::shared_ptr<RetouchUI> retouch;
struct RetouchPendingPoint {POINT pointer;BrushPoint document;bool shift=false;};
struct RetouchPendingInput {std::vector<RetouchPendingPoint> points;bool released=false,cancelled=false;};
static RetouchPendingInput* retouchPending=nullptr;
static std::atomic<bool>* retouchTaskStop=nullptr;
static UINT retouchLastInputEvent=0;
// A brush must retain capture and every queued pointer sample during preparation.
// A modal progress window both stole focus and discarded short drag gestures.
static bool retouchBusyInput(UINT m,WPARAM wp,LPARAM lp){
    if(!retouchTaskStop)return false;
    if(m==WM_CAPTURECHANGED||m==WM_CANCELMODE||m==WM_KILLFOCUS||m==WM_LBUTTONUP)retouchLastInputEvent=m;
    if(m==WM_CANCELMODE||m==WM_KILLFOCUS||(m==WM_CAPTURECHANGED&&HWND(lp)!=app.canvas)){
        if(retouchPending){retouchPending->cancelled=true;retouchTaskStop->store(true);}return true;
    }
    if(m==WM_MOUSEMOVE||m==WM_LBUTTONUP){
        if(retouchPending&&!retouchPending->released&&!retouchPending->cancelled&&(m==WM_LBUTTONUP||(wp&MK_LBUTTON))){
            if(retouchPending->points.size()<65536){double x,y;documentPoint(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),x,y);retouchPending->points.push_back({{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},{x,y},(wp&MK_SHIFT)!=0});}
            else {retouchPending->cancelled=true;retouchTaskStop->store(true);}
            if(m==WM_LBUTTONUP)retouchPending->released=true;
        }return true;
    }
    return m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK||m==WM_RBUTTONDOWN||m==WM_RBUTTONUP||m==WM_MBUTTONDOWN||m==WM_MBUTTONUP||m==WM_MOUSEWHEEL;
}
static bool runRetouchTask(const std::function<void(const std::atomic<bool>*)>& compute,const wchar_t* progress=L"Preparing brush pixels; Esc cancels."){
    std::atomic<bool> stop{false};auto before=app.doc;auto notice=app.notice;retouchTaskStop=&stop;bool quit=false,close=false,notified=false;int quitCode=0;
    auto started=GetTickCount64();
    try{
        auto work=std::async(std::launch::async,[&]{compute(&stop);});
        for(;;){
            MSG msg;while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){
                if(msg.message==WM_QUIT){quit=true;quitCode=int(msg.wParam);stop.store(true);continue;}
                if(msg.hwnd==app.window&&(msg.message==WM_CLOSE||(msg.message==WM_SYSCOMMAND&&(msg.wParam&0xfff0)==SC_CLOSE))){close=true;stop.store(true);continue;}
                if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE){stop.store(true);if(retouchPending)retouchPending->cancelled=true;continue;}
                // Keep painting and pointer messages live, but do not let busy
                // toolbar edits or accelerators mutate a document under the worker.
                if(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)continue;
                TranslateMessage(&msg);DispatchMessage(&msg);
            }
            if(work.wait_for(std::chrono::milliseconds(0))==std::future_status::ready)break;
            if(!notified&&GetTickCount64()-started>=300){app.notice=progress;title();notified=true;}
            MsgWaitForMultipleObjects(0,nullptr,FALSE,8,QS_ALLINPUT);
        }
        try{work.get();}catch(...){if(!stop.load())throw;}
        retouchTaskStop=nullptr;if(notified){app.notice=notice;title();}
        if(quit)PostQuitMessage(quitCode);if(close)PostMessage(app.window,WM_CLOSE,0,0);
        if(app.doc.id!=before.id||app.doc.revision!=before.revision)throw std::runtime_error("Document changed during image operation.");
        return !stop.load();
    }catch(...){retouchTaskStop=nullptr;if(notified){app.notice=notice;title();}throw;}
}
static void refreshRetouchControls(){
    bool shown=retouchTool(),blur=app.tool==SmearTool&&smearMode==SmearMode::Blur;
    for(int id:{RetouchMode,RetouchHardnessSlider,RetouchOpacitySlider})ShowWindow(ctl(id),shown?SW_SHOW:SW_HIDE);
    for(int id:{RetouchRadiusLabel,RetouchRadius,RetouchRadiusSlider})ShowWindow(ctl(id),blur?SW_SHOW:SW_HIDE);
    auto label=[](int id,const wchar_t* value){if(text(ctl(id))!=tr(value))set(id,tr(value));};label(1001,shown?L"Size":L"Diameter (px)");label(1014,shown?L"Hardness":L"Hardness (%)");label(1011,app.tool==SmearTool?L"Strength":shown?L"Opacity":L"Opacity (%)");if(!shown)return;
    bool updating=app.updating;app.updating=true;int selected=app.tool==HealingTool?int(healingMode):int(smearMode);auto names=app.tool==HealingTool?healingNames:smearNames;
    if(SendMessage(ctl(RetouchMode),CB_GETCOUNT,0,0)!=3||text(ctl(RetouchMode))!=tr(names[selected])){SendMessage(ctl(RetouchMode),CB_RESETCONTENT,0,0);for(int i=0;i<3;++i)SendMessage(ctl(RetouchMode),CB_ADDSTRING,0,LPARAM(tr(names[i])));SendMessage(ctl(RetouchMode),CB_SETCURSEL,selected,0);}
    for(auto field:{std::pair<int,int>{RetouchHardnessSlider,int(std::lround(app.brushHardness*100))},{RetouchOpacitySlider,int(std::lround(app.brushOpacity*100))},{RetouchRadiusSlider,int(std::lround(std::min(20.,blurBrushRadius)*10))}})if(SendMessage(ctl(field.first),TBM_GETPOS,0,0)!=field.second)SendMessage(ctl(field.first),TBM_SETPOS,TRUE,field.second);
    if(text(ctl(RetouchRadius))!=number(blurBrushRadius))set(RetouchRadius,number(blurBrushRadius));app.updating=updating;
}
static void layoutRetouchControls(){
    if(!retouchTool())return;RECT bounds;GetClientRect(app.window,&bounds);int width=int(bounds.right/app.dpi);
    place(RetouchMode,118,50,138,180);
    const int labels[]={1001,1014,1011,RetouchRadiusLabel},fields[]={BrushSize,BrushHardness,BrushOpacity,RetouchRadius},sliders[]={BrushSizeSlider,RetouchHardnessSlider,RetouchOpacitySlider,RetouchRadiusSlider};
    const int labelWidths[]={40,64,64,44},fieldWidths[]={42,40,40,48};int count=app.tool==SmearTool&&smearMode==SmearMode::Blur?4:3;int left=266,area=std::max(1,width-left-16);
    for(int i=0;i<count;++i){int x=left+area*i/count,end=left+area*(i+1)/count-8,fieldX=x+labelWidths[i]+4,sliderX=fieldX+fieldWidths[i]+6;
        place(labels[i],x,55,labelWidths[i],24);place(fields[i],fieldX,50,fieldWidths[i],28);place(sliders[i],sliderX,i==0?55:50,std::max(1,end-sliderX),i==0?17:28);
    }
}
static bool retouchControl(int id){
    if(retouchTaskStop)return true;
    if(id==RetouchMode){if(!retouch){int n=int(SendMessage(ctl(id),CB_GETCURSEL,0,0));if(n>=0&&n<3){if(app.tool==HealingTool)healingMode=HealingMode(n);else smearMode=SmearMode(n);}app.notice=retouchNotice();title();}refreshRetouchControls();layout();SetFocus(app.canvas);return true;}
    if(id==RetouchRadius){try{blurBrushRadius=std::clamp(value(id),.5,50.);}catch(...){blurBrushRadius=5;}refreshRetouchControls();refreshBrushPointer();return true;}
    return false;
}
static bool retouchScroll(HWND control){
    int id=GetDlgCtrlID(control);if(id!=RetouchHardnessSlider&&id!=RetouchOpacitySlider&&id!=RetouchRadiusSlider)return false;if(app.updating||retouch||retouchTaskStop)return true;
    auto n=SendMessage(control,TBM_GETPOS,0,0);if(id==RetouchHardnessSlider){app.brushHardness=n/100.;set(BrushHardness,std::to_wstring(n));}else if(id==RetouchOpacitySlider){app.brushOpacity=n/100.;set(BrushOpacity,std::to_wstring(n));}else{blurBrushRadius=n/10.;set(RetouchRadius,number(blurBrushRadius));}refreshBrushPointer();return true;
}
static double retouchValue(int id){return id==BrushSize?app.brushDiameter:id==BrushHardness?app.brushHardness*100:id==BrushOpacity?app.brushOpacity*100:blurBrushRadius;}
static void setRetouchValue(int id,double value){
    value=std::clamp(value,id==RetouchRadius?.5:id==BrushHardness?0.:1.,id==RetouchRadius?50.:id==BrushSize?2000.:100.);bool updating=app.updating;app.updating=true;
    if(id==BrushSize)app.brushDiameter=int(std::lround(value));else if(id==BrushHardness)app.brushHardness=value/100.;else if(id==BrushOpacity)app.brushOpacity=value/100.;else blurBrushRadius=value;
    set(id,id==RetouchRadius?number(value):std::to_wstring(int(std::lround(value))));refreshRetouchControls();app.updating=updating;refreshBrushPointer();
}
static bool retouchBrushField(int id,int event){
    if(!retouchTool()||(id!=BrushSize&&id!=BrushHardness&&id!=BrushOpacity&&id!=RetouchRadius))return false;
    if(retouchTaskStop)return true;
    if(id==RetouchRadius){
        if(event!=EN_KILLFOCUS&&event!=EN_CHANGE)return false;
        try{double n=value(id);if(event==EN_KILLFOCUS)setRetouchValue(id,n);else if(n>=.5&&n<=50){blurBrushRadius=n;int slider=int(std::lround(std::min(20.,n)*10));if(SendMessage(ctl(RetouchRadiusSlider),TBM_GETPOS,0,0)!=slider)SendMessage(ctl(RetouchRadiusSlider),TBM_SETPOS,TRUE,slider);}}
        catch(...){if(event==EN_KILLFOCUS)setRetouchValue(id,blurBrushRadius);}return true;
    }
    if(event!=EN_KILLFOCUS&&event!=EN_CHANGE)return false;try{double n=value(id);auto range=id==BrushSize?std::pair<double,double>{1,2000}:id==BrushHardness?std::pair<double,double>{0,100}:std::pair<double,double>{1,100};if(event==EN_KILLFOCUS){if(id==BrushHardness)n=brushHardnessFromField()*100;else if(id==BrushOpacity)n=brushOpacityFromField()*100;setRetouchValue(id,n);}else if(n>=range.first&&n<=range.second){if(id==BrushSize)app.brushDiameter=int(n);else if(id==BrushHardness)app.brushHardness=GetFocus()==ctl(id)?n/100.:brushHardnessFromField();else app.brushOpacity=GetFocus()==ctl(id)?n/100.:brushOpacityFromField();SendMessage(ctl(id==BrushHardness?RetouchHardnessSlider:RetouchOpacitySlider),TBM_SETPOS,TRUE,int(std::lround(id==BrushHardness?app.brushHardness*100:app.brushOpacity*100)));refreshBrushPointer();}}catch(...){if(event==EN_KILLFOCUS)setRetouchValue(id,retouchValue(id));}return true;
}
struct RetouchScrub {HWND window;int field,x;double value;};
static std::optional<RetouchScrub> retouchScrub;
static void finishRetouchScrub(bool cancel){
    if(!retouchScrub)return;auto previous=*retouchScrub;retouchScrub.reset();if(cancel)setRetouchValue(previous.field,previous.value);if(GetCapture()==previous.window)ReleaseCapture();
}
static bool retouchArrow(int id,WPARAM key){
    if((id!=BrushSize&&id!=BrushHardness&&id!=BrushOpacity&&id!=RetouchRadius)||(key!=VK_UP&&key!=VK_DOWN))return false;
    if((GetKeyState(VK_CONTROL)&0x8000)||(GetKeyState(VK_MENU)&0x8000))return false;
    if(retouch||retouchTaskStop)return true;double step=(GetKeyState(VK_SHIFT)&0x8000)?10:1;
    setRetouchValue(id,retouchValue(id)+(key==VK_UP?step:-step));SendMessage(ctl(id),EM_SETSEL,0,-1);return true;
}
static bool retouchParameterKey(MSG& msg){
    if(!retouchTool()||msg.message!=WM_KEYDOWN)return false;
    if(retouchScrub&&msg.wParam==VK_ESCAPE){finishRetouchScrub(true);SetFocus(app.canvas);return true;}
    return retouchArrow(GetDlgCtrlID(GetFocus()),msg.wParam);
}
static bool retouchControlMessage(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(!retouchTool())return false;if(retouchTaskStop&&(m==WM_LBUTTONDOWN||m==WM_KEYDOWN))return true;int id=GetDlgCtrlID(w);int field=id==1001?BrushSize:id==1014?BrushHardness:id==1011?BrushOpacity:id==RetouchRadiusLabel?RetouchRadius:0;
    if(field){if(m==WM_SETCURSOR){SetCursor(LoadCursor(nullptr,IDC_SIZEWE));return true;}if(m==WM_LBUTTONDOWN&&!retouch){retouchScrub=RetouchScrub{w,field,GET_X_LPARAM(lp),retouchValue(field)};SetCapture(w);return true;}
        if(retouchScrub&&retouchScrub->window==w){if(m==WM_MOUSEMOVE||m==WM_LBUTTONUP){setRetouchValue(field,retouchScrub->value+(GET_X_LPARAM(lp)-retouchScrub->x)/app.dpi*(field==RetouchRadius?.1:1));if(m==WM_LBUTTONUP)finishRetouchScrub(false);return true;}if(m==WM_CAPTURECHANGED||m==WM_CANCELMODE||m==WM_KILLFOCUS){finishRetouchScrub(false);return true;}}}
    if(m==WM_KEYDOWN&&retouchArrow(id,wp))return true;
    return false;
}
static void retouchPublish(PixelRect changed){
    if(!retouch||changed.empty())return;auto& e=*retouch;
    if(e.warp){auto& view=*e.preview.image;for(int y=changed.top;y<changed.bottom;++y)for(int x=changed.left;x<changed.right;++x){double clip=pixelSelectionCoverage(e.before.pixelSelection.get(),x+.5,y+.5,e.before.width,e.before.height);view.at(x,y)=retouchMix(e.warp->originalPixel(x,y),e.warp->image->at(x,y),clip);}++view.contentVersion;}
    else e.preview=e.raster->working;
    if(!app.display||app.display->width!=app.doc.width||app.display->height!=app.doc.height){app.display=std::make_shared<Image>(displayedPixels());app.bitmap.Reset();}
    app.doc.layers[app.doc.active]=e.preview;auto region=adjustmentDirtyRegion(app.doc,canvasRegion(e.preview,changed,app.doc.width,app.doc.height,e.mask));if(e.mask)region={0,0,app.doc.width,app.doc.height};
    if(maskAloneIndex()>=0)maskPreviewRegion(app.doc,app.doc.active,*app.display,region);else compositeRegion(app.doc,*app.display,region);app.displaySerial=app.renderSerial;
    app.bitmap.update(*app.display,region);
    InvalidateRect(app.canvas,nullptr,FALSE);auto now=GetTickCount64();if(now-app.lastPaintTime>=16){app.lastPaintTime=now;UpdateWindow(app.canvas);}
}
static void retouchAppend(BrushPoint p){if(!retouch)return;auto& e=*retouch;e.last=p;if(e.warp){e.warp->append(p);retouchPublish(e.warp->dirty);}else retouchPublish(e.raster->append(p));}
static bool finishRetouch(bool cancel=false){
    if(!retouch)return false;auto e=std::move(retouch);app.doc=e->before;app.brushBefore.reset();app.dragging=app.panning=app.dragChanged=false;app.brushFinishing=false;app.brushEndpointBefore.reset();if(GetCapture()==app.canvas)ReleaseCapture();
    app.pixelMoveBusy=true;
    try{if(!cancel){auto result=std::make_shared<Layer>();auto done=runRetouchTask([e,result](const std::atomic<bool>* stop){*result=e->warp?e->warp->finish(e->before,stop):e->raster->finish(stop);});if(done){auto& old=e->before.layers[e->before.active];bool changed=result->image!=old.image||result->mask!=old.mask;if(changed){auto next=e->before;next.layers[next.active]=*result;validate(next);next.revision=app.nextRevision++;app.history.push(e->before,next,app.tool);app.doc=std::move(next);}else app.notice=std::wstring(tr(L"No pixels changed on the selected layer: "))+old.name+L". "+tr(L"Choose the layer containing the area to retouch.");app.lastBrushEndpoint=BrushEndpoint{e->last,old.id,e->mask};app.lastBrushDocument=app.doc.id;}}
        if(cancel){app.lastBrushEndpoint=e->endpoint;app.lastBrushDocument=e->endpointDocument;}app.pixelMoveBusy=false;sync();requestRender();refreshBrushPointer();UpdateWindow(app.canvas);return true;
    }catch(...){app.pixelMoveBusy=false;app.doc=e->before;app.lastBrushEndpoint=e->endpoint;app.lastBrushDocument=e->endpointDocument;sync();requestRender();throw;}
}
static bool retouchMouseDown(POINT pointer){
    if(!retouchTool())return false;if(app.pixelMoveBusy||retouch)return true;retouchLastInputEvent=0;bool mask=maskSelected();RetouchSettings settings;settings.kind=app.tool==HealingTool?RetouchKind::Healing:smearMode==SmearMode::Blur?RetouchKind::Blur:RetouchKind::Replace;settings.healing=healingMode;
    if(!canRetouch(app.doc,mask,settings.kind,multipleLayers())||(app.tool==SmearTool&&smearMode!=SmearMode::Blur&&!app.active()->image)){app.notice=L"Select one visible pixel layer or a supported enabled mask.";title();return true;}
    app.brushDiameter=std::clamp(int(GetDlgItemInt(app.window,BrushSize,nullptr,FALSE)),1,2000);app.brushHardness=brushHardnessFromField();app.brushOpacity=brushOpacityFromField();settings.diameter=app.brushDiameter;settings.hardness=app.brushHardness;settings.opacity=app.brushOpacity;settings.radius=blurBrushRadius;settings.seed=GetTickCount()^uint32_t(app.nextRevision);
    double x,y;documentPoint(pointer.x,pointer.y,x,y);BrushPoint click{x,y},from=click;bool shift=(GetKeyState(VK_SHIFT)&0x8000)!=0;if(shift&&app.lastBrushDocument==app.doc.id)if(auto previous=shiftBrushStart(app.lastBrushEndpoint,app.active()->id,mask))from=*previous;
    app.notice=retouchNotice();title();auto before=app.doc;auto mode=smearMode;auto output=std::make_shared<std::shared_ptr<RetouchUI>>();app.pixelMoveBusy=true;RetouchPendingInput pending;retouchPending=&pending;SetCapture(app.canvas);
    try{auto done=runRetouchTask([output,before,mask,settings,mode](const std::atomic<bool>* stop){auto state=std::make_shared<RetouchUI>();state->before=before;state->settings=settings;state->mask=mask;state->mode=mode;if(settings.kind==RetouchKind::Replace){state->warp=std::make_unique<RetouchWarp>(before,mode,settings.diameter,settings.hardness,settings.opacity,stop);state->preview=before.layers[before.active];static_cast<Placement&>(state->preview)=Placement{0,0,double(before.width),double(before.height)};state->preview.image=std::make_shared<Image>(*state->warp->image);if(state->preview.mask&&!state->preview.maskPlacement)state->preview.maskPlacement=static_cast<const Placement&>(before.layers[before.active]);}else{state->raster=std::make_unique<RasterRetouch>(before,mask,settings,stop);state->preview=state->raster->working;}*output=std::move(state);});retouchPending=nullptr;app.pixelMoveBusy=false;if(!done||pending.cancelled){if(GetCapture()==app.canvas)ReleaseCapture();refreshRetouchControls();return true;}
        if(!app.display||app.displaySerial!=app.renderSerial){app.display=std::make_shared<Image>(displayedPixels());app.bitmap.Reset();}app.renderer->cancelPending();app.renderFloor=++app.renderSerial;retouch=*output;retouch->endpoint=app.lastBrushEndpoint;retouch->endpointDocument=app.lastBrushDocument;app.brushBefore=before;app.dragging=true;app.dragChanged=false;app.brushInput.begin(from,click,shift,0,app.zoom/app.dpi);retouchAppend(from);if(from.x!=click.x||from.y!=click.y)retouchAppend(click);refreshRetouchControls();refreshBrushPointer();
        for(const auto& sample:pending.points){trackBrushPointer(sample.pointer);if(auto point=app.brushInput.move(sample.document,sample.shift))retouchAppend(*point);}
        if(pending.released||(!app.smoke&&!(GetAsyncKeyState(VK_LBUTTON)&0x8000)))finishRetouch();return true;
    }catch(...){retouchPending=nullptr;app.pixelMoveBusy=false;if(retouch)finishRetouch(true);else if(GetCapture()==app.canvas)ReleaseCapture();throw;}
}
static bool retouchMouseMove(POINT pointer){if(!retouch)return false;double x,y;documentPoint(pointer.x,pointer.y,x,y);if(auto p=app.brushInput.move({x,y},(GetKeyState(VK_SHIFT)&0x8000)!=0))retouchAppend(*p);return true;}
static void cycleToolMode(){
    if(retouch||app.brushBefore||app.dragging)return;
    if(app.tool==ShapeTool){command(CycleShape);return;}
    if(app.tool==HealingTool)healingMode=HealingMode((int(healingMode)+1)%3);
    else if(app.tool==SmearTool)smearMode=SmearMode((int(smearMode)+1)%3);
    else if(app.tool==CloneTool){cloneSettings.allLayers=!cloneSettings.allLayers;refreshCloneControls();}
    else if(app.tool==BrushTool||app.tool==EraseTool){command(app.tool==BrushTool?EraseTool:BrushTool);return;}
    else if(app.tool==GradientTool){app.gradientSettings.shape=app.gradientSettings.shape==GradientShape::Linear?GradientShape::Radial:GradientShape::Linear;refreshGradient();}
    else if(app.tool==MarqueeTool){marquee.shape=marquee.shape==MarqueeShape::Rectangle?MarqueeShape::Ellipse:MarqueeShape::Rectangle;refreshMarquee();}
    else if(app.tool==LassoTool){marquee.lassoKind=marquee.lassoKind==LassoKind::Freehand?LassoKind::Polygonal:LassoKind::Freehand;refreshMarquee();}
    else if(app.tool==WandTool){cancelMarquee();wandObjectMode=!wandObjectMode;refreshWand();}
    if(retouchTool()){app.notice=retouchNotice();title();}refreshRetouchControls();layout();refreshBrushPointer();InvalidateRect(app.canvas,nullptr,FALSE);
}
