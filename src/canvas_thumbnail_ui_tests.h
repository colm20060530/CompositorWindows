{
    auto saved=app.doc;auto selection=app.selection;auto history=app.history;auto target=app.maskTarget;
    Document doc;doc.id=newID();doc.width=100;doc.height=100;doc.active=0;
    Layer l;l.id=newID();l.name=L"Canvas thumbnail";l.x=10;l.y=10;l.width=20;l.height=20;l.image=std::make_shared<Image>(20,20);
    std::fill(l.image->pixels.begin(),l.image->pixels.end(),solid(255,0,0));l.mask=std::make_shared<GrayImage>(8,8,uint8_t(255));
    for(int y=3;y<5;++y)for(int x=3;x<5;++x)l.mask->at(x,y)=0;
    l.maskLinked=false;l.maskPlacement=Placement{50,50,40,40};doc.layers={l};app.doc=doc;app.selection={};app.maskTarget.clear();app.history.clear();sync();
    auto& first=chrome::thumbnail(app.doc.layers[0]);auto& firstMask=chrome::maskThumbnail(app.doc.layers[0]);
    check(first.at(14,8).r==255&&firstMask.at(22,26).r==0&&firstMask.at(2,6).r==255,"layer and independent mask thumbnails show their document coordinates");
    check(chrome::layerDetail(app.doc.layers[0]).find(L"20 × 20 px")!=std::wstring::npos,"layer row identifies displayed dimensions at original scale");
    RedrawWindow(app.list,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);RECT row{};SendMessage(app.list,LB_GETITEMRECT,0,LPARAM(&row));HDC dc=GetDC(app.list);
    auto actual=GetPixel(dc,app.u(32+14),row.top+app.u(8+8));auto actualMask=GetPixel(dc,app.u(101+22),row.top+app.u(10+26));ReleaseDC(app.list,dc);
    check(GetRValue(actual)>240&&GetGValue(actual)<15&&GetRValue(actualMask)<15,"native layer list displays the positioned image and independent mask");
    auto imageCount=l.image.use_count(),maskCount=l.mask.use_count();chrome::thumbnail(app.doc.layers[0]);chrome::maskThumbnail(app.doc.layers[0]);
    check(l.image.use_count()==imageCount&&l.mask.use_count()==maskCount,"thumbnail caches hold weak references to image and mask");
    Layer expired=l;expired.id=newID();expired.image=std::make_shared<Image>(1,1);expired.image->at(0,0)=solid(255,0,0);chrome::thumbnail(expired);expired.image.reset();check(chrome::thumbnail(expired).at(14,8).r!=255,"expired source is not mistaken for an empty image cache hit");chrome::thumbnails.erase(expired.id);
    auto moved=app.doc;moved.layers[0].x=60;moved.layers[0].y=60;commit(moved);
    check(chrome::thumbnail(app.doc.layers[0]).at(14,8).r!=255&&chrome::thumbnail(app.doc.layers[0]).at(37,30).r==255,"native thumbnail updates when layer moves");
    command(Undo);check(chrome::thumbnail(app.doc.layers[0]).at(14,8).r==255,"undo restores canvas-framed thumbnail");
    command(Redo);check(chrome::thumbnail(app.doc.layers[0]).at(37,30).r==255,"redo restores moved thumbnail");
    auto details=app.doc.layers[0];details.width=10;check(chrome::layerDetail(details).find(L"50%")!=std::wstring::npos,"layer row distinguishes transform scale from retained source dimensions");details.maskSourceID=app.doc.layers[0].id;check(chrome::layerDetail(details).find(app.doc.layers[0].name)!=std::wstring::npos,"clipping row names its actual base layer");
    std::fill(app.doc.layers[0].image->pixels.begin(),app.doc.layers[0].image->pixels.end(),solid(0,255,0));++app.doc.layers[0].image->contentVersion;
    auto edited=chrome::thumbnail(app.doc.layers[0]);check(edited.at(37,30).g>0,"in-place pixel edits invalidate thumbnail content cache");
    app.doc.layers[0].mask->at(3,3)=255;app.doc.layers[0].mask->at(4,3)=255;app.doc.layers[0].mask->at(3,4)=255;app.doc.layers[0].mask->at(4,4)=255;++app.doc.layers[0].mask->contentVersion;
    check(chrome::maskThumbnail(app.doc.layers[0]).at(22,26).r==255,"in-place mask edits invalidate independent mask thumbnail cache");
    app.doc.width=200;check(chrome::thumbnail(app.doc.layers[0]).at(37,30).r!=255&&chrome::maskThumbnail(app.doc.layers[0]).at(22,26).r!=0,"canvas aspect change invalidates both thumbnail layouts");
    app.doc=saved;app.selection=selection;app.history=history;app.maskTarget=target;sync();requestRender();check(waitForDisplay(),"thumbnail test restores the original document and its displayed frame");
}
