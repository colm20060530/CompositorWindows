// NavigationToolHeader / CanvasViewport / EditorCanvas: native translation of
// source Hand, temporary Space-pan, click zoom and anchored scrub zoom.
struct NavigationUI {
    enum Gesture {None,LeftPan,MiddlePan,Zoom,Percent} gesture=None;
    bool space=false,moved=false,composing=false;std::wstring displayedText;
    POINT start{};double initialZoom=1,initialX=0,initialY=0;
    std::array<HCURSOR,4> cursors{};float cursorDpi=0;
} navigation;
static bool navigationPanning(){return navigation.space||app.panning;}
static bool navigationTool(){return app.tool==HandTool||app.tool==ZoomTool;}
static void refreshNavigation(){
    if(!ctl(NavigationZoom))return;
    if(GetFocus()!=ctl(NavigationZoom)&&!navigation.composing){auto label=zoomPercentText(app.zoom);navigation.displayedText=label;if(text(ctl(NavigationZoom))!=label)set(NavigationZoom,label);}
}
static HCURSOR navigationCursorImage(int kind){
    if(navigation.cursorDpi!=app.dpi){SetCursor(LoadCursor(nullptr,IDC_ARROW));for(auto& cursor:navigation.cursors){if(cursor)DestroyCursor(cursor);cursor=nullptr;}navigation.cursorDpi=app.dpi;}
    auto& cursor=navigation.cursors[size_t(kind)];if(cursor)return cursor;
    int n=app.u(32);auto dc=CreateCompatibleDC(nullptr);auto mask=CreateBitmap(n,n*2,1,1,nullptr);auto old=SelectObject(dc,mask);PatBlt(dc,0,0,n,n,WHITENESS);PatBlt(dc,0,n,n,n,BLACKNESS);
    auto stroke=[&](int offset,int width,COLORREF color){auto pen=CreatePen(PS_SOLID,app.u(width),color);auto previous=SelectObject(dc,pen);auto brush=SelectObject(dc,GetStockObject(NULL_BRUSH));
        auto line=[&](int a,int b,int c,int d){MoveToEx(dc,app.u(a),offset+app.u(b),nullptr);LineTo(dc,app.u(c),offset+app.u(d));};
        if(kind>=2){Ellipse(dc,app.u(4),offset+app.u(3),app.u(22),offset+app.u(21));line(20,19,28,27);line(8,12,18,12);if(kind==2)line(13,7,13,17);}
        else {const POINT open[]={{8,18},{5,14},{5,11},{7,10},{11,14},{10,5},{11,3},{13,3},{14,12},{14,3},{16,2},{18,3},{18,12},{19,5},{21,4},{23,6},{22,14},{24,9},{26,9},{27,11},{25,21},{22,27},{13,27},{8,18}};const POINT closed[]={{8,17},{6,13},{7,10},{10,10},{10,8},{14,7},{17,8},{20,8},{23,10},{25,13},{24,22},{21,26},{13,26},{9,22},{8,17}};
            std::vector<POINT> points;auto source=kind==0?open:closed;size_t count=kind==0?std::size(open):std::size(closed);for(size_t i=0;i<count;++i)points.push_back({app.u(source[i].x),offset+app.u(source[i].y)});Polyline(dc,points.data(),int(points.size()));}
        SelectObject(dc,brush);SelectObject(dc,previous);DeleteObject(pen);
    };
    stroke(0,4,RGB(0,0,0));stroke(n,2,RGB(255,255,255));SelectObject(dc,old);DeleteDC(dc);
    ICONINFO info{};info.fIcon=FALSE;info.xHotspot=app.u(kind>=2?13:16);info.yHotspot=app.u(kind>=2?12:16);info.hbmMask=mask;cursor=HCURSOR(CreateIconIndirect(&info));DeleteObject(mask);return cursor?cursor:LoadCursor(nullptr,IDC_HAND);
}
static bool navigationCursor(){
    if(navigation.gesture==NavigationUI::Percent){SetCursor(LoadCursor(nullptr,IDC_SIZEWE));return true;}
    if(app.panning){SetCursor(navigationCursorImage(1));return true;}
    if(floatingPickerActive()&&!navigation.space&&navigation.gesture==NavigationUI::None)return false;
    if(navigation.space||app.tool==HandTool){SetCursor(navigationCursorImage(0));return true;}
    if(app.tool==ZoomTool){SetCursor(navigationCursorImage((GetKeyState(VK_MENU)&0x8000)?3:2));return true;}return false;
}
static bool navigationBlocked(){return app.pixelMoveBusy||app.pixelMove||app.brushBefore||app.dragging||app.brushFinishing||retouch||app.shapeDraft||app.guideEdit||app.brushTipDrag||app.handleEdit&&app.handleEdit->drag||crop.drag||marquee.drag||marquee.lassoPressed;}
static void endNavigation(bool clearSpace=false){
    const bool active=navigation.gesture!=NavigationUI::None;navigation.gesture=NavigationUI::None;app.panning=false;if(clearSpace)navigation.space=false;
    if(active&&(GetCapture()==app.canvas||GetCapture()==ctl(NavigationUnit)))ReleaseCapture();refreshBrushPointer();navigationCursor();refreshNavigation();
}
static bool beginNavigation(POINT point,bool middle=false){
    if(!middle&&!navigation.space&&!navigationTool())return false;
    if(navigationBlocked()||navigation.gesture!=NavigationUI::None)return true;
    if((rangeEdit||floatingPickerActive())&&!navigation.space&&!middle)return false;
    finishColorSampling();SetFocus(app.canvas);navigation.start=point;navigation.initialZoom=app.zoom;navigation.initialX=app.panX;navigation.initialY=app.panY;navigation.moved=false;
    navigation.gesture=middle?NavigationUI::MiddlePan:navigation.space||app.tool==HandTool?NavigationUI::LeftPan:NavigationUI::Zoom;
    app.panning=navigation.gesture!=NavigationUI::Zoom;if(app.panning)app.autoFit=false;SetCapture(app.canvas);trackBrushPointer(point);navigationCursor();return true;
}
static bool moveNavigation(POINT point){
    if(navigation.gesture==NavigationUI::None||navigation.gesture==NavigationUI::Percent)return false;
    if(app.panning){app.panX=navigation.initialX+point.x-navigation.start.x;app.panY=navigation.initialY+point.y-navigation.start.y;InvalidateRect(app.canvas,nullptr,FALSE);}
    else {double delta=(point.x-navigation.start.x)/app.dpi;if(std::abs(delta)>=3)navigation.moved=true;if(navigation.moved)setNavigationZoom(scrubZoom(navigation.initialZoom,delta),navigation.start);}
    trackBrushPointer(point);navigationCursor();return true;
}
static bool releaseNavigation(POINT point,bool middle=false){
    if(navigation.gesture==NavigationUI::None||navigation.gesture==NavigationUI::Percent)return false;
    if(middle!=(navigation.gesture==NavigationUI::MiddlePan))return true;
    moveNavigation(point);if(navigation.gesture==NavigationUI::Zoom&&!navigation.moved)setNavigationZoom(app.zoom*((GetKeyState(VK_MENU)&0x8000)?.5:2),navigation.start);
    endNavigation();return true;
}
static void applyNavigationPercent(){if(navigation.composing)return;auto typed=text(ctl(NavigationZoom));auto zoom=zoomPercent(typed);if(typed!=navigation.displayedText&&zoom&&!navigationBlocked())setNavigationZoom(*zoom);navigation.displayedText=zoomPercentText(app.zoom);set(NavigationZoom,navigation.displayedText);}
static bool navigationKey(MSG& msg){
    bool down=msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN,up=msg.message==WM_KEYUP||msg.message==WM_SYSKEYUP;
    if(!down&&!up)return false;
    if(GetFocus()==ctl(NavigationZoom)){
        if(navigation.composing)return false;
        if(down&&(msg.wParam==VK_RETURN||msg.wParam==VK_ESCAPE)){SetFocus(app.canvas);return true;}
        if(down&&(msg.wParam==VK_UP||msg.wParam==VK_DOWN)){double value=zoomPercent(text(ctl(NavigationZoom))).value_or(app.zoom)*100;value+=(msg.wParam==VK_UP?1:-1)*((GetKeyState(VK_SHIFT)&0x8000)?10:1);setNavigationZoom(navigationZoom(value/100));navigation.displayedText=zoomPercentText(app.zoom);set(NavigationZoom,navigation.displayedText);SendMessage(ctl(NavigationZoom),EM_SETSEL,0,-1);return true;}return false;
    }
    if(msg.wParam==VK_SPACE){
        if(up&&navigation.space){navigation.space=false;refreshBrushPointer();return true;}
        if(down&&GetFocus()==app.canvas&&!(GetKeyState(VK_CONTROL)&0x8000)&&!(GetKeyState(VK_MENU)&0x8000)&&!navigationBlocked()) {navigation.space=true;refreshBrushPointer();return true;}
    }
    if(navigation.gesture!=NavigationUI::None){if(down&&msg.wParam==VK_ESCAPE)endNavigation(true);return true;}
    if(msg.wParam==VK_MENU&&GetFocus()==app.canvas&&app.tool==ZoomTool){navigationCursor();return true;}
    return false;
}
static LRESULT CALLBACK navigationControlProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(m==WM_IME_STARTCOMPOSITION)navigation.composing=true;if(m==WM_IME_ENDCOMPOSITION)navigation.composing=false;
    if(w==ctl(NavigationUnit)){
        if(m==WM_SETCURSOR){SetCursor(LoadCursor(nullptr,IDC_SIZEWE));return TRUE;}
        if(m==WM_LBUTTONDOWN&&!navigationBlocked()){SetFocus(app.canvas);navigation.gesture=NavigationUI::Percent;GetCursorPos(&navigation.start);navigation.initialZoom=app.zoom;SetCapture(w);return 0;}
        if(m==WM_MOUSEMOVE&&navigation.gesture==NavigationUI::Percent){POINT p;GetCursorPos(&p);setNavigationZoom(navigationZoom(navigation.initialZoom+(p.x-navigation.start.x)/app.dpi/100.));return 0;}
        if((m==WM_LBUTTONUP||m==WM_CAPTURECHANGED||m==WM_CANCELMODE||m==WM_KILLFOCUS)&&navigation.gesture==NavigationUI::Percent){endNavigation();return 0;}
    }
    return DefSubclassProc(w,m,wp,lp);
}

// Adjustment panels keep canvas sampling, but Space takes priority for panning.
static std::optional<LRESULT> navigationPanelMessage(HWND,UINT message,WPARAM buttons,LPARAM position,bool allowTools){
    POINT point{GET_X_LPARAM(position),GET_Y_LPARAM(position)};
    if(message==WM_CANCELMODE||message==WM_KILLFOCUS||message==WM_CAPTURECHANGED){endNavigation(message!=WM_CAPTURECHANGED);return {};}
    if(message==WM_MOUSEMOVE&&moveNavigation(point))return 0;
    if(message==WM_LBUTTONUP&&releaseNavigation(point))return 0;
    if((message==WM_LBUTTONDOWN||message==WM_LBUTTONDBLCLK)&&(navigation.space||allowTools)&&beginNavigation(point))return 0;
    if((message==WM_SETCURSOR||message==WM_MOUSEMOVE&&!app.panning)&&(navigation.space||allowTools)&&navigationCursor()){if(message==WM_MOUSEMOVE)trackBrushPointer(point);return message==WM_SETCURSOR?TRUE:0;}
    (void)buttons;return {};
}
