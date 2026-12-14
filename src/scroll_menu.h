// Windows UI adaptation: scrollable view over the existing HMENU command model.
namespace darkmenu {
struct ScrollRow {Item item;UINT id=0,state=0;HMENU sub=nullptr;int top=0,height=0;};
struct ScrollPopup {
    HWND window=nullptr;HMENU menu=nullptr;std::vector<ScrollRow> rows;int width=0,height=0,total=0,offset=0,selected=-1;
    bool overflow()const{return total>height;}
    int barWidth()const{return overflow()?app.u(18):0;}
    int maxOffset()const{return std::max(0,total-height);}
    RECT thumb()const{int h=std::max(app.u(24),height*height/std::max(1,total)),y=maxOffset()?int(std::lround(double(offset)*(height-h)/maxOffset())):0;return {width-barWidth()+app.u(3),y+2,width-app.u(3),y+h-2};}
    int hit(int y)const{for(size_t i=0;i<rows.size();++i)if(y+offset>=rows[i].top&&y+offset<rows[i].top+rows[i].height)return int(i);return -1;}
    bool enabled(int i)const{return i>=0&&i<int(rows.size())&&!rows[i].item.separator&&!(rows[i].state&(MFS_DISABLED|MFS_GRAYED));}
    void scroll(int value){int next=std::clamp(value,0,maxOffset());if(next!=offset){offset=next;InvalidateRect(window,nullptr,FALSE);UpdateWindow(window);}}
    void reveal(){if(selected<0)return;const auto& r=rows[selected];if(r.top<offset)scroll(r.top);else if(r.top+r.height>offset+height)scroll(r.top+r.height-height);}
};
static LRESULT CALLBACK ScrollMenuProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto p=reinterpret_cast<ScrollPopup*>(GetWindowLongPtr(w,GWLP_USERDATA));if(m==WM_NCCREATE){p=static_cast<ScrollPopup*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(p));}if(!p)return DefWindowProc(w,m,wp,lp);
    if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_PAINT||m==WM_PRINTCLIENT){PAINTSTRUCT paint{};HDC dc=m==WM_PAINT?BeginPaint(w,&paint):HDC(wp);RECT client{0,0,p->width,p->height};HDC mem=CreateCompatibleDC(dc);auto bitmap=CreateCompatibleBitmap(dc,p->width,p->height);auto old=SelectObject(mem,bitmap);FillRect(mem,&client,resources.brush);
        int saved=SaveDC(mem);IntersectClipRect(mem,0,0,p->width-p->barWidth(),p->height);
        for(size_t i=0;i<p->rows.size();++i){auto& row=p->rows[i];RECT r{0,row.top-p->offset,p->width-p->barWidth(),row.top+row.height-p->offset};if(r.bottom<=0||r.top>=p->height)continue;
            DRAWITEMSTRUCT d{};d.CtlType=ODT_MENU;d.itemID=row.id;d.hDC=mem;d.rcItem=r;d.itemData=ULONG_PTR(&row.item);d.itemState=(p->selected==int(i)?ODS_SELECTED:0)|((row.state&MFS_CHECKED)?ODS_CHECKED:0)|((row.state&(MFS_DISABLED|MFS_GRAYED))?ODS_DISABLED:0);draw(d);
            if(row.sub){r.left=r.right-app.u(18);SetBkMode(mem,TRANSPARENT);SetTextColor(mem,p->enabled(int(i))?foreground:RGB(140,140,140));auto font=SelectObject(mem,app.font);DrawText(mem,L"›",1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);SelectObject(mem,font);}}
        RestoreDC(mem,saved);
        if(p->overflow()){RECT track{p->width-p->barWidth(),0,p->width,p->height};SetDCBrushColor(mem,RGB(30,30,30));FillRect(mem,&track,HBRUSH(GetStockObject(DC_BRUSH)));auto t=p->thumb();SetDCBrushColor(mem,RGB(115,115,115));FillRect(mem,&t,HBRUSH(GetStockObject(DC_BRUSH)));}
        BitBlt(dc,0,0,p->width,p->height,mem,0,0,SRCCOPY);SelectObject(mem,old);DeleteObject(bitmap);DeleteDC(mem);if(m==WM_PAINT)EndPaint(w,&paint);return 0;
    }return DefWindowProc(w,m,wp,lp);
}
struct ScrollSession {
    HWND owner=nullptr;HMENU root=nullptr;int rootIndex=-1;std::vector<std::unique_ptr<ScrollPopup>> popups;UINT result=0;bool done=false;
    ScrollPopup* dragging=nullptr;int grab=0,wheel=0;ULONGLONG hoverTick=0;int hoverIndex=-1,hoverLevel=-1;
    void trim(size_t count){while(popups.size()>count){DestroyWindow(popups.back()->window);popups.pop_back();}hoverTick=0;hoverLevel=hoverIndex=-1;}
    void open(HMENU menu,int x,int y){SendMessage(owner,WM_INITMENUPOPUP,WPARAM(menu),0);auto p=std::make_unique<ScrollPopup>();p->menu=menu;
        for(int i=0;i<GetMenuItemCount(menu);++i){MENUITEMINFO mi{sizeof(mi)};mi.fMask=MIIM_DATA|MIIM_ID|MIIM_STATE|MIIM_SUBMENU|MIIM_FTYPE;GetMenuItemInfo(menu,i,TRUE,&mi);ScrollRow r;auto item=reinterpret_cast<Item*>(mi.dwItemData);if(item)r.item=*item;else {wchar_t text[512]{};GetMenuString(menu,i,text,512,MF_BYPOSITION);r.item.label=text;r.item.separator=(mi.fType&MFT_SEPARATOR)!=0;}
            r.item.bar=false;r.id=mi.wID;r.state=mi.fState;r.sub=mi.hSubMenu;r.top=p->total;MEASUREITEMSTRUCT measureItem{};measureItem.itemData=ULONG_PTR(&r.item);measure(measureItem);r.height=int(measureItem.itemHeight);p->total+=r.height;p->width=std::max(p->width,int(measureItem.itemWidth));p->rows.push_back(std::move(r));}
        MONITORINFO monitor{sizeof(monitor)};POINT pt{x,y};GetMonitorInfo(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&monitor);auto work=monitor.rcWork;
        p->height=std::max(1,std::min(p->total,std::min(app.u(600),int(work.bottom-work.top)-app.u(24))));p->width=std::min(std::max(app.u(180),p->width)+p->barWidth(),int(work.right-work.left)-app.u(8));
        if(!popups.empty()&&x+p->width>work.right){RECT previous{};GetWindowRect(popups.back()->window,&previous);x=previous.left-p->width-2;}
        x=std::clamp(x,int(work.left),std::max(int(work.left),int(work.right)-p->width-2));y=std::clamp(y,int(work.top),std::max(int(work.top),int(work.bottom)-p->height-2));
        p->window=CreateWindowEx(WS_EX_TOOLWINDOW|WS_EX_TOPMOST|WS_EX_NOACTIVATE,L"CompositorScrollMenu",L"",WS_POPUP|WS_BORDER,x,y,p->width+2,p->height+2,owner,nullptr,app.instance,p.get());if(!p->window)throw std::runtime_error("Cannot open menu.");ShowWindow(p->window,SW_SHOWNOACTIVATE);UpdateWindow(p->window);popups.push_back(std::move(p));
    }
    void bar(int index){if(!root||index<0||index>=GetMenuItemCount(root))return;auto menu=GetSubMenu(root,index);if(!menu)return;trim(0);HiliteMenuItem(owner,root,rootIndex,MF_BYPOSITION|MF_UNHILITE);rootIndex=index;HiliteMenuItem(owner,root,index,MF_BYPOSITION|MF_HILITE);RECT r{};GetMenuItemRect(owner,root,index,&r);open(menu,r.left,r.bottom);}
    void select(ScrollPopup& p,int index){if(index==p.selected)return;p.selected=index;InvalidateRect(p.window,nullptr,FALSE);UpdateWindow(p.window);}
    void submenu(size_t level){if(level>=popups.size())return;auto& p=*popups[level];if(!p.enabled(p.selected)||!p.rows[p.selected].sub)return;auto menu=p.rows[p.selected].sub;if(popups.size()>level+1&&popups[level+1]->menu==menu)return;trim(level+1);RECT r{};GetWindowRect(p.window,&r);open(menu,r.right-1,r.top+p.rows[p.selected].top-p.offset);}
    void activate(size_t level){auto& p=*popups[level];if(!p.enabled(p.selected))return;if(p.rows[p.selected].sub)submenu(level);else {result=p.rows[p.selected].id;done=true;}}
    void key(UINT key){if(popups.empty())return;auto& p=*popups.back();int count=int(p.rows.size());if(key==VK_ESCAPE){if(popups.size()>1)trim(popups.size()-1);else done=true;return;}if(key==VK_LEFT){if(popups.size()>1)trim(popups.size()-1);else if(root)bar((rootIndex+GetMenuItemCount(root)-1)%GetMenuItemCount(root));return;}if(key==VK_RIGHT){if(p.enabled(p.selected)&&p.rows[p.selected].sub)submenu(popups.size()-1);else if(root)bar((rootIndex+1)%GetMenuItemCount(root));return;}if(key==VK_RETURN||key==VK_SPACE){activate(popups.size()-1);return;}
        int target=p.selected;if(key==VK_HOME)target=-1;else if(key==VK_END)target=count;else if(key==VK_PRIOR||key==VK_NEXT){int delta=key==VK_PRIOR?-p.height:p.height;target=p.hit(std::clamp((target>=0?p.rows[target].top-p.offset:0)+delta,0,p.total-1));p.scroll(p.offset+delta);}
        else if(key!=VK_UP&&key!=VK_DOWN)return;
        int step=key==VK_UP||key==VK_END||key==VK_PRIOR?-1:1;for(int i=0;i<count;++i){target=(target+step+count)%count;if(p.enabled(target)){select(p,target);p.reveal();return;}}
    }
    void character(wchar_t ch){if(popups.empty())return;auto& p=*popups.back();std::vector<int> matches;for(size_t i=0;i<p.rows.size();++i){if(!p.enabled(int(i)))continue;auto& s=p.rows[i].item.label;for(size_t j=0;j+1<s.size();++j)if(s[j]==L'&'){if(s[j+1]==L'&'){++j;continue;}if(towupper(s[j+1])==towupper(ch))matches.push_back(int(i));break;}}if(matches.empty())return;auto i=std::find_if(matches.begin(),matches.end(),[&](int n){return n>p.selected;});select(p,i==matches.end()?matches.front():*i);p.reveal();if(matches.size()==1)activate(popups.size()-1);}
    void mouse(UINT m,POINT screen,WPARAM wp){
        if(m==WM_MOUSEMOVE&&root&&!dragging){for(int i=0;i<GetMenuItemCount(root);++i){RECT r{};GetMenuItemRect(owner,root,i,&r);if(PtInRect(&r,screen)){if(i!=rootIndex)bar(i);return;}}}
        size_t level=popups.size();POINT local=screen;for(size_t i=popups.size();i>0;--i){RECT r{};GetWindowRect(popups[i-1]->window,&r);if(PtInRect(&r,screen)){level=i-1;local=screen;ScreenToClient(popups[level]->window,&local);break;}}
        if(dragging){POINT pt=screen;ScreenToClient(dragging->window,&pt);if(m==WM_MOUSEMOVE||m==WM_LBUTTONUP){auto t=dragging->thumb();int span=dragging->height-(t.bottom-t.top+4);dragging->scroll(span>0?int(std::lround(double(pt.y-grab)*dragging->maxOffset()/span)):0);}if(m==WM_LBUTTONUP)dragging=nullptr;return;}
        if(level==popups.size()){if(m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN)done=true;return;}
        auto& p=*popups[level];if(m==WM_MOUSEWHEEL){trim(level+1);wheel+=GET_WHEEL_DELTA_WPARAM(wp);int steps=wheel/WHEEL_DELTA;wheel%=WHEEL_DELTA;p.scroll(p.offset-steps*app.u(84));return;}
        if(local.x>=p.width-p.barWidth()&&p.overflow()){if(m==WM_LBUTTONDOWN){trim(level+1);auto t=p.thumb();if(PtInRect(&t,local)){dragging=&p;grab=local.y-t.top+2;}else p.scroll(p.offset+(local.y<t.top?-p.height:p.height));}return;}
        int hit=p.hit(local.y);if(m==WM_MOUSEMOVE){if(p.selected!=hit){trim(level+1);select(p,hit);hoverLevel=int(level);hoverIndex=hit;hoverTick=GetTickCount64();}return;}
        if(m==WM_LBUTTONDOWN){trim(level+1);select(p,hit);if(p.enabled(hit)&&p.rows[hit].sub)submenu(level);}else if(m==WM_LBUTTONUP){select(p,hit);activate(level);}else if(m==WM_RBUTTONDOWN)done=true;
    }
};
static ScrollSession* scrollSession=nullptr;
static std::function<void(ScrollSession&)> scrollMenuInspector;
static UINT trackScroll(HWND owner,HMENU menu,POINT point,HMENU root=nullptr,int rootIndex=-1){
    if(scrollSession)return 0;WNDCLASS wc{};wc.lpfnWndProc=ScrollMenuProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorScrollMenu";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClass(&wc);
    ScrollSession session;session.owner=owner;session.root=root;session.rootIndex=rootIndex;scrollSession=&session;HWND previousFocus=GetFocus();bool quit=false;int code=0;
    auto clean=[&]{KillTimer(owner,159);session.trim(0);if(root)HiliteMenuItem(owner,root,session.rootIndex,MF_BYPOSITION|MF_UNHILITE);scrollSession=nullptr;if(GetCapture()==owner)ReleaseCapture();if(IsWindow(previousFocus)&&GetForegroundWindow()==owner)SetFocus(previousFocus);};
    try{session.open(menu,point.x,point.y);if(root)HiliteMenuItem(owner,root,rootIndex,MF_BYPOSITION|MF_HILITE);SetCapture(owner);SetTimer(owner,159,40,nullptr);MSG msg{};
        while(!session.done){int status=GetMessage(&msg,nullptr,0,0);if(status<=0){quit=status==0;code=int(msg.wParam);break;}
            if(msg.message==WM_TIMER&&msg.hwnd==owner&&msg.wParam==159){if(app.smoke&&scrollMenuInspector)scrollMenuInspector(session);if(session.hoverTick&&GetTickCount64()-session.hoverTick>=250){int level=session.hoverLevel;session.hoverTick=0;if(level>=0)session.submenu(size_t(level));}continue;}
            if(msg.message==WM_MOUSEMOVE||msg.message==WM_LBUTTONDOWN||msg.message==WM_LBUTTONUP||msg.message==WM_RBUTTONDOWN||msg.message==WM_MOUSEWHEEL){POINT screen{GET_X_LPARAM(msg.lParam),GET_Y_LPARAM(msg.lParam)};if(msg.message!=WM_MOUSEWHEEL)ClientToScreen(msg.hwnd,&screen);session.mouse(msg.message,screen,msg.wParam);continue;}
            if(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN){if(msg.wParam==VK_MENU||msg.wParam==VK_F10){session.done=true;continue;}session.key(UINT(msg.wParam));if(msg.wParam>='A'&&msg.wParam<='Z')session.character(wchar_t(msg.wParam));continue;}
            if(msg.message==WM_CHAR||msg.message==WM_SYSCHAR){session.character(wchar_t(msg.wParam));continue;}
            if(msg.message==WM_CANCELMODE||msg.message==WM_ACTIVATEAPP&&!msg.wParam||msg.message==WM_CLOSE||msg.message==WM_NCLBUTTONDOWN){session.done=true;if(msg.message!=WM_CANCELMODE)PostMessage(msg.hwnd,msg.message,msg.wParam,msg.lParam);continue;}
            TranslateMessage(&msg);DispatchMessage(&msg);if(GetCapture()!=owner)session.done=true;
        }
    }catch(...){clean();throw;}clean();if(quit)PostQuitMessage(code);return session.result;
}
static int menuBarHit(HWND owner,HMENU root,POINT point){if(!root)return -1;for(int i=0;i<GetMenuItemCount(root);++i){RECT r{};if(GetMenuItemRect(owner,root,i,&r)&&PtInRect(&r,point))return i;}return -1;}
static UINT trackBar(HWND owner,HMENU root,int index){if(index<0||index>=GetMenuItemCount(root))return 0;RECT r{};GetMenuItemRect(owner,root,index,&r);return trackScroll(owner,GetSubMenu(root,index),{r.left,r.bottom},root,index);}
}
