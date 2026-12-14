// NativeLayerList.swift LayerEffectRow: own selection, visibility and Alt-copy.
// Included inside chrome, after native layer/mask tracking helpers.
static bool effectListBusy(){return app.handleEdit||app.pixelMoveBusy||app.pixelMove||retouch||app.levelsWindow;}
static void selectListEffect(int row,EffectKind kind,bool editing=false){
    if(effectListBusy()||row<0||row>=int(app.rows.size()))return;
    auto id=app.doc.layers[app.rows[row].index].id;if(!hasEffect(app.doc.layers[app.rows[row].index],kind))return;
    chooseLayerRow(row);app.maskTarget.clear();app.effectSelection=EffectSelection{id,kind};sync();SetFocus(app.list);
    if(editing){showEffectsSheet(kind);if(effectSelected())SetFocus(app.list);}
}
static void toggleListEffect(int row,EffectKind kind){
    if(effectListBusy()||row<0||row>=int(app.rows.size()))return;
    cancelBlend();finishVisibility();finishOpacity();finishDrag();auto id=app.doc.layers[app.rows[row].index].id;
    Document next=app.doc;if(toggleSingleEffect(next,id,kind))commit(std::move(next),app.selection);
}
struct EffectDrag {bool pending=false,active=false;POINT start{},point{};std::string source,target,documentID;EffectKind kind=EffectKind::Stroke;uint64_t revision=0;int row=-1;std::wstring notice;};
static EffectDrag effectDrag;
static void cancelEffectDrag(){if(!effectDrag.pending)return;auto notice=effectDrag.notice;effectDrag={};KillTimer(app.list,97);if(GetCapture()==app.list)ReleaseCapture();SetCursor(LoadCursor(nullptr,IDC_ARROW));app.notice=notice;title();InvalidateRect(app.list,nullptr,FALSE);}
static void updateEffectDrop(POINT point){
    if(!effectDrag.active)return;if(effectDrag.documentID!=app.doc.id||effectDrag.revision!=app.doc.revision){cancelEffectDrag();return;}
    effectDrag.point=point;effectDrag.target.clear();effectDrag.row=-1;RECT client{};GetClientRect(app.list,&client);
    if(PtInRect(&client,point)){auto hit=SendMessage(app.list,LB_ITEMFROMPOINT,0,MAKELPARAM(point.x,point.y));int row=layerListRow(LOWORD(hit));if(!HIWORD(hit)&&row>=0){const auto& l=app.doc.layers[app.rows[row].index];if(canCopyEffect(app.doc,effectDrag.source,l.id,effectDrag.kind)){effectDrag.target=l.id;effectDrag.row=row;}}}
    auto notice=effectDrag.target.empty()?L"Cannot copy an effect here. Esc cancels.":hasEffect(app.doc.layers[app.rows[effectDrag.row].index],effectDrag.kind)?L"Release to replace this effect only. Esc cancels.":L"Release to copy this effect only. Esc cancels.";
    if(app.notice!=notice){app.notice=notice;title();}SetCursor(LoadCursor(nullptr,effectDrag.target.empty()?IDC_NO:IDC_CROSS));InvalidateRect(app.list,nullptr,FALSE);
}
static void beginEffectDrag(int row,EffectKind kind,POINT point){
    if(effectListBusy())return;cancelLayerDrag();cancelMaskDrag();cancelEffectDrag();if(row<0||row>=int(app.rows.size()))return;
    auto id=app.doc.layers[app.rows[row].index].id;if(!hasEffect(app.doc.layers[app.rows[row].index],kind))return;
    effectDrag.pending=true;effectDrag.start=effectDrag.point=point;effectDrag.source=id;effectDrag.kind=kind;effectDrag.documentID=app.doc.id;effectDrag.revision=app.doc.revision;effectDrag.notice=app.notice;suppressAltMenu=true;SetFocus(app.list);SetCapture(app.list);
}
static void moveEffectDrag(POINT point){
    if(!effectDrag.pending)return;if(!effectDrag.active){double x=point.x-effectDrag.start.x,y=point.y-effectDrag.start.y;if(x*x+y*y<double(app.u(3))*app.u(3))return;
        if(!(GetKeyState(VK_MENU)&0x8000)){cancelEffectDrag();return;}effectDrag.active=true;SetTimer(app.list,97,80,nullptr);}
    updateEffectDrop(point);
}
static void scrollEffectDrag(){if(!effectDrag.active)return;RECT r{};GetClientRect(app.list,&r);int step=effectDrag.point.y<app.u(24)?-1:effectDrag.point.y>=r.bottom-app.u(24)?1:0;if(step){int top=int(SendMessage(app.list,LB_GETTOPINDEX,0,0));SendMessage(app.list,LB_SETTOPINDEX,std::clamp(top+step,0,std::max(0,int(app.listItems.size())-1)),0);}updateEffectDrop(effectDrag.point);}
static void endEffectDrag(POINT point){
    if(!effectDrag.pending)return;if(effectDrag.documentID!=app.doc.id||effectDrag.revision!=app.doc.revision){cancelEffectDrag();return;}
    if(!effectDrag.active){auto source=effectDrag.source;auto kind=effectDrag.kind;cancelEffectDrag();for(int r=0;r<int(app.rows.size());++r)if(app.doc.layers[app.rows[r].index].id==source){selectListEffect(r,kind);break;}return;}
    updateEffectDrop(point);if(!effectDrag.pending)return;auto state=effectDrag;cancelEffectDrag();if(state.target.empty())return;
    Document next=app.doc;bool changed=copySingleEffect(next,state.source,state.target,state.kind);next.active=layerIndex(next,state.target);
    app.maskTarget.clear();app.viewsMaskAlone=false;app.effectSelection=EffectSelection{state.target,state.kind};LayerSelection selection{{state.target},state.target,state.target};
    if(changed)commit(std::move(next),std::move(selection));else{app.doc.active=next.active;app.selection=std::move(selection);sync();requestRender();}
}
static void drawEffectDrop(HWND w,HDC dc){
    if(!effectDrag.active)return;RECT client{};GetClientRect(w,&client);int saved=SaveDC(dc);IntersectClipRect(dc,0,0,client.right,client.bottom);
    auto pen=CreatePen(PS_SOLID,app.u(2),RGB(101,173,255));auto p=SelectObject(dc,pen);auto b=SelectObject(dc,GetStockObject(NULL_BRUSH));
    if(!effectDrag.target.empty()){auto r=layerListBodyRect(w,effectDrag.row);Rectangle(dc,2,r.top+1,client.right-2,r.bottom-1);int x=client.right-app.u(14),y=(r.top+r.bottom)/2;line(dc,x-app.u(4),y,x+app.u(4),y);line(dc,x,y-app.u(4),x,y+app.u(4));}
    if(PtInRect(&client,effectDrag.point)){int width=std::min(app.u(154),int(client.right)-4),x=std::clamp(int(effectDrag.point.x)+app.u(12),2,std::max(2,int(client.right)-width-2)),y=effectDrag.point.y+app.u(12);RECT r{x,y,x+width,y+app.u(26)};fillRect(dc,r,selected);Rectangle(dc,r.left,r.top,r.right,r.bottom);r.left+=app.u(8);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,text);SelectObject(dc,app.font);auto label=L"+  "+std::wstring(tr(effectTitle(effectDrag.kind)));DrawText(dc,label.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);}
    SelectObject(dc,b);SelectObject(dc,p);DeleteObject(pen);RestoreDC(dc,saved);
}
static void drawEffectRow(const DRAWITEMSTRUCT& d,const EffectListItem& item){
    const auto& entry=app.rows[item.layerRow];const auto& l=app.doc.layers[entry.index];auto kind=*item.effect;
    bool chosen=effectSelected()&&app.effectSelection->layerID==l.id&&app.effectSelection->kind==kind;fillRect(d.hDC,d.rcItem,chosen?selected:panel);
    int indent=std::min(entry.depth,4)*10,x=d.rcItem.left+app.u(38+indent),y=(d.rcItem.top+d.rcItem.bottom)/2;bool enabled=l.effects->items[int(kind)]->enabled;
    auto pen=CreatePen(PS_SOLID,app.u(1),muted);auto p=SelectObject(d.hDC,pen);auto b=SelectObject(d.hDC,GetStockObject(NULL_BRUSH));Ellipse(d.hDC,x+app.u(2),y-app.u(4),x+app.u(18),y+app.u(4));if(enabled)Ellipse(d.hDC,x+app.u(8),y-app.u(2),x+app.u(12),y+app.u(2));else line(d.hDC,x+app.u(3),y+app.u(6),x+app.u(17),y-app.u(6));SelectObject(d.hDC,b);SelectObject(d.hDC,p);DeleteObject(pen);
    SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,enabled?text:muted);SelectObject(d.hDC,app.font);RECT r{x+app.u(28),d.rcItem.top,d.rcItem.right-app.u(8),d.rcItem.bottom};DrawText(d.hDC,tr(effectTitle(kind)),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
    if(chosen&&(d.itemState&ODS_FOCUS)){RECT focus=d.rcItem;InflateRect(&focus,-2,-2);DrawFocusRect(d.hDC,&focus);}
}
static bool effectListMessage(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(effectDrag.pending){if(m==WM_MOUSEMOVE){moveEffectDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return true;}if(m==WM_LBUTTONUP){endEffectDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return true;}if(m==WM_CAPTURECHANGED||m==WM_CANCELMODE||m==WM_KILLFOCUS){cancelEffectDrag();return true;}if(m==WM_TIMER&&wp==97){scrollEffectDrag();return true;}if(m==WM_KEYDOWN&&wp==VK_ESCAPE){cancelEffectDrag();return true;}if(m==WM_SETCURSOR){SetCursor(LoadCursor(nullptr,!effectDrag.active?IDC_ARROW:effectDrag.target.empty()?IDC_NO:IDC_CROSS));return true;}}
    if(layerDrag.pending||maskDrag.pending||app.visibilityBefore)return false;
    if(m==WM_KEYDOWN&&wp==VK_ESCAPE&&effectSelected()){app.effectSelection.reset();sync();return true;}
    if(m!=WM_LBUTTONDOWN&&m!=WM_LBUTTONDBLCLK&&m!=WM_LBUTTONUP&&m!=WM_RBUTTONDOWN&&m!=WM_RBUTTONUP)return false;
    auto hit=SendMessage(w,LB_ITEMFROMPOINT,0,lp);if(HIWORD(hit)||!effectListRow(LOWORD(hit)))return false;
    const auto item=app.listItems[LOWORD(hit)];int row=item.layerRow;auto kind=*item.effect;if(effectListBusy())return true;
    bool alt=(GetKeyState(VK_MENU)&0x8000)&&!(GetKeyState(VK_CONTROL)&0x8000);int x=GET_X_LPARAM(lp),eye=app.u(38+std::min(app.rows[row].depth,4)*10);bool eyeHit=x>=eye&&x<eye+app.u(20);
    if(m==WM_LBUTTONDOWN&&alt){beginEffectDrag(row,kind,{x,GET_Y_LPARAM(lp)});return true;}
    if(m==WM_LBUTTONDOWN){SetFocus(w);if(eyeHit)toggleListEffect(row,kind);else selectListEffect(row,kind);return true;}
    if(m==WM_LBUTTONDBLCLK){if(!eyeHit)selectListEffect(row,kind,true);return true;}
    if(m==WM_RBUTTONDOWN){selectListEffect(row,kind);return true;}
    if(m==WM_RBUTTONUP){selectListEffect(row,kind);auto menu=CreatePopupMenu();AppendMenu(menu,MF_STRING,1,tr(L"Edit effect..."));AppendMenu(menu,MF_STRING,2,tr(L"Show / hide effect"));AppendMenu(menu,MF_STRING,3,tr(L"Delete selected effect"));POINT pt{x,GET_Y_LPARAM(lp)};ClientToScreen(w,&pt);int action=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,app.window,nullptr);darkmenu::forget(menu);DestroyMenu(menu);if(action==1)selectListEffect(row,kind,true);if(action==2)toggleListEffect(row,kind);if(action==3)command(DeleteLayer);return true;}
    return true;
}
