{
    struct RefreshProbe {bool disabled=false;int stops=0,starts=0,partialDraws=0,memoryDraws=0;};RefreshProbe refreshProbe;
    auto refreshListSpy=+[](HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data)->LRESULT{
        auto& probe=*reinterpret_cast<RefreshProbe*>(data);
        if(m==WM_SETREDRAW){probe.disabled=!wp;if(wp)++probe.starts;else ++probe.stops;}
        return DefSubclassProc(w,m,wp,lp);
    };
    auto refreshWindowSpy=+[](HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data)->LRESULT{
        auto& probe=*reinterpret_cast<RefreshProbe*>(data);
        if(m==WM_DRAWITEM){auto item=reinterpret_cast<DRAWITEMSTRUCT*>(lp);if(item->CtlID==LayerList){if(probe.disabled)++probe.partialDraws;if(GetObjectType(item->hDC)==OBJ_MEMDC)++probe.memoryDraws;}}
        return DefSubclassProc(w,m,wp,lp);
    };
    SetWindowSubclass(app.list,refreshListSpy,82,reinterpret_cast<DWORD_PTR>(&refreshProbe));SetWindowSubclass(app.window,refreshWindowSpy,82,reinterpret_cast<DWORD_PTR>(&refreshProbe));
    struct RefreshSpyCleanup {SUBCLASSPROC list,window;~RefreshSpyCleanup(){RemoveWindowSubclass(app.window,window,82);RemoveWindowSubclass(app.list,list,82);}} refreshSpyCleanup{refreshListSpy,refreshWindowSpy};
    // This fixture is the existing expanded nested group, with its root active.
    auto refreshRevision=app.doc.revision;auto refreshPixels=composite(app.doc);auto refreshRows=app.rows.size();bool refreshUndo=app.history.canUndo();
    auto refreshMouse=[&](UINT event,int x){int row=-1;for(int i=0;i<int(app.rows.size());++i)if(app.doc.layers[app.rows[i].index].id==outer)row=i;RECT r{};SendMessage(app.list,LB_GETITEMRECT,row,LPARAM(&r));SendMessage(app.list,event,event==WM_LBUTTONUP?0:MK_LBUTTON,MAKELPARAM(app.u(x),r.top+app.u(28)));};
    refreshMouse(WM_LBUTTONDOWN,65);refreshMouse(WM_LBUTTONUP,65);refreshMouse(WM_LBUTTONDBLCLK,65);refreshMouse(WM_LBUTTONUP,65);
    check(!app.collapsedGroups.count(outer)&&app.rows.size()==refreshRows&&(layerRename.editor&&GetFocus()==layerRename.editor)&&!chrome::layerDrag.pending&&GetCapture()!=app.list,"folder thumbnail double-click enters rename without expansion or drag residue as source");
    refreshMouse(WM_LBUTTONDOWN,65);refreshMouse(WM_LBUTTONUP,65);refreshMouse(WM_LBUTTONDBLCLK,65);refreshMouse(WM_LBUTTONUP,65);
    check(!app.collapsedGroups.count(outer)&&app.rows.size()==refreshRows&&(layerRename.editor&&GetFocus()==layerRename.editor),"repeated folder thumbnail double-click preserves nested rows and focuses name");
    refreshMouse(WM_LBUTTONDOWN,36);refreshMouse(WM_LBUTTONUP,36);refreshMouse(WM_LBUTTONDBLCLK,36);refreshMouse(WM_LBUTTONUP,36);
    check(app.collapsedGroups.count(outer)&&app.rows.size()==refreshRows-3,"double-clicking disclosure arrow does not reverse its first collapse");
    refreshMouse(WM_LBUTTONDOWN,36);refreshMouse(WM_LBUTTONUP,36);refreshMouse(WM_LBUTTONDBLCLK,36);refreshMouse(WM_LBUTTONUP,36);
    check(!app.collapsedGroups.count(outer)&&app.rows.size()==refreshRows,"double-clicking disclosure arrow expands only once");
    check(refreshProbe.stops>0&&refreshProbe.stops==refreshProbe.starts&&!refreshProbe.disabled&&!refreshProbe.partialDraws,"list rebuild suppresses intermediate draw callbacks and always resumes redraw");
    RedrawWindow(app.list,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_UPDATENOW);
    check(refreshProbe.memoryDraws>0,"actual layer list paint composes owner-drawn rows in memory before display");
    HDC refreshDC=GetDC(app.list);check(SendMessage(app.list,WM_ERASEBKGND,WPARAM(refreshDC),0)==1,"list defers standalone background erase to completed buffered paint");ReleaseDC(app.list,refreshDC);
    auto refreshedPixels=composite(app.doc);check(app.doc.revision==refreshRevision&&app.history.canUndo()==refreshUndo&&std::memcmp(refreshPixels.pixels.data(),refreshedPixels.pixels.data(),refreshPixels.pixels.size()*4)==0,"repeated group expansion changes no canvas pixels revision or undo");
    ShowWindow(app.list,SW_HIDE);sync();check(!(GetWindowLongPtr(app.list,GWL_STYLE)&WS_VISIBLE),"refresh does not unexpectedly reveal a deliberately hidden layer list");ShowWindow(app.list,SW_SHOW);sync();
    DWORD refreshGDI=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);for(int i=0;i<20;++i)RedrawWindow(app.list,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
    check(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=refreshGDI,"repeated buffered list paints release temporary GDI bitmap and DC objects");
    #include "opacity_refresh_ui_tests.h"
}
