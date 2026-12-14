#pragma once
#include "../src/pixel_move.h"
#include "../src/pixel_move_preview.h"
static void pixelMoveTests(const fs::path& root){
    Document d;d.id=newID();d.width=100;d.height=80;d.active=0;d.layers={layer(100,80,solid(0,0,255))};
    for(int y=0;y<80;++y)for(int x=0;x<50;++x)d.layers[0].image->at(x,y)=solid(255,0,0);
    auto rect=[&](int x,int y,int w,int h){return marqueeSelection({x,y,x+w,y+h},MarqueeShape::Rectangle,false,d.width,d.height);};
    d.pixelSelection=rect(10,10,10,10);auto original=d.layers[0].image;auto move=beginPixelMove(d);
    check(bool(move),"upstream selected image starts pixel lift");
    auto first=movedPixels(*move,30.4,0),last=movedPixels(*move,60.2,5,true);auto out=composite(last);
    check(first.pixelSelection->offsetX==30&&first.pixelSelection->offsetY==0,"first preview rounds fractional document offset independently");
    check(last.pixelSelection->contains(70,15)&&!last.pixelSelection->contains(10,10),"upstream document displacement rounds and translates outline");
    check(out.at(15,15).a==0&&out.at(75,20).r==255&&out.at(85,20).b==255&&out.at(5,5).r==255,"upstream move leaves hole, destination red, untouched blue and red");
    check(out.at(45,15).r==255&&out.at(45,15).a==255,"earlier intermediate move leaves no stale destination pixels");
    check(d.layers[0].image==original&&original->at(15,15).a==255&&d.pixelSelection->contains(10,10),"lifting and previews never mutate original document assets");
    check(clipboardEqual(*last.layers[0].image,*movedPixels(*move,60.2,5).layers[0].image),"preview and final commit pixels match exactly");
    History history;history.push(d);auto changed=last;check(history.undo(changed)&&changed.layers[0].image==original&&changed.pixelSelection==d.pixelSelection&&!history.canUndo(),"pixels and outline restore together in exactly one undo");
    check(history.redo(changed)&&clipboardEqual(composite(changed),out),"redo restores same pixel move result");
    auto duplicate=beginPixelMove(d,true);out=composite(movedPixels(*duplicate,60,5,true));check(out.at(15,15).r==255&&out.at(75,20).r==255&&out.at(85,20).b==255,"upstream duplicate preserves source and paints destination in same layer");
    check(movedPixels(*move,.49,-.49).layers[0].image==original&&movedPixels(*move,0,0).pixelSelection==d.pixelSelection,"zero rounded move is exact no-op, even on soft alpha");
    auto overlap=composite(movedPixels(*move,5,0));check(overlap.at(12,12).a==0&&overlap.at(17,12).r==255&&overlap.at(22,12).r==255,"overlapping move clears once then draws immutable lifted pixels");
    auto returned=movedPixels(*move,30,0);returned=movedPixels(*move,5,0);check(clipboardEqual(composite(returned),overlap),"back-and-forth previews do not accumulate resampling or cutting");
    d.pixelSelection=rect(40,0,10,40);auto nudge=movedPixels(*beginPixelMove(d),10,0);out=composite(nudge);check(out.at(45,20).a==0&&out.at(55,20).r==255,"upstream ten-pixel nudge crosses color boundary");
    nudge=movedPixels(*beginPixelMove(d),1,0);check(nudge.pixelSelection->contains(50,20)&&!nudge.pixelSelection->contains(40,20),"one-pixel nudge preserves exact integer distance");
    check(!beginPixelMove(d,false,true)&&!beginPixelMove(d,false,false,true),"mask target and multiple-layer target refuse pixel moves");
    auto blocked=d;blocked.layers[0].visible=false;check(!beginPixelMove(blocked),"hidden layer refuses pixel movement");blocked=d;blocked.layers[0].image.reset();check(!beginPixelMove(blocked),"empty layer without raster refuses pixel movement");
    blocked=d;blocked.pixelSelection.reset();check(!beginPixelMove(blocked),"no selection refuses pixel movement");blocked.pixelSelection=rect(0,0,0,0);check(!beginPixelMove(blocked),"explicit empty selection refuses pixel movement");
    blocked=d;addGroup(blocked,L"Hidden parent",true);blocked.layers[0].visible=false;blocked.active=1;check(!beginPixelMove(blocked),"hidden ancestor refuses child pixel edit");
    auto soft=d;soft.pixelSelection=featherPixelSelection(rect(10,10,20,20),6,100,80);auto softMove=beginPixelMove(soft);auto sm=movedPixels(*softMove,40,0,true);out=composite(sm);double a=soft.pixelSelection->coverage(9.5,20.5);
    check(closeTo(out.at(9,20).a,int(std::lround(255*(1-a))))&&out.at(9,20).a>0&&out.at(9,20).a<255,"feathered source is removed with scalar coverage exactly once");
    check(sm.pixelSelection->feather==6&&sm.pixelSelection->softMask&&closeTo(out.at(49,20).r,255),"soft move preserves feather settings and premultiplied source colors");
    auto softPreview=movedPixels(*softMove,40,0);check(softPreview.pixelSelection->softMask==soft.pixelSelection->softMask&&clipboardEqual(composite(sm),composite(softPreview)),"drag reuses feather cache while committed pixels equal preview");
    // Independent whole-document translation oracle for a transformed, fully
    // selected raster. No target helper is used to construct the expected pose.
    for(int rotation:{0,90,27})for(bool flip:{false,true}){
        Document t; t.id=newID();t.width=300;t.height=240;t.active=0;t.layers={layer(20,16,solid(230,50,30))};auto& l=t.layers[0];l.x=90;l.y=80;l.width=40;l.height=32;l.rotation=rotation;l.flipX=flip;l.flipY=flip;
        t.pixelSelection=marqueeSelection({0,0,300,240},MarqueeShape::Rectangle,false,300,240);auto moved=movedPixels(*beginPixelMove(t),20,12,true);auto expected=t;expected.layers[0].x+=20;expected.layers[0].y+=12;auto actual=composite(moved),oracle=composite(expected);
        int bad=0;for(int y=0;y<240;++y)for(int x=0;x<300;++x){auto p=actual.at(x,y),q=oracle.at(x,y);if(p.a==255&&q.a==255&&p.r!=q.r)++bad;}
        auto center=sourceDocumentPoint(expected.layers[0],10,8,20,16);check(!bad&&actual.at(int(center.first),int(center.second)).r>200,"rotated scaled flipped layer moves in document direction on its own source grid");
        check(moved.layers[0].rotation==rotation&&moved.layers[0].flipX==flip&&moved.layers[0].id==l.id&&moved.layers.size()==1,"transformed move retains source layer identity rotation and flips");
        if(rotation==0)check(clipboardEqual(actual,oracle),"integer local shift exactly matches independently translated whole layer");
    }
    Document smallDoc;smallDoc.id=newID();smallDoc.width=100;smallDoc.height=80;smallDoc.active=0;smallDoc.layers={layer(10,10,solid(240,80,30))};smallDoc.layers[0].x=20;smallDoc.layers[0].y=20;smallDoc.pixelSelection=marqueeSelection({20,20,30,30},MarqueeShape::Rectangle,false,100,80);
    auto grown=movedPixels(*beginPixelMove(smallDoc,true),50,30,true);out=composite(grown);check(out.at(25,25).a==255&&out.at(75,55).a==255&&grown.layers[0].image->width==60,"pixel duplication expands source grid within canvas without clipping to old raster");
    auto clipped=movedPixels(*beginPixelMove(smallDoc),75,0,true);out=composite(clipped);check(out.at(97,25).a==255&&out.at(25,25).a==0&&clipped.layers[0].x==95&&clipped.layers[0].width==5,"target at document edge clips to expanded work extent and trims transparent bounds");
    addMask(smallDoc.layers[0],true);smallDoc.layers[0].mask=std::make_shared<GrayImage>(10,10,uint8_t(255));smallDoc.layers[0].mask->at(5,5)=0;auto maskSource=smallDoc.layers[0].mask;auto masked=movedPixels(*beginPixelMove(smallDoc,true),50,30,true);out=composite(masked);
    check(out.at(25,25).a==0&&out.at(75,55).a==255&&maskSource->at(5,5)==0,"unplaced mask is repadded without moving original hole or changing source mask");
    smallDoc.layers[0].maskPlacement=static_cast<Placement>(smallDoc.layers[0]);auto placed=movedPixels(*beginPixelMove(smallDoc,true),50,30,true);check(placed.layers[0].mask==maskSource&&samePlacement(*placed.layers[0].maskPlacement,*smallDoc.layers[0].maskPlacement),"independent mask keeps exact asset and document placement");
    auto transparent=d;transparent.layers[0].image=std::make_shared<Image>(100,80);auto emptyMove=movedPixels(*beginPixelMove(transparent),10,0,true);check(emptyMove.pixelSelection->offsetX==10&&emptyMove.layers[0].image->width==100,"transparent selected raster can still move its selection without invalid zero-size crop");
    std::atomic<bool> canceled{true};rejects([&]{beginPixelMove(d,false,false,false,&canceled);},"canceled lifting rejects without changing source");rejects([&]{movedPixels(*move,20,0,true,&canceled);},"canceled commit rejects without changing source");
    rejects([&]{movedPixels(*move,std::numeric_limits<double>::infinity(),0);},"nonfinite pixel move rejected");rejects([&]{movedPixels(*move,1000001,0);},"unsafe pixel move distance rejected");
    auto tiny=smallDoc;tiny.layers[0].width=tiny.layers[0].height=.01;auto tinyMove=beginPixelMove(tiny);check(bool(tinyMove),"tiny transformed source can prepare without allocating entire expanded work extent");rejects([&]{movedPixels(*tinyMove,50,0);},"huge source-grid displacement rejects capacity before allocation");check(tiny.layers[0].image==smallDoc.layers[0].image,"capacity failure leaves shared original raster intact");
    auto saved=root/L"pixel-move.comp";saveProject(sm,saved);auto loaded=loadProject(saved);check(clipboardEqual(composite(loaded),composite(sm)),"moved pixels and appearance survive project save/reopen");
    Document large;large.id=newID();large.width=1600;large.height=1000;large.active=0;large.layers={layer(1600,1000,solid(40,80,120))};large.pixelSelection=marqueeSelection({400,250,800,650},MarqueeShape::Rectangle,false,1600,1000);
    auto start=std::chrono::steady_clock::now();auto liftLarge=beginPixelMove(large);auto liftedAt=std::chrono::steady_clock::now();for(int i=0;i<8;++i){auto frame=movedPixels(*liftLarge,20+i*10,10);auto image=composite(frame);if(i==7)check(image.at(405,255).a==0&&image.at(895,645).a==255,"large preview sequence retains moved content without stale holes");}
    auto end=std::chrono::steady_clock::now();std::cout<<"PIXEL-MOVE 1600x1000 lift="<<std::chrono::duration_cast<std::chrono::milliseconds>(liftedAt-start).count()<<" ms; 8 raster+composite frames="<<std::chrono::duration_cast<std::chrono::milliseconds>(end-liftedAt).count()<<" ms\n";
    // Compare the optimized worker against the complete commit renderer,
    // including reentry after source expansion and exact return to the origin.
    for(bool duplicateMode:{false,true})for(int variant=0;variant<6;++variant){
        Document t=d;t.pixelSelection=rect(10,10,12,15);
        if(variant==1)t.pixelSelection=featherPixelSelection(t.pixelSelection,3,t.width,t.height);
        if(variant==2){t.layers[0].rotation=27;t.layers[0].width=82;t.layers[0].height=61;t.layers[0].flipX=true;}
        if(variant==3){addMask(t.layers[0],true);t.layers[0].mask=std::make_shared<GrayImage>(100,80,uint8_t(180));t.layers[0].mask->at(45,30)=0;}
        if(variant==4){t.layers[0].image=std::make_shared<Image>(*t.layers[0].image);for(int y=0;y<80;++y)t.layers[0].image->at(0,y)=Pixel{};}
        if(variant==5)t.pixelSelection=marqueeSelection({0,0,100,80},MarqueeShape::Rectangle,false,100,80);
        auto prepared=beginPixelMove(t,duplicateMode);PixelMovePreview preview;bool same=true,usedIncremental=false;
        auto retained=preview.render(prepared,4,2).image;auto retainedCopy=*retained;
        for(auto offset:{std::pair<int,int>{4,2},{9,6},{48,20},{-25,-30},{0,0},{20,10},{6,3}}){
            auto frame=preview.render(prepared,offset.first,offset.second);same&=clipboardEqual(*frame.image,composite(movedPixels(*prepared,offset.first,offset.second,true)));usedIncremental|=frame.incremental;
        }
        check(same&&clipboardEqual(*retained,retainedCopy),"incremental move/copy matches complete commits across feather transform mask transparent edges expansion and zero return; prior snapshots stay immutable");
        if(variant<4)check(usedIncremental,"interior move/copy uses incremental updates for normal feather transformed and masked images");
    }
    bool blendsEqual=true;
    for(int blend=0;blend<BlendCount;++blend){
        auto t=d;t.pixelSelection=rect(10,10,15,15);Layer below=layer(100,80,solid(30,180,90));t.layers.insert(t.layers.begin(),below);t.active=1;t.layers[1].blend=Blend(blend);t.layers[1].opacity=.65;
        auto above=layer(100,80,solid(180,90,40));above.opacity=.2;t.layers.push_back(above);
        auto prepared=beginPixelMove(t);PixelMovePreview preview;preview.render(prepared,4,3);auto frame=preview.render(prepared,48,30);
        blendsEqual&=frame.incremental&&clipboardEqual(*frame.image,composite(movedPixels(*prepared,48,30,true)));
    }
    check(blendsEqual,"regional previews recompose both sides of active layer and all 24 blend modes exactly");
    auto clipDoc=d;clipDoc.pixelSelection=rect(10,10,15,15);auto clippedTop=layer(100,80,solid(70,120,30));clippedTop.maskSourceID=clipDoc.layers[0].id;clipDoc.layers.push_back(clippedTop);
    auto clipMove=beginPixelMove(clipDoc);PixelMovePreview clipPreview;clipPreview.render(clipMove,4,3);auto clipFrame=clipPreview.render(clipMove,45,30);
    check(clipFrame.incremental&&clipboardEqual(*clipFrame.image,composite(movedPixels(*clipMove,45,30,true))),"incremental active base updates dependent clipping layer without stale alpha");
    for(auto dimensions:{std::pair<int,int>{1600,1000},{3840,2160}}){
        auto benchmark=large;benchmark.width=dimensions.first;benchmark.height=dimensions.second;benchmark.layers[0]=layer(benchmark.width,benchmark.height,solid(40,80,120));
        auto prepared=beginPixelMove(benchmark);PixelMovePreview preview;preview.render(prepared,20,10);
        auto baselineStart=std::chrono::steady_clock::now();for(int i=0;i<8;++i)composite(movedPixels(*prepared,30+i*10,20));auto baselineEnd=std::chrono::steady_clock::now();
        auto previewStart=std::chrono::steady_clock::now();std::shared_ptr<Image> finalFrame;for(int i=0;i<8;++i)finalFrame=preview.render(prepared,30+i*10,20).image;auto previewEnd=std::chrono::steady_clock::now();
        check(clipboardEqual(*finalFrame,composite(movedPixels(*prepared,100,20,true))),"large incremental benchmark ends at exact committed pixels");
        std::cout<<"PIXEL-PREVIEW "<<benchmark.width<<"x"<<benchmark.height<<" 400x400 selection; 8 full frames="<<std::chrono::duration_cast<std::chrono::microseconds>(baselineEnd-baselineStart).count()<<" us; 8 incremental frames incl immutable snapshots="<<std::chrono::duration_cast<std::chrono::microseconds>(previewEnd-previewStart).count()<<" us\n";
    }
}
