// NativeLayerList.Coordinator.contextMenu / validateMenuItem / menu(for:), MIT.
// Included inside chrome after effect rows. Each item retains its source target.
static int lastLayerContextCommand=0;
// Smoke diagnostics observe the actual native popup; they never select commands.
static HMENU trackingLayerContextMenu=nullptr;
static bool contextCommandEnabled(int id){
    if(id==Visibility)return layerFooterEditable()&&app.active();
    if(id==ToggleClipping)return layerFooterEditable()&&canToggleClipping(app.doc,app.doc.active);
    auto state=GetMenuState(editorMenu(),id,MF_BYCOMMAND);return state!=UINT(-1)&&!(state&(MF_DISABLED|MF_GRAYED));
}
static HMENU layerContextMenu(){
    auto l=app.active();if(!l)return nullptr;refreshLayerMenus();HMENU menu=CreatePopupMenu();if(!menu)throw std::runtime_error("Cannot create layer context menu.");
    auto add=[&](HMENU target,int id,const wchar_t* label,bool allowed=true){AppendMenu(target,MF_STRING|(allowed&&contextCommandEnabled(id)?MF_ENABLED:MF_GRAYED),id,tr(label));};
    add(menu,Duplicate,L"Duplicate Layer");add(menu,RenameLayer,L"Rename Layer…",!multipleLayers());
    add(menu,maskSelected()&&!multipleLayers()?DeleteMask:DeleteLayer,maskSelected()&&!multipleLayers()?L"Delete Mask":multipleLayers()?L"Delete selected layers":L"Delete Layer");
    AppendMenu(menu,MF_SEPARATOR,0,nullptr);add(menu,ToggleClipping,l->maskSourceID.empty()?L"Create clipping mask":L"Release clipping mask");add(menu,GroupActive,L"Group selected layers");
    if(l->isGroup)add(menu,Ungroup,L"Ungroup Layers");add(menu,MoveOut,L"Move out of folder");add(menu,MergeLayers,multipleLayers()?L"Merge selected layers":l->isGroup?L"Merge group":L"Merge down");
    AppendMenu(menu,MF_SEPARATOR,0,nullptr);HMENU masks=CreatePopupMenu();if(!masks){DestroyMenu(menu);throw std::runtime_error("Cannot create mask submenu.");}
    add(masks,AddRevealMask,L"Reveal All (White)");add(masks,AddHideMask,L"Hide All (Black)");AppendMenu(menu,MF_POPUP|(!l->mask&&!multipleLayers()&&layerFooterEditable()?MF_ENABLED:MF_GRAYED),UINT_PTR(masks),tr(L"Add Mask"));
    add(menu,ToggleMask,l->maskEnabled?L"Disable Mask":L"Enable Mask");add(menu,DeleteMask,L"Delete Mask");add(menu,ToggleMaskLink,l->maskLinked?L"Unlink Mask":L"Link Mask",!l->isGroup&&!l->adjustment);
    AppendMenu(menu,MF_SEPARATOR,0,nullptr);add(menu,Visibility,l->visible?L"Hide Layer":L"Show Layer");refreshShortcutMenus(menu);return menu;
}
static bool layerContextAction(int id){
    if(!layerFooterEditable()||!app.active()||!contextCommandEnabled(id))return false;
    if(id==RenameLayer&&multipleLayers())return false;
    if(id==Visibility){Document next=app.doc;next.layers[next.active].visible=!next.layers[next.active].visible;commit(std::move(next),app.selection);return true;}
    if(id==ToggleClipping){Document next=app.doc;if(toggleClipping(next,next.active))commit(std::move(next),app.selection);return true;}
    if(id==MoveOut){Document next=app.doc;auto l=app.active();if(l->parentID.empty())return false;auto parent=next.layers[layerIndex(next,l->parentID)];if(placeLayer(next,next.active,parent.parentID,parent.id))commit(std::move(next),app.selection);return true;}
    if(id==Ungroup){auto group=app.active()->id;LayerSelection selection;for(const auto& l:app.doc.layers)if(l.parentID==group){selection.ids.insert(l.id);if(selection.primary.empty())selection.primary=selection.anchor=l.id;}Document next=app.doc;ungroup(next);next.active=layerIndex(next,selection.primary);app.collapsedGroups.erase(group);commit(std::move(next),std::move(selection));return true;}
    if(id==ToggleMask||id==DeleteMask||id==AddRevealMask||id==AddHideMask){app.maskTarget.clear();app.viewsMaskAlone=false;sync();}
    switch(id){case Duplicate:case RenameLayer:case DeleteLayer:case DeleteMask:case ToggleClipping:case GroupActive:case Ungroup:case MoveOut:case MergeLayers:case AddRevealMask:case AddHideMask:case ToggleMask:case ToggleMaskLink:command(id);return true;default:return false;}
}
static void prepareLayerContext(int row,POINT p){
    auto e=app.rows[row];auto layer=app.doc.layers[e.index];auto r=layerListBodyRect(app.list,row);int indent=std::min(e.depth,4)*10;int y=p.y-r.top,mx=maskThumbnailLeft(layer,e.depth);
    bool mask=layer.mask&&p.x>=mx&&p.x<mx+app.u(32)&&y>=app.u(10)&&y<app.u(50);
    bool pixels=!layer.isGroup&&p.x>=app.u(32+indent)&&p.x<app.u(88+indent)&&y>=app.u(8)&&y<app.u(52);
    bool contextSelection=app.selection.ids.count(layer.id)!=0;auto previousMask=app.maskTarget;
    if(contextSelection&&!mask&&!pixels){
        app.effectSelection.reset();cancelBlend();finishVisibility();finishOpacity();finishDrag();selectLayerRow(app.doc,app.selection,app.rows,row,false,false,true);
        if(previousMask!=layer.id||multipleLayers())app.maskTarget.clear();
    }else chooseLayerRow(row,false,false,false);
    if(mask&&app.active()&&app.active()->id==layer.id)app.maskTarget=layer.id;
    else if(contextSelection&&!pixels&&previousMask==layer.id&&!multipleLayers())app.maskTarget=previousMask;
    sync();SetFocus(app.list);
}
static void showLayerContext(int row,POINT anchor){
    lastLayerContextCommand=0;
    if(!layerFooterEditable()||row<0||row>=int(app.rows.size()))return;
    const auto document=app.doc.id,owner=app.doc.layers[app.rows[row].index].id,target=app.maskTarget;auto revision=app.doc.revision;auto contextSelection=app.selection.ids;
    struct Owner {HMENU menu;~Owner(){trackingLayerContextMenu=nullptr;if(menu){darkmenu::forget(menu);DestroyMenu(menu);}}} popup{layerContextMenu()};if(!popup.menu)return;
    if(app.smoke)trackingLayerContextMenu=popup.menu;
    SendMessage(app.tooltip,TTM_POP,0,0);int id=TrackPopupMenu(popup.menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,anchor.x,anchor.y,0,app.window,nullptr);PostMessage(app.window,WM_NULL,0,0);
    lastLayerContextCommand=id;
    if(app.doc.id!=document||app.doc.revision!=revision||!app.active()||app.active()->id!=owner||app.maskTarget!=target||app.selection.ids!=contextSelection)return;
    if(id)layerContextAction(id);
}
static bool layerContextMessage(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(layerRename.editor&&(m==WM_VSCROLL||m==WM_HSCROLL||m==WM_MOUSEWHEEL))finishLayerRename(true,false);
    bool keyboard=m==WM_KEYDOWN&&(wp==VK_APPS||(wp==VK_F10&&(GetKeyState(VK_SHIFT)&0x8000)));
    if(m!=WM_RBUTTONDOWN&&m!=WM_RBUTTONUP&&m!=WM_RBUTTONDBLCLK&&m!=WM_CONTEXTMENU&&!keyboard)return false;
    if(layerRename.editor)finishLayerRename(true,true);
    if(!layerFooterEditable())return true;POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};bool keyAnchor=keyboard||(m==WM_CONTEXTMENU&&p.x==-1&&p.y==-1);
    if(keyAnchor){int item=int(SendMessage(w,LB_GETCURSEL,0,0));int row=layerListRow(item);if(row<0)return true;auto r=layerListBodyRect(w,row);p={app.u(150),(r.top+r.bottom)/2};}
    else if(m==WM_CONTEXTMENU)ScreenToClient(w,&p);
    auto hit=SendMessage(w,LB_ITEMFROMPOINT,0,MAKELPARAM(p.x,p.y));if(HIWORD(hit))return true;
    RECT item{};if(SendMessage(w,LB_GETITEMRECT,LOWORD(hit),LPARAM(&item))==LB_ERR||p.y<item.top||p.y>=item.bottom)return true;
    if(effectListRow(LOWORD(hit))){if(keyAnchor||m==WM_CONTEXTMENU){effectListMessage(w,WM_RBUTTONUP,0,MAKELPARAM(p.x,p.y));return true;}return false;}
    int row=layerListRow(LOWORD(hit));if(row<0)return true;
    if(!keyAnchor)prepareLayerContext(row,p);if(m==WM_RBUTTONDOWN||m==WM_RBUTTONDBLCLK)return true;
    POINT screen=p;ClientToScreen(w,&screen);showLayerContext(row,screen);return true;
}
