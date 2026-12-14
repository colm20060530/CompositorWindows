// NativeLayerList.LayerCell / EditorSession.renameLayer (upstream MIT).
static int renamingRow(){if(layerRename.document!=app.doc.id)return -1;for(int i=0;i<int(app.rows.size());++i)if(app.doc.layers[app.rows[i].index].id==layerRename.owner)return i;return -1;}
static void finishLayerRename(bool keep,bool focusList){
    if(!layerRename.editor)return;auto edit=layerRename.editor;auto owner=layerRename.owner;auto document=layerRename.document;auto revision=layerRename.revision;auto typed=text(edit);
    layerRename={};DestroyWindow(edit); // clear first: destruction can send KILLFOCUS
    if(keep&&app.doc.id==document&&app.doc.revision==revision&&!app.handleEdit){Document next=app.doc;if(renameLayerName(next,owner,typed)){app.history.push(app.doc,next,RenameLayer);next.revision=app.nextRevision++;app.doc=std::move(next);app.notice=L"Ready";sync();}}
    refreshLayerMenus();if(focusList&&IsWindow(app.list))SetFocus(app.list);InvalidateRect(app.list,nullptr,FALSE);
}
static LRESULT CALLBACK layerRenameProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    try{
        if(m==WM_IME_STARTCOMPOSITION)layerRename.composing=true;
        if(m==WM_IME_ENDCOMPOSITION)layerRename.composing=false;
        if(m==WM_KEYDOWN&&(wp==VK_RETURN||wp==VK_ESCAPE)&&!layerRename.composing){finishLayerRename(wp==VK_RETURN,true);return 0;}
        if(m==WM_CHAR&&(wp==VK_RETURN||wp==VK_ESCAPE))return 0;
        if(m==WM_KILLFOCUS&&layerRename.editor==w){finishLayerRename(true,false);return 0;}
        if(m==WM_NCDESTROY)RemoveWindowSubclass(w,layerRenameProc,1);
    }catch(const std::exception& e){finishLayerRename(false,false);error(e);return 0;}
    return DefSubclassProc(w,m,wp,lp);
}
static void layoutLayerRename(){
    if(!layerRename.editor)return;int row=renamingRow();if(row<0||layerRename.revision!=app.doc.revision){finishLayerRename(false,false);return;}
    auto r=layerListBodyRect(app.list,row);RECT client{};GetClientRect(app.list,&client);if(r.bottom<=0||r.top>=client.bottom){finishLayerRename(true,false);return;}
    const auto& entry=app.rows[row];const auto& l=app.doc.layers[entry.index];int left=app.u((l.mask?(l.isGroup?136:143):98)+std::min(entry.depth,4)*10),right=client.right-app.u(6);left=std::max(app.u(30),std::min(left,right-app.u(70)));
    POINT p{left,r.top+app.u(7)};MapWindowPoints(app.list,app.window,&p,1);SetWindowPos(layerRename.editor,HWND_TOP,p.x,p.y,std::max(app.u(40),right-left),app.u(28),SWP_NOACTIVATE);SendMessage(layerRename.editor,WM_SETFONT,WPARAM(app.font),TRUE);
}
static void beginLayerRename(int row){
    if(app.handleEdit||!layerFooterEditable()||!app.active())return;if(row<0)for(int i=0;i<int(app.rows.size());++i)if(app.rows[i].index==app.doc.active)row=i;
    if(row<0||row>=int(app.rows.size()))return;finishLayerRename(false,false);cancelBlend();finishOpacity();finishVisibility();finishDrag();
    auto& l=app.doc.layers[app.rows[row].index];layerRename.document=app.doc.id;layerRename.owner=l.id;layerRename.revision=app.doc.revision;
    HWND edit=CreateWindowEx(WS_EX_CLIENTEDGE,L"EDIT",l.name.c_str(),WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_CLIPSIBLINGS|ES_AUTOHSCROLL,0,0,1,1,app.window,HMENU(InlineLayerName),app.instance,nullptr);
    if(!edit){layerRename={};throw std::runtime_error("Cannot create inline layer name editor.");}layerRename.editor=edit;SetWindowTheme(edit,L"",L"");SetWindowSubclass(edit,layerRenameProc,1,0);SendMessage(edit,EM_SETLIMITTEXT,32767,0);layoutLayerRename();SetFocus(edit);SendMessage(edit,EM_SETSEL,0,-1);refreshLayerMenus();
}
static bool layerRenameKey(MSG& m){
    if(!layerRename.editor||m.hwnd!=layerRename.editor)return false;
    if(m.message==WM_KEYDOWN&&(m.wParam==VK_RETURN||m.wParam==VK_ESCAPE)&&!layerRename.composing){finishLayerRename(m.wParam==VK_RETURN,true);return true;}return false;
}
