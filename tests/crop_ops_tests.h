#include "../src/crop_ops.h"
// Cases translated from upstream CropTests.swift, plus Windows budgets and
// source/mask/persistence checks. Expected bounds are explicit fixtures.
static void cropOpsTests(const fs::path& root){
    CropDrag create{{100,100},{},-2};auto reverse=create.updated({20,60},2.);
    check(reverse==CropRect{20,60,80,40},"reverse ratio crop uses standardized integer bounds");
    check(CropDrag{{40,70},reverse,-1}.updated({30,40})==CropRect{10,30,80,40},"crop move preserves dimensions");
    check(CropDrag{{50,40},{},-2}.updated({70,50},2.,true)==CropRect{30,30,40,20},"Alt creation grows symmetrically from initial center");
    for(int i=0;i<8;++i){auto h=CropHandles[i];CropPoint p{20+h.x*80,60+h.y*40};CropDrag drag{p,reverse,i};
        auto next=drag.updated({p.x+(h.x*2-1)*20,p.y+(h.y*2-1)*10},2.);
        check(validCrop(next)&&!(next==reverse)&&std::abs(next.width/next.height-2)<.05,"all eight crop handles preserve requested ratio");
        auto sym=drag.updated({p.x+(h.x*2-1)*20,p.y+(h.y*2-1)*10},{},true);
        check(sym.x+sym.width/2==60&&sym.y+sym.height/2==80,"all eight Alt resize handles preserve original center");
        auto grabbed=drag;grabbed.start.x+=3;grabbed.start.y-=2;
        check(grabbed.updated(grabbed.start)==reverse,"crop handle grab offset does not jump at drag start");
    }
    check(CropDrag{{70,50},{10,10,60,40},4}.updated({0,0})==CropRect{0,0,10,10},"crossing opposite corner keeps positive crop dimensions");
    CropSnap snap{{0,200,50,150},{0,100,20,80},6};CropRect r{10,10,60,40};
    CropDrag move{{30,30},r,-1},resize{{70,50},r,4};
    check(snap.apply(move.updated({26,34}),move,{26,34})==CropRect{0,20,60,40},"crop move snaps closest edges independently");
    check(snap.apply(resize.updated({146,83}),resize,{146,83})==CropRect{10,10,140,70},"crop corner snaps dragged edges to layer targets");
    check(snap.apply(resize.updated({120,60}),resize,{120,60})==CropRect{10,10,110,50},"crop edges outside tolerance stay free");
    check(snap.apply({10,10,138,69},resize,{148,79},2.)==CropRect{10,10,138,69},"ratio resize bypasses snapping to retain ratio");
    CropDrag anchor{{52,18},{},-2};check(snap.apply(anchor.updated({147,82}),anchor,{147,82})==CropRect{52,18,98,62},"new crop snaps dragged edges without moving initial anchor");
    check(snap.apply(anchor.updated({147,82},{},true),anchor,{147,82},{},true)==CropRect{-46,-44,196,124},"symmetric crop snapping mirrors the snapped edge");
    for(int i=0;i<7;++i){auto ratio=cropRatio(i,1000,500);check(i==0?!ratio:ratio&&*ratio>0,"all seven crop presets have usable geometry");}
    check(!validCrop({0,0,MaxSide,MaxSide})&&!validCrop({1000001,0,1,1})&&!validCrop({0,0,0,1})&&!validCrop({NAN,0,1,1}),"crop rejects invalid positions dimensions and Windows pixel budgets");
    Document doc;doc.id=newID();doc.width=100;doc.height=50;doc.active=0;doc.resolution=144;
    Layer l;l.id=newID();l.name=L"Crop fixture";l.width=100;l.height=50;l.image=std::make_shared<Image>(100,50);l.image->at(8,4)=solid(23,69,113);addMask(l,true);l.maskLinked=false;l.maskPlacement=Placement{1,2,100,50};doc.layers.push_back(l);
    auto before=doc;History history;history.push(doc);
    check(cropCanvas(doc,{8,4,32,16})&&doc.width==32&&doc.height==16&&doc.layers[0].x==-8&&doc.layers[0].y==-4,"crop translates exact bounds without resampling");
    check(doc.layers[0].image==l.image&&doc.layers[0].mask==l.mask&&doc.layers[0].maskPlacement->x==-7&&doc.layers[0].maskPlacement->y==-2&&doc.resolution==144,"crop retains source identity independent mask placement and resolution");
    auto color=solid(23,69,113);auto samePixel=[&](Pixel p){return std::memcmp(&p,&color,4)==0;};
    auto output=composite(doc);check(samePixel(output.at(0,0)),"crop composite samples expected original coordinate");
    check(history.undo(doc)&&doc.width==100&&doc.layers[0].x==0&&doc.layers[0].image==l.image,"one crop undo restores canvas and same source pixels");
    check(history.redo(doc)&&doc.width==32&&doc.layers[0].x==-8,"crop redo restores committed bounds");
    check(cropCanvas(doc,{-8,-4,100,50})&&doc.layers[0].x==0&&doc.layers[0].y==0&&samePixel(composite(doc).at(8,4)),"expanding cropped canvas restores retained off-canvas artwork");
    check(!cropCanvas(doc,{0,0,100,50}),"unchanged crop does not create edit");
    check(cropCanvas(doc,{-20,10,100,50})&&doc.layers[0].x==20&&doc.layers[0].y==-10,"same-size shifted crop is an edit");
    check(cropCanvas(doc,{-10,-10,140,80})&&doc.layers[0].x==30&&doc.layers[0].y==0&&composite(doc).at(0,0).a==0,"expanded crop exposes transparent extension");
    auto folder=root/L"crop-roundtrip.comp";saveProject(doc,folder);auto reload=loadProject(folder);
    check(reload.width==140&&reload.height==80&&reload.layers[0].x==30&&reload.layers[0].maskPlacement->x==31&&samePixel(reload.layers[0].image->at(8,4)),"cropped bounds source pixels and mask origin survive project reopen");
    auto stable=doc;bool rejected=false;try{cropCanvas(doc,{0,0,0,1});}catch(...){rejected=true;}
    check(rejected&&doc.width==stable.width&&doc.layers[0].image==stable.layers[0].image,"invalid crop rejects atomically before document mutation");
}
