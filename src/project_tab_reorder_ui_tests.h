{
    const HWND strip=ctl(1000);
    workspacePark();
    auto originalTabs=std::move(projectTabs);
    const auto originalActive=workspaceActive;
    projectTabs.clear();
    ProjectTab first;
    first.parked=std::make_unique<EditorSessionState>();
    first.parked->doc.id=newID();
    projectTabs.push_back(std::move(first));
    workspaceRestore(0);
    Document blank;
    blank.width=32;
    blank.height=24;
    for(size_t i=0;i<12;++i){
        blank.id=newID();
        workspaceInstall(blank,{},true,false);
    }
    workspaceSelect(0);
    projectTabGeometry(strip);
    check(!projectHidden.empty()&&projectTabHits.size()>=2&&projectTabHits.front().index==0,
        "tab drag fixture shows the active first project, a background project and overflow");
    auto order=[&]{
        std::vector<std::string> ids;
        for(size_t i=0;i<projectTabs.size();++i)ids.push_back(workspaceState(i).sessionID);
        return ids;
    };
    const auto initialOrder=order();
    const auto hidden=projectHidden;
    const RECT overflow=projectOverflow;
    const auto source=projectTabHits.back();
    const auto draggedSession=workspaceState(source.index).sessionID;
    const auto draggedRevision=workspaceState(source.index).doc.revision;
    const POINT down{source.bounds.left+app.u(10),app.u(12)};
    auto send=[&](UINT event,LONG x){
        SendMessage(strip,event,event==WM_LBUTTONUP?0:MK_LBUTTON,MAKELPARAM(x,down.y));
    };
    send(WM_LBUTTONDOWN,down.x);
    check(app.sessionID!=draggedSession&&GetCapture()==strip,"pressing a background tab captures input before activation");
    send(WM_MOUSEMOVE,down.x-GetSystemMetrics(SM_CXDRAG)-2);
    check(app.sessionID==draggedSession&&GetCapture()==strip&&projectTabsGesture.dragging(),
        "crossing drag threshold activates the grabbed tab while keeping capture");
    auto bg=[&](LONG x){
        HDC screen=GetDC(strip);
        HDC dc=CreateCompatibleDC(screen);
        RECT client{};
        GetClientRect(strip,&client);
        HBITMAP bitmap=CreateCompatibleBitmap(screen,client.right,client.bottom);
        auto old=SelectObject(dc,bitmap);
        SendMessage(strip,WM_PRINTCLIENT,WPARAM(dc),0);
        const auto color=GetPixel(dc,x,1);
        SelectObject(dc,old);
        DeleteObject(bitmap);
        DeleteDC(dc);
        ReleaseDC(strip,screen);
        return color;
    };
    check(projectTabsGesture.left==source.bounds.left-GetSystemMetrics(SM_CXDRAG)-2&&
        bg(projectTabsGesture.left+1)==RGB(57,78,100),
        "dragged tab draws in front at the pointer-relative position before release");
    send(WM_MOUSEMOVE,-100);
    const LONG left=projectTabsGesture.minLeft;
    check(projectTabsGesture.slot==0&&projectTabsGesture.left==left&&bg(left+1)==RGB(57,78,100)&&
        bg(left+(source.bounds.right-source.bounds.left)+app.u(6)+1)==RGB(48,48,48),
        "left edge clamps dragged tab and shifts the first neighbor into its new slot");
    check(order()==initialOrder&&projectHidden==hidden&&EqualRect(&projectOverflow,&overflow)&&
        bg(overflow.left+1)==RGB(54,54,54),"held drag keeps document order and overflow button stable");
    MSG escape{};
    escape.message=WM_KEYDOWN;
    escape.wParam=VK_ESCAPE;
    check(key(escape),"editor routes Escape to the captured tab strip");
    send(WM_LBUTTONUP,-100);
    check(order()==initialOrder&&app.sessionID==draggedSession&&GetCapture()!=strip,
        "Escape leaves the grabbed document active and ignores the eventual release");

    workspaceSelect(0);
    projectTabGeometry(strip);
    send(WM_LBUTTONDBLCLK,down.x);
    send(WM_MOUSEMOVE,-100);
    check(GetCapture()==strip&&projectTabsGesture.dragging(),
        "immediate second press reported as a native double click can start another drag");
    SetCapture(app.canvas);
    ReleaseCapture();
    send(WM_LBUTTONUP,-100);
    check(order()==initialOrder&&!projectTabsGesture.dragging(),"losing capture prevents a stale drop");
    workspaceSelect(0);
    projectTabGeometry(strip);
    send(WM_LBUTTONDOWN,down.x);
    send(WM_MOUSEMOVE,-100);
    RECT window{};
    GetWindowRect(strip,&window);
    SetWindowPos(strip,nullptr,0,0,window.right-window.left-1,window.bottom-window.top,
        SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOZORDER);
    send(WM_LBUTTONUP,-100);
    check(order()==initialOrder&&GetCapture()!=strip,"changing strip size cancels the pending reorder safely");
    layout();

    workspaceSelect(0);
    projectTabGeometry(strip);
    send(WM_LBUTTONDOWN,down.x);
    send(WM_MOUSEMOVE,-100);
    send(WM_MOUSEMOVE,32760);
    check(projectTabsGesture.left==projectTabsGesture.maxLeft&&projectTabsGesture.slot==projectTabsGesture.originalSlot,
        "moving to the far right returns the last tab to its starting slot");
    send(WM_LBUTTONUP,-100);
    auto expected=initialOrder;
    expected.erase(expected.begin()+source.index);
    expected.insert(expected.begin(),draggedSession);
    check(order()==expected&&workspaceActive==0&&app.doc.revision==draggedRevision&&!app.history.canUndo(),
        "mouse-up uses its final slot and preserves hidden-tab order, session revision and history");
    projectTabs=std::move(originalTabs);
    workspaceRestore(originalActive);
}
