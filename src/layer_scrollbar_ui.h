// Dark layer-list scrollbar using the existing native list's scroll model.
// The list retains its native scrolling and accessibility state; the sibling
// control covers only the standard white non-client scrollbar.
namespace layerscroll {
constexpr UINT Update=WM_APP+167;
static HWND bar=nullptr;static bool queued=false,dragging=false,paging=false;static int grab=0,pageY=0;
static void queue(){if(!queued&&app.window){queued=true;PostMessage(app.window,Update,0,0);}}
static SCROLLINFO scrollInfo(){SCROLLINFO i{sizeof(i),SIF_RANGE|SIF_PAGE|SIF_POS};GetScrollInfo(app.list,SB_VERT,&i);return i;}
static int maximum(const SCROLLINFO& i){return std::max(i.nMin,i.nMax-int(i.nPage?i.nPage-1:0));}
static RECT thumb(HWND w,const SCROLLINFO& i){RECT r{};GetClientRect(w,&r);int height=std::max(0L,r.bottom),total=std::max(1,i.nMax-i.nMin+1),page=std::clamp(int(i.nPage),1,total);int h=std::min(height,std::max(app.u(24),int(int64_t(height)*page/total)));int max=maximum(i);int y=max>i.nMin?int(std::lround(double(std::clamp(i.nPos,i.nMin,max)-i.nMin)*(height-h)/(max-i.nMin))):0;return {app.u(3),y+2,std::max(app.u(3)+1,int(r.right)-app.u(3)),std::max(y+2,y+h-2)};}
static void update(){queued=false;if(!bar||!IsWindow(bar)||!app.list)return;SCROLLBARINFO info{sizeof(info)};bool visible=!app.canvasOnly&&IsWindowVisible(app.list)&&GetScrollBarInfo(app.list,OBJID_VSCROLL,&info)&&!(info.rgstate[0]&0x00008000)&&info.rcScrollBar.right>info.rcScrollBar.left&&info.rcScrollBar.bottom>info.rcScrollBar.top;
    if(!visible){if(IsWindowVisible(bar))ShowWindow(bar,SW_HIDE);return;}if(bool(IsWindowEnabled(bar))!=bool(IsWindowEnabled(app.list)))EnableWindow(bar,IsWindowEnabled(app.list));POINT p{info.rcScrollBar.left,info.rcScrollBar.top};ScreenToClient(app.window,&p);int w=info.rcScrollBar.right-info.rcScrollBar.left,h=info.rcScrollBar.bottom-info.rcScrollBar.top;RECT current{};GetWindowRect(bar,&current);POINT old{current.left,current.top};ScreenToClient(app.window,&old);if(!IsWindowVisible(bar)||old.x!=p.x||old.y!=p.y||current.right-current.left!=w||current.bottom-current.top!=h)SetWindowPos(bar,HWND_TOP,p.x,p.y,w,h,SWP_NOACTIVATE|SWP_SHOWWINDOW);InvalidateRect(bar,nullptr,FALSE);
}
static void setPosition(int y){auto i=scrollInfo();RECT client{};GetClientRect(bar,&client);auto t=thumb(bar,i);int h=t.bottom-t.top+4,span=std::max(0,int(client.bottom)-h),max=maximum(i);int target=span?i.nMin+int(std::lround(double(std::clamp(y-grab,0,span))*(max-i.nMin)/span)):i.nMin;SendMessage(app.list,LB_SETTOPINDEX,target,0);InvalidateRect(bar,nullptr,FALSE);UpdateWindow(bar);}
static LRESULT CALLBACK barProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_PAINT||m==WM_PRINTCLIENT){PAINTSTRUCT ps{};HDC dc=m==WM_PAINT?BeginPaint(w,&ps):HDC(wp);RECT r{};GetClientRect(w,&r);SetDCBrushColor(dc,RGB(30,30,30));FillRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));auto t=thumb(w,scrollInfo());SetDCBrushColor(dc,RGB(115,115,115));FillRect(dc,&t,HBRUSH(GetStockObject(DC_BRUSH)));if(m==WM_PAINT)EndPaint(w,&ps);return 0;}
    if(m==WM_LBUTTONDOWN){auto t=thumb(w,scrollInfo());POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};if(PtInRect(&t,p)){dragging=true;grab=p.y-t.top+2;}else{paging=true;pageY=p.y;SendMessage(app.list,WM_VSCROLL,MAKEWPARAM(pageY<t.top?SB_PAGEUP:SB_PAGEDOWN,0),0);SetTimer(w,195,350,nullptr);InvalidateRect(w,nullptr,FALSE);}SetCapture(w);return 0;}
    if(m==WM_MOUSEMOVE&&GetCapture()==w){if(dragging){setPosition(GET_Y_LPARAM(lp));return 0;}if(paging){pageY=GET_Y_LPARAM(lp);return 0;}}
    if(m==WM_TIMER&&wp==195&&paging){SetTimer(w,195,75,nullptr);auto t=thumb(w,scrollInfo());if(pageY<t.top||pageY>=t.bottom){SendMessage(app.list,WM_VSCROLL,MAKEWPARAM(pageY<t.top?SB_PAGEUP:SB_PAGEDOWN,0),0);InvalidateRect(w,nullptr,FALSE);}return 0;}
    if(m==WM_LBUTTONUP&&(dragging||paging)){if(dragging)setPosition(GET_Y_LPARAM(lp));dragging=paging=false;KillTimer(w,195);if(GetCapture()==w)ReleaseCapture();return 0;}
    if(m==WM_CAPTURECHANGED||m==WM_CANCELMODE){dragging=paging=false;KillTimer(w,195);}
    if(m==WM_MOUSEWHEEL){SendMessage(app.list,m,wp,lp);InvalidateRect(w,nullptr,FALSE);return 0;}
    if(m==WM_NCDESTROY){bar=nullptr;dragging=paging=false;}
    return DefWindowProc(w,m,wp,lp);
}
static LRESULT CALLBACK listProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){auto result=DefSubclassProc(w,m,wp,lp);switch(m){case WM_SIZE:case WM_MOVE:case WM_SHOWWINDOW:case WM_VSCROLL:case WM_MOUSEWHEEL:case WM_KEYDOWN:case LB_SETCURSEL:case LB_SETTOPINDEX:case LB_ADDSTRING:case LB_INSERTSTRING:case LB_DELETESTRING:case LB_RESETCONTENT:case LB_SETITEMHEIGHT:queue();break;case WM_ENABLE:update();break;case WM_NCDESTROY:RemoveWindowSubclass(w,listProc,192);break;}return result;}
static void create(){WNDCLASS wc{};wc.lpfnWndProc=barProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorLayerScrollbar";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClass(&wc);bar=CreateWindowEx(0,wc.lpszClassName,L"Layer list scroll bar",WS_CHILD|WS_CLIPSIBLINGS,0,0,1,1,app.window,nullptr,app.instance,nullptr);if(!bar)throw std::runtime_error("Cannot create layer list scrollbar.");SetWindowSubclass(app.list,listProc,192,0);queue();}
}
