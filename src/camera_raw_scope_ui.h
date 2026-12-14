// CameraRawScope / CameraRawControls (MIT). The larger modeless window is a
// Win32 adaptation for the compact Windows Camera Raw panel.
static void paintRawVectorscope(const LevelsSheet& f,HDC dc,RECT bounds){
    FillRect(dc,&bounds,HBRUSH(GetStockObject(BLACK_BRUSH)));
    int side=std::min(bounds.right-bounds.left,bounds.bottom-bounds.top);if(side<=0)return;
    int left=bounds.left+(bounds.right-bounds.left-side)/2,top=bounds.top+(bounds.bottom-bounds.top-side)/2;
    if(f.rawScopeReady&&f.rawScope){double peak=*std::max_element(f.rawScope->bins.begin(),f.rawScope->bins.end());if(peak>0){
        for(int y=0;y<CameraRawVectorscope::side;++y)for(int x=0;x<CameraRawVectorscope::side;++x){double n=f.rawScope->bins[size_t(y)*CameraRawVectorscope::side+x];if(n<=0)continue;
            int intensity=int(std::lround(255*(.15+.85*std::min(1.,n/peak))));SetDCBrushColor(dc,RGB(intensity,intensity,intensity));
            RECT cell{left+x*side/64,top+(63-y)*side/64,left+(x+1)*side/64+1,top+(64-y)*side/64+1};FillRect(dc,&cell,HBRUSH(GetStockObject(DC_BRUSH)));
        }
    }}
    auto pen=CreatePen(PS_SOLID,1,RGB(90,90,90));auto oldPen=SelectObject(dc,pen);auto oldBrush=SelectObject(dc,GetStockObject(NULL_BRUSH));
    Ellipse(dc,left+1,top+1,left+side-1,top+side-1);MoveToEx(dc,left+side/2,top,nullptr);LineTo(dc,left+side/2,top+side);MoveToEx(dc,left,top+side/2,nullptr);LineTo(dc,left+side,top+side/2);
    SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(pen);
}
constexpr int RawScopeClose=29001,RawScopeTitleHeight=32;
static LRESULT CALLBACK RawScopeCloseProc(HWND w,UINT message,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data){
    auto f=reinterpret_cast<LevelsSheet*>(data);
    if(message==WM_MOUSEMOVE){if(!f->rawScopeCloseHot){f->rawScopeCloseHot=true;InvalidateRect(w,nullptr,FALSE);}TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,w,0};TrackMouseEvent(&track);}
    else if(message==WM_MOUSELEAVE||message==WM_CANCELMODE){f->rawScopeCloseHot=false;InvalidateRect(w,nullptr,FALSE);}
    if(message==WM_NCDESTROY)RemoveWindowSubclass(w,RawScopeCloseProc,1);return DefSubclassProc(w,message,wp,lp);
}
static LRESULT CALLBACK RawScopeWindowProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto f=reinterpret_cast<LevelsSheet*>(GetWindowLongPtr(w,GWLP_USERDATA));if(m==WM_NCCREATE){f=static_cast<LevelsSheet*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(f));}if(!f)return DefWindowProc(w,m,wp,lp);
    if(m==WM_CREATE){darkFrame(w);auto close=CreateWindowEx(0,L"BUTTON",tr(L"Close"),WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,0,0,app.u(42),app.u(RawScopeTitleHeight),w,HMENU(INT_PTR(RawScopeClose)),app.instance,nullptr);if(!close)return -1;SetWindowSubclass(close,RawScopeCloseProc,1,DWORD_PTR(f));return 0;}
    if(m==WM_SIZE){RECT client{};GetClientRect(w,&client);if(auto close=GetDlgItem(w,RawScopeClose))MoveWindow(close,std::max(0L,client.right-app.u(42)),0,app.u(42),app.u(RawScopeTitleHeight),TRUE);InvalidateRect(w,nullptr,FALSE);return 0;}
    // Draw the frame ourselves too: a native thick frame is white on some
    // Windows themes even when the rest of the editor is dark.
    if(m==WM_NCCALCSIZE&&wp)return 0;
    if(m==WM_GETMINMAXINFO){auto limits=reinterpret_cast<MINMAXINFO*>(lp);limits->ptMinTrackSize={app.u(160),app.u(160)};return 0;}
    if(m==WM_NCHITTEST){POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};RECT bounds{};GetWindowRect(w,&bounds);int edge=std::max(4,app.u(5));bool left=p.x<bounds.left+edge,right=p.x>=bounds.right-edge,top=p.y<bounds.top+edge,bottom=p.y>=bounds.bottom-edge;if(top&&left)return HTTOPLEFT;if(top&&right)return HTTOPRIGHT;if(bottom&&left)return HTBOTTOMLEFT;if(bottom&&right)return HTBOTTOMRIGHT;if(left)return HTLEFT;if(right)return HTRIGHT;if(top)return HTTOP;if(bottom)return HTBOTTOM;ScreenToClient(w,&p);RECT client{};GetClientRect(w,&client);if(p.y<app.u(RawScopeTitleHeight)&&p.x<client.right-app.u(42))return HTCAPTION;return HTCLIENT;}
    if(m==WM_NCLBUTTONDOWN&&wp>=HTLEFT&&wp<=HTBOTTOMRIGHT){f->rawScopeResize=int(wp);f->rawScopeResizeDown={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};GetWindowRect(w,&f->rawScopeResizeStart);SetCapture(w);return 0;}
    if(m==WM_MOUSEMOVE&&f->rawScopeResize&&GetCapture()==w){POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ClientToScreen(w,&p);int dx=p.x-f->rawScopeResizeDown.x,dy=p.y-f->rawScopeResizeDown.y,minSize=app.u(160);auto r=f->rawScopeResizeStart;int edge=f->rawScopeResize;if(edge==HTLEFT||edge==HTTOPLEFT||edge==HTBOTTOMLEFT)r.left=std::min(r.right-minSize,r.left+dx);if(edge==HTRIGHT||edge==HTTOPRIGHT||edge==HTBOTTOMRIGHT)r.right=std::max(r.left+minSize,r.right+dx);if(edge==HTTOP||edge==HTTOPLEFT||edge==HTTOPRIGHT)r.top=std::min(r.bottom-minSize,r.top+dy);if(edge==HTBOTTOM||edge==HTBOTTOMLEFT||edge==HTBOTTOMRIGHT)r.bottom=std::max(r.top+minSize,r.bottom+dy);SetWindowPos(w,nullptr,r.left,r.top,r.right-r.left,r.bottom-r.top,SWP_NOZORDER|SWP_NOACTIVATE);return 0;}
    if(m==WM_LBUTTONUP&&f->rawScopeResize){f->rawScopeResize=0;if(GetCapture()==w)ReleaseCapture();return 0;}if(m==WM_CAPTURECHANGED)f->rawScopeResize=0;
    if(m==WM_COMMAND&&LOWORD(wp)==RawScopeClose){DestroyWindow(w);return 0;}
    if(m==WM_DRAWITEM&&reinterpret_cast<DRAWITEMSTRUCT*>(lp)->CtlID==RawScopeClose){auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);SetDCBrushColor(d.hDC,f->rawScopeCloseHot?RGB(196,43,28):RGB(36,36,36));FillRect(d.hDC,&d.rcItem,HBRUSH(GetStockObject(DC_BRUSH)));int cx=(d.rcItem.left+d.rcItem.right)/2,cy=(d.rcItem.top+d.rcItem.bottom)/2,r=app.u(4);auto pen=CreatePen(PS_SOLID,std::max(1,app.u(1)),RGB(225,225,225));auto old=SelectObject(d.hDC,pen);MoveToEx(d.hDC,cx-r,cy-r,nullptr);LineTo(d.hDC,cx+r+1,cy+r+1);MoveToEx(d.hDC,cx+r,cy-r,nullptr);LineTo(d.hDC,cx-r-1,cy+r+1);SelectObject(d.hDC,old);DeleteObject(pen);return TRUE;}
    if(m==WM_PAINT){PAINTSTRUCT ps;auto dc=BeginPaint(w,&ps);RECT client{};GetClientRect(w,&client);auto memory=CreateCompatibleDC(dc);auto bitmap=CreateCompatibleBitmap(dc,std::max(1L,client.right),std::max(1L,client.bottom));auto old=SelectObject(memory,bitmap);SetDCBrushColor(memory,RGB(36,36,36));FillRect(memory,&client,HBRUSH(GetStockObject(DC_BRUSH)));SelectObject(memory,app.font);SetTextColor(memory,RGB(225,225,225));SetBkMode(memory,TRANSPARENT);RECT title{app.u(12),0,client.right-app.u(46),app.u(RawScopeTitleHeight)};DrawText(memory,tr(L"Vectorscope"),-1,&title,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);RECT plot{0,app.u(RawScopeTitleHeight),client.right,client.bottom};paintRawVectorscope(*f,memory,plot);BitBlt(dc,0,0,client.right,client.bottom,memory,0,0,SRCCOPY);SelectObject(memory,old);DeleteObject(bitmap);DeleteDC(memory);EndPaint(w,&ps);return 0;}
    if(m==WM_ERASEBKGND)return 1;if(m==WM_CLOSE){DestroyWindow(w);return 0;}if(m==WM_NCDESTROY){if(f->rawScopeWindow==w)f->rawScopeWindow=nullptr;f->rawScopeCloseHot=false;f->rawScopeResize=0;SetWindowLongPtr(w,GWLP_USERDATA,0);}return DefWindowProc(w,m,wp,lp);
}
static void showRawScopeWindow(LevelsSheet& f){
    if(f.rawScopeWindow){ShowWindow(f.rawScopeWindow,SW_SHOWNOACTIVATE);SetWindowPos(f.rawScopeWindow,HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);return;}
    WNDCLASS wc{};wc.lpfnWndProc=RawScopeWindowProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorRawVectorscope";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=HBRUSH(GetStockObject(BLACK_BRUSH));RegisterClass(&wc);
    RECT panel{};GetWindowRect(f.window,&panel);RECT box{0,0,app.u(240),app.u(240+RawScopeTitleHeight)};DWORD style=WS_POPUP|WS_CLIPCHILDREN;AdjustWindowRectEx(&box,style,FALSE,WS_EX_TOOLWINDOW);int width=box.right-box.left,height=box.bottom-box.top;
    MONITORINFO monitor{sizeof(monitor)};GetMonitorInfo(MonitorFromWindow(f.window,MONITOR_DEFAULTTONEAREST),&monitor);int x=panel.left-width-app.u(8);if(x<monitor.rcWork.left)x=std::min(int(monitor.rcWork.right)-width,int(panel.right)+app.u(8));int y=std::clamp(int(panel.top),int(monitor.rcWork.top),std::max(int(monitor.rcWork.top),int(monitor.rcWork.bottom)-height));
    f.rawScopeWindow=CreateWindowEx(WS_EX_TOOLWINDOW,wc.lpszClassName,tr(L"Vectorscope"),style,x,y,width,height,f.window,nullptr,app.instance,&f);if(!f.rawScopeWindow)throw std::runtime_error("Cannot open vectorscope window.");ShowWindow(f.rawScopeWindow,SW_SHOWNOACTIVATE);
}
static void updateRawReadout(LevelsSheet& f,HWND canvas,UINT message,LPARAM lp){
    if(message!=WM_MOUSEMOVE&&message!=WM_MOUSELEAVE)return;
    std::optional<std::array<int,3>> current;if(message==WM_MOUSEMOVE){TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,canvas,0};TrackMouseEvent(&track);if(f.ready){double x,y;documentPoint(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),x,y);auto layer=f.previewSource;if(f.preview&&app.levelsPreview)layer.image=app.levelsPreview;auto rgb=levelsOriginalSample(layer,x,y,f.original.width,f.original.height);if(rgb)current=std::array<int,3>{{int(std::lround((*rgb)[0]*255)),int(std::lround((*rgb)[1]*255)),int(std::lround((*rgb)[2]*255))}};}}
    if(current==f.rawReadout)return;f.rawReadout=current;auto value=current?L"R "+std::to_wstring((*current)[0])+L"  G "+std::to_wstring((*current)[1])+L"  B "+std::to_wstring((*current)[2]):std::wstring(L"R —  G —  B —");levelsText(f,1251,value);
}
