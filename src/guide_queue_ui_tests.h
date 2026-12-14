// Regression for 0.34.0: SendMessage skipped the key filter in the application's
// main loop. Post genuine queued messages through its shared dispatcher instead.
{
    auto queue=[&](HWND window,UINT message,WPARAM wp,LPARAM lp){if(!PostMessage(window,message,wp,lp))throw std::runtime_error("Could not post native guide regression message.");};
    auto pump=[&]{MSG message{};int count=0;while(PeekMessage(&message,nullptr,0,0,PM_REMOVE)){if(++count>20000)throw std::runtime_error("Guide regression message queue did not settle.");dispatchEditorMessage(message);}};
    auto postPoint=[&](UINT message,TransformPoint point){queue(app.canvas,message,message==WM_LBUTTONUP?0:MK_LBUTTON,MAKELPARAM(int(std::round(point.x)),int(std::round(point.y))));pump();};
    auto postWorld=[&](UINT message,int x,int y){double ox,oy;canvasOrigin(ox,oy);postPoint(message,{ox+x*app.zoom,oy+y*app.zoom});};
    guideInstall();postPoint(WM_LBUTTONDOWN,{double(app.u(9)),double(app.u(140))});
    check(app.guideEdit&&GetCapture()==app.canvas,"queued left ruler press begins guide through production dispatcher");
    for(UINT code:std::array<UINT,9>{{WM_MOUSEMOVE,WM_LBUTTONUP,WM_PAINT,WM_TIMER,RenderReady,WM_CAPTURECHANGED,WM_KILLFOCUS,WM_CANCELMODE,WM_COMMAND}}){MSG message{};message.hwnd=app.canvas;message.message=code;message.wParam=code==WM_MOUSEMOVE?MK_LBUTTON:0;check(!key(message),"guide keyboard modal never consumes non-keyboard window messages");}
    postWorld(WM_MOUSEMOVE,420,140);check(app.guideEdit&&std::abs(app.guideEdit->guide.position-420)<1/app.zoom&&app.doc.guides.empty(),"queued mouse movement updates guide draft before release");
    InvalidateRect(app.canvas,nullptr,FALSE);queue(app.canvas,WM_PAINT,0,0);pump();check(!GetUpdateRect(app.canvas,nullptr,FALSE),"queued paint redraws guide instead of being swallowed by key filter");
    RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".guide-queue.png",app.window,true);
    postWorld(WM_LBUTTONUP,420,140);check(!app.guideEdit&&GetCapture()!=app.canvas&&app.doc.guides.size()==1&&app.history.canUndo(),"queued left release commits guide and exits capture without Escape");
    auto queuedVertical=app.doc.guides[0];queue(app.window,WM_COMMAND,BrushTool,0);pump();check(app.tool==BrushTool&&!app.guideEdit,"toolbar remains responsive after queued guide release");
    queue(app.canvas,WM_KEYDOWN,'V',0);pump();check(app.tool==MoveTool,"keyboard tool switching works immediately after guide release");
    postPoint(WM_LBUTTONDOWN,{double(app.u(200)),double(app.u(9))});postWorld(WM_MOUSEMOVE,200,280);postWorld(WM_LBUTTONUP,200,280);
    check(!app.guideEdit&&GetCapture()!=app.canvas&&app.doc.guides.size()==2&&app.doc.guides.back().axis==GuideAxis::Horizontal,"queued top ruler drag completes horizontal guide");
    app.history.clear();postWorld(WM_LBUTTONDOWN,420,140);postWorld(WM_MOUSEMOVE,450,140);postWorld(WM_LBUTTONUP,450,140);
    check(!app.guideEdit&&std::abs(app.doc.guides[0].position-450)<1/app.zoom&&samePlacement(app.doc.layers[0],item),"queued existing guide movement finishes without moving image");command(Undo);check(app.doc.guides[0]==queuedVertical&&!app.history.canUndo(),"queued guide movement remains one undo");
    postWorld(WM_LBUTTONDOWN,420,140);postPoint(WM_LBUTTONUP,{double(app.u(200)),double(app.u(9))});check(!app.guideEdit&&app.doc.guides.size()==1,"queued ruler release deletes existing guide and restores normal input");command(Undo);app.history.clear();
    postPoint(WM_LBUTTONDOWN,{double(app.u(9)),double(app.u(140))});postPoint(WM_LBUTTONUP,{double(app.u(9)),double(app.u(150))});check(!app.guideEdit&&app.doc.guides.size()==2&&!app.history.canUndo(),"queued new guide returned to ruler cancels instead of trapping capture");
    postWorld(WM_LBUTTONDOWN,420,140);postWorld(WM_MOUSEMOVE,470,140);queue(app.canvas,WM_KEYDOWN,VK_ESCAPE,0);pump();check(!app.guideEdit&&GetCapture()!=app.canvas&&app.doc.guides[0]==queuedVertical&&!app.history.canUndo(),"queued Escape cancels guide and remains reserved keyboard action");
    postPoint(WM_LBUTTONDOWN,{double(app.u(9)),double(app.u(140))});queue(app.canvas,WM_CANCELMODE,0,0);pump();check(!app.guideEdit&&GetCapture()!=app.canvas&&app.doc.guides.size()==2,"queued cancellation reaches canvas while guide is active");
    postPoint(WM_LBUTTONDOWN,{double(app.u(9)),double(app.u(140))});queue(app.canvas,WM_KILLFOCUS,WPARAM(app.window),0);pump();check(!app.guideEdit&&GetCapture()!=app.canvas,"queued focus loss cancels guide instead of being swallowed");
    check(waitForDisplay(),"queued worker results continue updating native display after guide gestures");
}
