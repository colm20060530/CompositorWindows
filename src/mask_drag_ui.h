// NativeLayerList.swift LayerThumbnailButton.dragMaskCopy and validateDrop.
// Included in namespace chrome. Alt-click is deferred until release so it
// never flashes the solo canvas before a mask drag starts.
struct MaskDrag {
    bool pending=false,active=false,wasAlone=false;
    POINT start{},point{};std::string source,target,documentID;
    uint64_t revision=0;int row=-1;std::wstring previousNotice;
    std::shared_ptr<GrayImage> thumbnail;
};
static MaskDrag maskDrag;
static void cancelMaskDrag(){
    if(!maskDrag.pending)return;auto notice=maskDrag.previousNotice;maskDrag={};
    KillTimer(app.list,95);if(GetCapture()==app.list)ReleaseCapture();
    SetCursor(LoadCursor(nullptr,IDC_ARROW));app.notice=notice;title();InvalidateRect(app.list,nullptr,FALSE);
}
static void updateMaskDrop(POINT point){
    if(!maskDrag.active)return;
    if(maskDrag.documentID!=app.doc.id||maskDrag.revision!=app.doc.revision){cancelMaskDrag();return;}
    maskDrag.point=point;maskDrag.target.clear();maskDrag.row=-1;
    RECT client{};GetClientRect(app.list,&client);
    if(PtInRect(&client,point)){
        auto hit=SendMessage(app.list,LB_ITEMFROMPOINT,0,MAKELPARAM(point.x,point.y));int row=layerListRow(LOWORD(hit));
        if(!HIWORD(hit)&&row>=0&&row<int(app.rows.size())){
            const auto& target=app.doc.layers[app.rows[row].index];
            if(canCopyLayerMask(app.doc,maskDrag.source,target.id)){maskDrag.target=target.id;maskDrag.row=row;}
        }
    }
    bool replacing=!maskDrag.target.empty()&&bool(app.doc.layers[layerIndex(app.doc,maskDrag.target)].mask);
    const auto previousNotice=app.notice;
    app.notice=maskDrag.target.empty()?L"Cannot copy a mask here. Esc cancels.":replacing?L"Release to replace this layer's mask. Esc cancels.":L"Release to copy the mask here. Esc cancels.";
    SetCursor(LoadCursor(nullptr,maskDrag.target.empty()?IDC_NO:IDC_CROSS));if(app.notice!=previousNotice)title();InvalidateRect(app.list,nullptr,FALSE);
}
static void beginMaskDrag(int row,POINT point){
    if(app.pixelMoveBusy||app.pixelMove||retouch||app.levelsWindow)return;
    cancelLayerDrag();cancelMaskDrag();
    if(row<0||row>=int(app.rows.size()))return;
    const auto id=app.doc.layers[app.rows[row].index].id;
    bool alone=maskAloneIndex()>=0&&app.active()->id==id;
    maskDrag.pending=true;maskDrag.wasAlone=alone;maskDrag.start=maskDrag.point=point;
    maskDrag.source=id;maskDrag.documentID=app.doc.id;maskDrag.revision=app.doc.revision;maskDrag.previousNotice=app.notice;
    maskDrag.thumbnail=app.doc.layers[app.rows[row].index].mask;
    suppressAltMenu=true;SetCapture(app.list);
}
static void moveMaskDrag(POINT point){
    if(!maskDrag.pending)return;
    if(!maskDrag.active){
        double dx=point.x-maskDrag.start.x,dy=point.y-maskDrag.start.y;
        if(dx*dx+dy*dy<double(app.u(3))*app.u(3))return;
        maskDrag.active=true;SetTimer(app.list,95,80,nullptr);
    }
    updateMaskDrop(point);
}
static void scrollMaskDrag(){
    if(!maskDrag.active)return;RECT r{};GetClientRect(app.list,&r);
    int step=maskDrag.point.y<app.u(24)?-1:maskDrag.point.y>=r.bottom-app.u(24)?1:0;
    if(step){int top=int(SendMessage(app.list,LB_GETTOPINDEX,0,0));SendMessage(app.list,LB_SETTOPINDEX,std::clamp(top+step,0,std::max(0,int(app.listItems.size())-1)),0);}
    updateMaskDrop(maskDrag.point);
}
static void endMaskDrag(POINT point){
    if(!maskDrag.pending)return;
    if(maskDrag.documentID!=app.doc.id||maskDrag.revision!=app.doc.revision){cancelMaskDrag();return;}
    if(!maskDrag.active){bool alone=maskDrag.wasAlone;auto source=maskDrag.source;cancelMaskDrag();for(int row=0;row<int(app.rows.size());++row)if(app.doc.layers[app.rows[row].index].id==source){chooseLayerRow(row);command(SelectMask);app.viewsMaskAlone=alone;command(ShowMaskAlone);break;}return;}
    updateMaskDrop(point);if(!maskDrag.pending)return;
    auto source=maskDrag.source,target=maskDrag.target;cancelMaskDrag();if(target.empty())return;
    Document next=app.doc;if(!copyLayerMask(next,source,target))return;
    app.maskTarget=target;app.viewsMaskAlone=false;app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();
    commit(std::move(next),LayerSelection{{target},target,target});
}
static void drawMaskDrop(HWND w,HDC dc){
    if(!maskDrag.active)return;
    RECT r{},client{};GetClientRect(w,&client);
    int saved=SaveDC(dc);IntersectClipRect(dc,client.left,client.top,client.right,client.bottom);
    HPEN p=CreatePen(PS_SOLID,app.u(2),RGB(101,173,255));auto old=SelectObject(dc,p);auto b=SelectObject(dc,GetStockObject(NULL_BRUSH));
    if(!maskDrag.target.empty()&&maskDrag.row>=0){r=layerListBodyRect(w,maskDrag.row);Rectangle(dc,2,r.top+1,client.right-2,r.bottom-1);int x=client.right-app.u(13),y=(r.top+r.bottom)/2;
        line(dc,x-app.u(4),y,x+app.u(4),y);line(dc,x,y-app.u(4),x,y+app.u(4));}
    if(maskDrag.thumbnail&&PtInRect(&client,maskDrag.point)){
        int index=layerIndex(app.doc,maskDrag.source);if(index<0){SelectObject(dc,b);SelectObject(dc,old);DeleteObject(p);RestoreDC(dc,saved);return;}
        const auto& image=maskThumbnail(app.doc.layers[size_t(index)]);
        BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=image.width;info.bmiHeader.biHeight=-image.height;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        int x=maskDrag.point.x+app.u(12),y=maskDrag.point.y+app.u(12);
        StretchDIBits(dc,x,y,app.u(24),app.u(30),0,0,image.width,image.height,image.pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);Rectangle(dc,x-1,y-1,x+app.u(24)+1,y+app.u(30)+1);
    }
    SelectObject(dc,b);SelectObject(dc,old);DeleteObject(p);RestoreDC(dc,saved);
}
