// EditorCanvas.swift: Command/Option become Ctrl/Alt on Windows.
static bool pixelSuppressAlt=false;
static void cancelPixelDrag(){
    if(!app.pixelMove)return;app.pixelMove.reset();if(GetCapture()==app.canvas)ReleaseCapture();requestRender();app.notice=L"Pixel move canceled";title();
}
static bool preparePixelDrag(bool duplicate){
    if(app.pixelMoveBusy||app.pixelMove||app.brushBefore||marquee.drag||marquee.lassoDraft||crop.rect)return false;
    if(!canMovePixels(app.doc,maskSelected(),multipleLayers())){app.notice=L"Select one visible image layer and its pixels to move a selection.";title();return false;}
    auto before=app.doc;auto prepared=std::make_shared<std::shared_ptr<const PixelMove>>();app.pixelMoveBusy=true;
    try {auto done=runWandTask(0,0,{},{},[before,duplicate,prepared](const std::atomic<bool>* cancel){*prepared=beginPixelMove(before,duplicate,false,false,cancel);return PixelSelectionPtr{};});app.pixelMoveBusy=false;if(!done||!*prepared)return false;app.pixelMove=*prepared;app.pixelMoveX=app.pixelMoveY=0;return true;}
    catch(...){app.pixelMoveBusy=false;throw;}
}
static bool beginPixelDrag(POINT point){
    if(!pixelSelectionTool()||marquee.lassoDraft||!(GetKeyState(VK_CONTROL)&0x8000))return false;
    double x,y;documentPoint(point.x,point.y,x,y);if(!app.doc.pixelSelection||!app.doc.pixelSelection->contains(x,y))return false;
    bool duplicate=(GetKeyState(VK_MENU)&0x8000)!=0;if(duplicate)pixelSuppressAlt=true;
    if(preparePixelDrag(duplicate)){
        // A slow preparation may have consumed mouse-up during its background wait.
        // Do not acquire capture after the real user's button was released.
        if(!app.smoke&&!(GetAsyncKeyState(VK_LBUTTON)&0x8000)){app.pixelMove.reset();return true;}
        app.pixelStartX=x;app.pixelStartY=y;app.pixelPointer=point;SetFocus(app.canvas);SetCapture(app.canvas);app.notice=duplicate?L"Duplicate pixels: drag; Shift constrains; Esc cancels.":L"Move pixels: drag; Shift constrains; Esc cancels.";title();}
    return true; // A refused pixel move must never start an outline edit.
}
static void updatePixelDrag(POINT point){
    if(!app.pixelMove)return;app.pixelPointer=point;double x,y;documentPoint(point.x,point.y,x,y);x-=app.pixelStartX;y-=app.pixelStartY;
    if(GetKeyState(VK_SHIFT)&0x8000){if(std::abs(x)>=std::abs(y))y=0;else x=0;}
    if(!std::isfinite(x)||!std::isfinite(y)||std::abs(x)>1000000||std::abs(y)>1000000)throw std::runtime_error("Invalid pixel move offset.");
    int dx=int(std::round(x)),dy=int(std::round(y));if(dx==app.pixelMoveX&&dy==app.pixelMoveY)return;
    app.pixelMoveX=dx;app.pixelMoveY=dy;requestRender(true);InvalidateRect(app.canvas,nullptr,FALSE);
}
static void commitPixelDrag(){
    if(!app.pixelMove)return;auto move=std::move(app.pixelMove);int dx=app.pixelMoveX,dy=app.pixelMoveY;
    // Clear transient state BEFORE releasing capture / entering a background task.
    if(GetCapture()==app.canvas)ReleaseCapture();app.renderer->cancelPending();app.renderFloor=++app.renderSerial;
    if(!dx&&!dy){requestRender();app.notice=L"Ready";title();return;}
    app.pixelMoveBusy=true;auto result=std::make_shared<Document>();
    try {auto done=runWandTask(0,0,{},{},[move,dx,dy,result](const std::atomic<bool>* cancel){*result=movedPixels(*move,dx,dy,true,cancel);return PixelSelectionPtr{};});app.pixelMoveBusy=false;
        if(done&&app.doc.id==move->before.id&&app.doc.revision==move->before.revision){app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();auto selected=app.selection;commit(std::move(*result),std::move(selected));app.notice=move->duplicate?L"Pixels duplicated":L"Pixels moved";title();}else requestRender();
    }catch(...){app.pixelMoveBusy=false;requestRender();throw;}
}
static void finishPixelDrag(POINT point){if(!app.pixelMove)return;updatePixelDrag(point);commitPixelDrag();}
static bool pixelDragKey(MSG& msg){
    bool down=msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN,up=msg.message==WM_KEYUP||msg.message==WM_SYSKEYUP;if(!down&&!up)return false;
    if(up&&msg.wParam==VK_MENU&&pixelSuppressAlt){pixelSuppressAlt=false;return true;}
    if(app.pixelMoveBusy)return true;if(!app.pixelMove)return false;
    if(down&&msg.wParam==VK_ESCAPE)cancelPixelDrag();else if(msg.wParam==VK_SHIFT)updatePixelDrag(app.pixelPointer);
    return true;
}
static bool nudgePixelsKey(int k){
    if(k<VK_LEFT||k>VK_DOWN||!(GetKeyState(VK_CONTROL)&0x8000)||(GetKeyState(VK_MENU)&0x8000)||(GetKeyState(VK_LWIN)&0x8000)||(GetKeyState(VK_RWIN)&0x8000))return false;
    if(GetFocus()!=app.canvas&&GetFocus()!=app.window)return false;if(!app.doc.pixelSelection||marquee.lassoDraft||marquee.drag||app.brushBefore||crop.rect)return false;
    finishVisibility();finishOpacity();if(preparePixelDrag(false)){int step=(GetKeyState(VK_SHIFT)&0x8000)?10:1;app.pixelMoveX=k==VK_LEFT?-step:k==VK_RIGHT?step:0;app.pixelMoveY=k==VK_UP?-step:k==VK_DOWN?step:0;commitPixelDrag();}return true;
}
