// Win32 adaptation of NativeLayerList.swift's native tracking and drop feedback.
// Included in namespace chrome after drawing primitives. No document preview edits.
struct LayerDrag {
    bool pending=false,active=false,deferredSingle=false,copying=false;
    POINT start{},point{};std::set<std::string> ids;std::string pressed,documentID;
    uint64_t revision=0;int row=-1;bool into=false;
    std::optional<LayerDropTarget> target;std::wstring previousNotice;
};
static LayerDrag layerDrag;
static bool suppressAltMenu=false;
static void cancelLayerDrag(){
    if(!layerDrag.pending)return;auto notice=layerDrag.previousNotice;layerDrag={};
    KillTimer(app.list,93);if(GetCapture()==app.list){ReleaseCapture();SetCursor(LoadCursor(nullptr,IDC_ARROW));}
    app.notice=notice;title();InvalidateRect(app.list,nullptr,FALSE);
}
static void updateLayerDrop(POINT point){
    if(!layerDrag.active)return;
    if(layerDrag.documentID!=app.doc.id||layerDrag.revision!=app.doc.revision){cancelLayerDrag();return;}
    layerDrag.point=point;layerDrag.target.reset();layerDrag.row=-1;layerDrag.into=false;
    layerDrag.copying=(GetKeyState(VK_MENU)&0x8000)!=0;if(layerDrag.copying)suppressAltMenu=true;
    RECT client{};GetClientRect(app.list,&client);
    if(PtInRect(&client,point)){
        auto hit=SendMessage(app.list,LB_ITEMFROMPOINT,0,MAKELPARAM(point.x,point.y));int row=layerListRow(LOWORD(hit));
        if(!HIWORD(hit)&&row>=0&&row<int(app.rows.size())){
            RECT r=layerListBlockRect(app.list,row);
            bool group=app.doc.layers[app.rows[row].index].isGroup;
            layerDrag.into=group&&point.y>=r.top+(r.bottom-r.top)/4&&point.y<r.bottom-(r.bottom-r.top)/4;
            if(!layerDrag.into&&(effectListRow(LOWORD(hit))||point.y>=(r.top+r.bottom)/2))++row;
            layerDrag.row=row;
        }else if(app.rows.empty())layerDrag.row=0;
        else {RECT last{};last=layerListBlockRect(app.list,int(app.rows.size())-1);if(point.y>=last.bottom)layerDrag.row=int(app.rows.size());}
        auto target=layerDropTarget(app.doc,app.rows,layerDrag.row,layerDrag.into);
        if(target&&canDropLayers(app.doc,layerDrag.ids,*target,layerDrag.copying))layerDrag.target=target;
    }
    POINT screen=point;ClientToScreen(app.list,&screen);if(projectLayerDrop(screen,layerDrag.ids,false)){app.notice=L"Release to copy layers to this project.";SetCursor(LoadCursor(nullptr,IDC_CROSS));title();InvalidateRect(app.list,nullptr,FALSE);return;}
    app.notice=layerDrag.target?(layerDrag.copying?L"Release to copy layers here. Esc cancels.":L"Release to move layers here. Alt copies; Esc cancels."):L"Cannot drop here. Esc cancels.";
    SetCursor(LoadCursor(nullptr,layerDrag.target?(layerDrag.copying?IDC_CROSS:IDC_SIZEALL):IDC_NO));
    title();InvalidateRect(app.list,nullptr,FALSE);
}
static void beginLayerDrag(int row,POINT point,bool control,bool shift){
    cancelLayerDrag();if(row<0||row>=int(app.rows.size()))return;
    auto id=app.doc.layers[app.rows[row].index].id;
    bool preserve=!control&&!shift&&app.selection.ids.size()>1&&app.selection.ids.count(id);
    chooseLayerRow(row,control,shift,preserve);
    if(!app.selection.ids.count(id))return;
    layerDrag.pending=true;layerDrag.deferredSingle=preserve;layerDrag.start=layerDrag.point=point;
    layerDrag.ids=app.selection.ids;layerDrag.pressed=id;layerDrag.documentID=app.doc.id;layerDrag.revision=app.doc.revision;layerDrag.previousNotice=app.notice;
    if(GetKeyState(VK_MENU)&0x8000)suppressAltMenu=true;
    SetCapture(app.list);
}
static void moveLayerDrag(POINT point){
    if(!layerDrag.pending)return;
    if(!layerDrag.active){
        if(std::abs(point.x-layerDrag.start.x)<std::max(app.u(4),GetSystemMetrics(SM_CXDRAG))&&std::abs(point.y-layerDrag.start.y)<std::max(app.u(4),GetSystemMetrics(SM_CYDRAG)))return;
        layerDrag.active=true;SetTimer(app.list,93,80,nullptr);
    }
    updateLayerDrop(point);
}
static void scrollLayerDrag(){
    if(!layerDrag.active)return;RECT r{};GetClientRect(app.list,&r);int step=layerDrag.point.y<app.u(24)?-1:layerDrag.point.y>=r.bottom-app.u(24)?1:0;
    if(step){int top=int(SendMessage(app.list,LB_GETTOPINDEX,0,0));SendMessage(app.list,LB_SETTOPINDEX,std::clamp(top+step,0,std::max(0,int(app.listItems.size())-1)),0);}
    updateLayerDrop(layerDrag.point);
}
static void endLayerDrag(POINT point){
    if(!layerDrag.pending)return;
    if(!layerDrag.active){auto id=layerDrag.pressed;bool single=layerDrag.deferredSingle;cancelLayerDrag();if(single)for(int row=0;row<int(app.rows.size());++row)if(app.doc.layers[app.rows[row].index].id==id){chooseLayerRow(row);break;}return;}
    updateLayerDrop(point);if(!layerDrag.pending)return;
    POINT screen=point;ClientToScreen(app.list,&screen);if(projectLayerDrop(screen,layerDrag.ids,false)){auto ids=layerDrag.ids;cancelLayerDrag();projectLayerDrop(screen,ids,true);return;}
    auto target=layerDrag.target;auto ids=layerDrag.ids;bool copying=layerDrag.copying;cancelLayerDrag();
    if(!target)return;
    Document next=app.doc;std::map<std::string,std::string> mapping;
    auto selection=dropLayers(next,ids,*target,copying,tr(L" copy"),&mapping);if(selection.ids.empty())return;
    for(const auto& entry:mapping)if(app.collapsedGroups.count(entry.first))app.collapsedGroups.insert(entry.second);
    if(!target->parent.empty())app.collapsedGroups.erase(target->parent);
    app.maskTarget.clear();commit(std::move(next),std::move(selection));
}
static void drawLayerDrop(HWND w,HDC given=nullptr){
    if(!layerDrag.active||!layerDrag.target||layerDrag.row<0)return;
    RECT client{},r{};GetClientRect(w,&client);
    if(layerDrag.row<int(app.rows.size()))r=layerListBlockRect(w,layerDrag.row);
    else if(!app.rows.empty()){r=layerListBlockRect(w,int(app.rows.size())-1);r.top=r.bottom;}else r=client;
    HDC dc=given?given:GetDC(w);int saved=SaveDC(dc);IntersectClipRect(dc,client.left,client.top,client.right,client.bottom);
    COLORREF color=RGB(101,173,255);HPEN pen=CreatePen(PS_SOLID,app.u(2),color);auto old=SelectObject(dc,pen);auto brush=SelectObject(dc,GetStockObject(NULL_BRUSH));
    if(layerDrag.into){Rectangle(dc,2,r.top+1,client.right-2,r.bottom-1);}
    else {int depth=layerDrag.row<int(app.rows.size())?app.rows[layerDrag.row].depth:0;int x=app.u(30+std::min(depth,4)*10),y=std::clamp(int(r.top),2,int(client.bottom)-2);line(dc,x,y,client.right-app.u(4),y);line(dc,x,y-app.u(4),x,y+app.u(4));}
    if(layerDrag.copying){int x=client.right-app.u(14),y=layerDrag.into?(r.top+r.bottom)/2:std::clamp(int(r.top),app.u(8),int(client.bottom)-app.u(8));line(dc,x-app.u(4),y,x+app.u(4),y);line(dc,x,y-app.u(4),x,y+app.u(4));}
    SelectObject(dc,brush);SelectObject(dc,old);DeleteObject(pen);RestoreDC(dc,saved);if(!given)ReleaseDC(w,dc);
}
