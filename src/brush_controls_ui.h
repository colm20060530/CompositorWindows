// BrushCursorOverlay/EditorCanvas (MIT). Direct2D draws the geometry over a
// retained canvas bitmap; pointer-only updates do not ask the CPU compositor
// to render the document again. No brush image allocation for giant cursors.
static bool brushTool(){return app.tool==BrushTool||app.tool==EraseTool||app.tool==CloneTool||app.tool==HealingTool||app.tool==SmearTool;}
static bool brushSliderID(int id){return id==BrushSizeSlider||id==BrushHardnessSlider||id==BrushOpacitySlider||id==BrushSmoothingSlider;}
struct BrushSliderGeometry {int left=0,right=1,low=0,high=100,center=0;RECT client{},thumb{};};
static BrushSliderGeometry brushSliderGeometry(HWND w){
    BrushSliderGeometry g;GetClientRect(w,&g.client);g.left=app.u(6);g.right=std::max(g.left+1,int(g.client.right)-g.left-1);
    g.low=int(SendMessage(w,TBM_GETRANGEMIN,0,0));g.high=int(SendMessage(w,TBM_GETRANGEMAX,0,0));int position=int(SendMessage(w,TBM_GETPOS,0,0));
    double t=g.high>g.low?std::clamp((position-g.low)/double(g.high-g.low),0.,1.):0.;g.center=g.left+int(std::lround((g.right-g.left)*t));
    int half=app.u(3),height=app.u(12);g.thumb={g.center-half,(g.client.bottom-height)/2,g.center+half+1,(g.client.bottom+height)/2};return g;
}
static int brushSliderPosition(int id){return id==BrushSizeSlider?app.brushDiameter:id==BrushHardnessSlider?int(std::lround(app.brushHardness*10000)):id==BrushOpacitySlider?int(std::lround(app.brushOpacity*10000)):int(std::lround(app.brushSmoothing*100));}
static void refreshBrushSliders(){
    for(int id:{BrushSizeSlider,BrushHardnessSlider,BrushOpacitySlider,BrushSmoothingSlider}){
        auto h=ctl(id);int position=brushSliderPosition(id);if(h&&SendMessage(h,TBM_GETPOS,0,0)!=position)SendMessage(h,TBM_SETPOS,TRUE,position);
    }
}
static std::optional<BrushCircle> currentBrushCircle(){
    if(app.tool==CloneTool&&(GetKeyState(VK_MENU)&0x8000))return {};
    if(app.levelsWindow||selectingColors()||floatingPickerActive()||!brushTool()||navigationPanning()||app.samplingColor||(palettePicking()&&!app.brushTipDrag))return {};
    if(!app.brushTipDrag&&!app.brushHover)return {};
    POINT point=app.brushPointer;
    std::optional<double> hardness;
    if(app.brushTipDrag){point={int(std::lround(app.brushTipDrag->x*app.dpi)),int(std::lround(app.brushTipDrag->y*app.dpi))};if(app.brushTipDrag->hardnessShown)hardness=app.brushHardness;}
    return brushCircle(point.x,point.y,app.brushDiameter,app.zoom,app.dpi,hardness);
}
static void invalidateBrushCircle(const std::optional<BrushCircle>& circle){
    if(!circle||!app.canvas)return;
    // Clip before converting to int: large diameters at 3200% need no bitmap
    // allocation and no overflowing native rectangles.
    RECT client;GetClientRect(app.canvas,&client);double radius=circle->diameter/2+3*app.dpi;
    double l=std::max(0.,circle->x-radius),r=std::min(double(client.right),circle->x+radius);
    double t=std::max(0.,circle->y-radius),b=std::min(double(client.bottom),circle->y+radius);
    if(r<=l||b<=t)return;RECT dirty{LONG(std::floor(l)),LONG(std::floor(t)),LONG(std::ceil(r)),LONG(std::ceil(b))};InvalidateRect(app.canvas,&dirty,FALSE);
}
static void refreshBrushPointer(){
    refreshBrushSliders();
    bool cloneChanged=refreshClonePointer();
    bool wasVisible=app.previousBrushCircle.has_value();auto next=currentBrushCircle();
    bool changed=wasVisible!=next.has_value();
    if(wasVisible&&next){const auto& old=*app.previousBrushCircle;changed=old.x!=next->x||old.y!=next->y||old.diameter!=next->diameter||old.hardness!=next->hardness;}
    if(changed){invalidateBrushCircle(app.previousBrushCircle);invalidateBrushCircle(next);app.previousBrushCircle=next;}
    // Transform handles have priority over the Move tool's generic cursor.
    // WM_MOUSEMOVE follows WM_SETCURSOR and must not overwrite its resize cue.
    if(app.brushHover||app.brushTipDrag){if(!navigationCursor()&&!floatingPickerCursor()&&!typeCursor(app.brushPointer)&&!gradientCursor(app.brushPointer)&&!handleCursor(app.brushPointer)&&!cropCursor(app.brushPointer))SetCursor(next?nullptr:LoadCursor(nullptr,app.tool==MoveTool?IDC_SIZEALL:IDC_CROSS));}
    else if(wasVisible)SetCursor(LoadCursor(nullptr,GetCapture()==app.canvas&&brushTool()?IDC_CROSS:IDC_ARROW));
    if((changed||cloneChanged)&&!app.brushBefore&&!app.dragging&&!app.samplingColor&&!app.panning){auto now=GetTickCount64();if(now-app.lastCursorPaint>=16){app.lastCursorPaint=now;UpdateWindow(app.canvas);}}
}
static void setBrushParameter(int field,double value,bool updateText){
    double low=field==BrushSize||field==BrushOpacity?1:0,high=field==BrushSize?2000:100;value=std::clamp(value,low,high);int n=int(std::lround(value));
    if(field==BrushSize)app.brushDiameter=n;else if(field==BrushHardness)app.brushHardness=value/100.;else if(field==BrushOpacity)app.brushOpacity=value/100.;else app.brushSmoothing=value;
    if(updateText){bool updating=app.updating;app.updating=true;auto caption=std::to_wstring(n);if(text(ctl(field))!=caption)set(field,caption);app.updating=updating;}
    refreshBrushPointer();
}
// BrushControls.swift / NumericScrub.swift: the four labels can adjust their
// adjacent values without touching the canvas or creating an undo step.
struct BrushLabelScrub {HWND window=nullptr;int field=0,startX=0;double value=0;};
static BrushLabelScrub brushLabelScrub;
static int brushLabelField(int id){return id==1001?BrushSize:id==1014?BrushHardness:id==1011?BrushOpacity:id==1013?BrushSmoothing:0;}
static double brushParameterValue(int id){return id==BrushSize?app.brushDiameter:id==BrushHardness?app.brushHardness*100:id==BrushOpacity?app.brushOpacity*100:app.brushSmoothing;}
static void finishBrushLabelScrub(bool cancel){
    auto drag=brushLabelScrub;if(!drag.window)return;brushLabelScrub={};if(cancel)setBrushParameter(drag.field,drag.value,true);if(GetCapture()==drag.window)ReleaseCapture();
}
static LRESULT CALLBACK BrushLabelProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    int field=brushLabelField(GetDlgCtrlID(w));bool enabled=(app.tool==BrushTool||app.tool==EraseTool||(app.tool==CloneTool&&field!=BrushSmoothing))&&field&&IsWindowEnabled(ctl(field))&&!app.brushBefore;
    if(enabled&&m==WM_SETCURSOR){SetCursor(LoadCursor(nullptr,IDC_SIZEWE));return TRUE;}
    if(enabled&&m==WM_LBUTTONDOWN){SetFocus(w);brushLabelScrub={w,field,GET_X_LPARAM(lp),brushParameterValue(field)};SetCapture(w);return 0;}
    if(brushLabelScrub.window==w&&m==WM_MOUSEMOVE){setBrushParameter(field,brushLabelScrub.value+(GET_X_LPARAM(lp)-brushLabelScrub.startX)/app.dpi,true);return 0;}
    if(brushLabelScrub.window==w&&m==WM_LBUTTONUP){setBrushParameter(field,brushLabelScrub.value+(GET_X_LPARAM(lp)-brushLabelScrub.startX)/app.dpi,true);finishBrushLabelScrub(false);return 0;}
    if(brushLabelScrub.window==w&&(m==WM_CAPTURECHANGED||m==WM_CANCELMODE||m==WM_KILLFOCUS)){finishBrushLabelScrub(false);return 0;}
    return DefSubclassProc(w,m,wp,lp);
}
static bool brushParameterKey(MSG& msg){
    if(msg.message!=WM_KEYDOWN)return false;
    if(brushLabelScrub.window&&msg.wParam==VK_ESCAPE){finishBrushLabelScrub(true);SetFocus(app.canvas);return true;}
    int id=GetDlgCtrlID(GetFocus());if((app.tool!=BrushTool&&app.tool!=EraseTool&&app.tool!=CloneTool)||(id!=BrushSize&&id!=BrushHardness&&id!=BrushOpacity&&id!=BrushSmoothing)||(app.tool==CloneTool&&id==BrushSmoothing)||app.brushBefore)return false;
    if((msg.wParam!=VK_UP&&msg.wParam!=VK_DOWN)||(GetKeyState(VK_CONTROL)&0x8000)||(GetKeyState(VK_MENU)&0x8000))return false;
    double step=(GetKeyState(VK_SHIFT)&0x8000)?10:1;setBrushParameter(id,brushParameterValue(id)+(msg.wParam==VK_UP?step:-step),true);SendMessage(ctl(id),EM_SETSEL,0,-1);return true;
}
static bool brushParameterField(int id,int event){
    if((app.tool!=BrushTool&&app.tool!=EraseTool&&app.tool!=CloneTool)||(id!=BrushSize&&id!=BrushHardness&&id!=BrushOpacity&&id!=BrushSmoothing)||(app.tool==CloneTool&&id==BrushSmoothing))return false;
    if(event!=EN_CHANGE&&event!=EN_KILLFOCUS)return false;BOOL valid=FALSE;auto n=GetDlgItemInt(app.window,id,&valid,FALSE);
    bool presentationOnly=event==EN_KILLFOCUS||GetFocus()!=ctl(id);
    if(valid&&presentationOnly&&id==BrushHardness&&n==unsigned(std::lround(app.brushHardness*100))){refreshBrushSliders();return true;}
    if(valid&&presentationOnly&&id==BrushOpacity&&n==unsigned(std::lround(app.brushOpacity*100))){refreshBrushSliders();return true;}
    if(valid&&n<=2000)setBrushParameter(id,int(n),event==EN_KILLFOCUS);
    else if(event==EN_KILLFOCUS){int old=id==BrushSize?app.brushDiameter:id==BrushHardness?int(std::lround(app.brushHardness*100)):id==BrushOpacity?int(std::lround(app.brushOpacity*100)):int(app.brushSmoothing);setBrushParameter(id,old,true);}
    return true;
}
static bool brushParameterScroll(HWND h){
    int id=GetDlgCtrlID(h);if(!brushSliderID(id))return false;if(app.updating)return true;
    int field=id==BrushSizeSlider?BrushSize:id==BrushHardnessSlider?BrushHardness:id==BrushOpacitySlider?BrushOpacity:BrushSmoothing;
    double position=double(SendMessage(h,TBM_GETPOS,0,0));setBrushParameter(field,id==BrushSizeSlider?position:position/100.,true);return true;
}
struct BrushSliderDrag {HWND window=nullptr;int original=0,offset=0;};
static BrushSliderDrag brushSliderDrag;
static void updateBrushSliderDrag(HWND w,int x){
    auto g=brushSliderGeometry(w);double t=std::clamp((x-brushSliderDrag.offset-g.left)/double(g.right-g.left),0.,1.);int position=int(std::lround(g.low+(g.high-g.low)*t));
    SendMessage(w,TBM_SETPOS,FALSE,position);SendMessage(GetParent(w),WM_HSCROLL,MAKEWPARAM(TB_THUMBTRACK,position),LPARAM(w));
    InvalidateRect(w,nullptr,FALSE);UpdateWindow(w);
}
static bool brushSliderMessage(HWND w,UINT message,WPARAM wp,LPARAM lp){
    if(!brushSliderID(GetDlgCtrlID(w)))return false;
    if(message==WM_LBUTTONDOWN||message==WM_LBUTTONDBLCLK){
        SetFocus(w);auto g=brushSliderGeometry(w);POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        bool hitThumb=PtInRect(&g.thumb,p)!=FALSE;brushSliderDrag={w,int(SendMessage(w,TBM_GETPOS,0,0)),hitThumb?int(p.x-g.center):0};SetCapture(w);
        if(!hitThumb)updateBrushSliderDrag(w,p.x);else{InvalidateRect(w,nullptr,FALSE);UpdateWindow(w);}return true;
    }
    if(brushSliderDrag.window!=w)return false;
    if(message==WM_MOUSEMOVE){if(GetCapture()==w)updateBrushSliderDrag(w,GET_X_LPARAM(lp));return true;}
    if(message==WM_LBUTTONUP){updateBrushSliderDrag(w,GET_X_LPARAM(lp));brushSliderDrag={};if(GetCapture()==w)ReleaseCapture();SendMessage(GetParent(w),WM_HSCROLL,TB_ENDTRACK,LPARAM(w));return true;}
    if(message==WM_KEYDOWN&&wp==VK_ESCAPE){SendMessage(w,TBM_SETPOS,TRUE,brushSliderDrag.original);brushParameterScroll(w);brushSliderDrag={};if(GetCapture()==w)ReleaseCapture();return true;}
    if(message==WM_CANCELMODE||message==WM_CAPTURECHANGED||message==WM_KILLFOCUS){brushSliderDrag={};if(GetCapture()==w)ReleaseCapture();}
    return false;
}
static void trackBrushPointer(POINT point){
    app.brushPointer=point;RECT client;GetClientRect(app.canvas,&client);app.brushHover=PtInRect(&client,point)!=FALSE;
    TRACKMOUSEEVENT tracking{sizeof(tracking),TME_LEAVE,app.canvas,0};TrackMouseEvent(&tracking);refreshBrushPointer();
}
static double brushOpacityFromField(){
    // The field rounds to whole percent, but slider/scrub values can retain
    // fractional precision. Only replace the model when the text was edited.
    if(text(ctl(BrushOpacity))==std::to_wstring(int(std::lround(app.brushOpacity*100))))return app.brushOpacity;
    BOOL valid=FALSE;auto n=GetDlgItemInt(app.window,BrushOpacity,&valid,FALSE);return valid?std::clamp(int(n),1,100)/100.:std::clamp(app.brushOpacity,.01,1.);
}
static double brushHardnessFromField(){
    // Right drag keeps the source fractional value. Its rounded percentage
    // label is presentation, so do not quantize it on the next press/stroke.
    if(text(ctl(BrushHardness))==std::to_wstring(int(std::lround(app.brushHardness*100))))return app.brushHardness;
    return std::clamp(int(GetDlgItemInt(app.window,BrushHardness,nullptr,FALSE)),0,100)/100.;
}
static void updateBrushTip(POINT point,bool shift){
    if(!app.brushTipDrag)return;app.brushPointer=point;
    auto values=app.brushTipDrag->move(point.x/app.dpi,shift,app.zoom/app.dpi);
    app.brushDiameter=values.diameter;app.brushHardness=values.hardness;
    auto size=std::to_wstring(app.brushDiameter),hard=std::to_wstring(int(std::lround(app.brushHardness*100)));
    if(text(ctl(BrushSize))!=size)set(BrushSize,size);if(text(ctl(BrushHardness))!=hard)set(BrushHardness,hard);
    refreshBrushPointer();
}
static void finishBrushTip(bool cancel=false,bool restorePointer=false){
    if(!app.brushTipDrag)return;
    POINT anchor{int(std::lround(app.brushTipDrag->x*app.dpi)),int(std::lround(app.brushTipDrag->y*app.dpi))};
    bool alignPointer=restorePointer&&GetCapture()==app.canvas&&GetFocus()==app.canvas;
    if(cancel){app.brushDiameter=app.brushTipDrag->diameter;app.brushHardness=app.brushTipDrag->hardness;set(BrushSize,std::to_wstring(app.brushDiameter));set(BrushHardness,std::to_wstring(int(std::lround(app.brushHardness*100))));}
    app.brushTipDrag.reset();
    // The circle is anchored during adjustment. Returning the hidden native
    // pointer to that same point prevents a release jump and keeps the next
    // actual paint hit at the visible center. Never warp on focus/capture loss.
    if(alignPointer){POINT screen=anchor;if(ClientToScreen(app.canvas,&screen)&&SetCursorPos(screen.x,screen.y)){POINT actual;if(GetCursorPos(&actual)&&ScreenToClient(app.canvas,&actual))app.brushPointer=actual;}}
    if(GetCapture()==app.canvas)ReleaseCapture();
    RECT client;GetClientRect(app.canvas,&client);app.brushHover=PtInRect(&client,app.brushPointer)!=FALSE;refreshBrushPointer();
}
static void beginBrushTip(POINT point,bool shift){
    if(!brushTool()||app.brushBefore||app.dragging||app.panning||app.samplingColor||app.brushTipDrag)return;
    app.brushDiameter=std::clamp(int(GetDlgItemInt(app.window,BrushSize,nullptr,FALSE)),1,2000);
    app.brushHardness=brushHardnessFromField();
    set(BrushSize,std::to_wstring(app.brushDiameter));set(BrushHardness,std::to_wstring(int(std::lround(app.brushHardness*100))));
    app.brushTipDrag=BrushTipDrag{point.x/app.dpi,point.y/app.dpi,app.brushDiameter,app.brushHardness,shift};
    app.brushPointer=point;app.brushHover=true;SetFocus(app.canvas);SetCapture(app.canvas);refreshBrushPointer();
}
static void drawBrushCircle(ID2D1RenderTarget* target,ID2D1SolidColorBrush* brush){
    auto circle=currentBrushCircle();if(!circle)return;
    auto draw=[&](double radius,bool dashed){
        auto ellipse=D2D1::Ellipse(D2D1::Point2F(float(circle->x),float(circle->y)),float(radius),float(radius));
        brush->SetColor(D2D1::ColorF(1.f,1.f,1.f));target->DrawEllipse(ellipse,brush,2.5f*app.dpi,dashed?app.brushWhiteDash.Get():nullptr);
        brush->SetColor(D2D1::ColorF(0.f,0.f,0.f));target->DrawEllipse(ellipse,brush,app.dpi,dashed?app.brushBlackDash.Get():nullptr);
    };
    draw(circle->diameter/2,false);
    if(circle->hardness&&*circle->hardness>0){
        if(!app.brushWhiteDash){auto style=D2D1::StrokeStyleProperties();style.dashStyle=D2D1_DASH_STYLE_CUSTOM;float white[]={1.6f,1.2f},black[]={4.f,3.f};app.factory->CreateStrokeStyle(style,white,2,&app.brushWhiteDash);app.factory->CreateStrokeStyle(style,black,2,&app.brushBlackDash);}
        draw(circle->diameter*(*circle->hardness)/2,true);
    }
}
