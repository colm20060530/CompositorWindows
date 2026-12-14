#pragma once
#include "../src/transform_handles.h"
#include <limits>
static void transformHandleTests(const fs::path& root){
    auto pointsNear=[](TransformPoint a,TransformPoint b){return std::hypot(a.x-b.x,a.y-b.y)<1e-7;};
    Placement original;original.x=31;original.y=-19;original.width=200;original.height=100;original.rotation=37;
    // Upstream TransformTests.rotatedResizeKeepsOppositeAnchorAtEveryHandle.
    for(int i=0;i<8;++i)for(bool locked:{false,true}){
        auto unit=TransformHandles[i],start=transformPoint(original,unit);TransformDrag drag{original,start,TransformMode::Resize,i};
        auto next=drag.updated({start.x+34,start.y+17},locked,false);TransformPoint opposite{1-unit.x,1-unit.y};
        check(pointsNear(transformPoint(original,opposite),transformPoint(next,opposite)),"upstream rotated resize keeps opposite corner/edge anchored at every handle");
        check(validHandlePlacement(next)&&(!locked||std::abs(next.width/next.height-2)<1e-7),"upstream eight-handle locked/free resize remains valid and respects aspect");
        auto centered=drag.updated({start.x+34,start.y+17},locked,false,true);
        check(pointsNear(transformPoint(original,{.5,.5}),transformPoint(centered,{.5,.5})),"Alt resize keeps original document center at every rotated handle");
        check(samePlacement(drag.updated(start,locked,false),original),"grabbing a rotated handle without pointer movement does not jump");
    }
    Placement simple;simple.width=100;simple.height=50;
    TransformDrag moved{simple,{40,20},TransformMode::Move};auto result=moved.updated({60,25},true,true);
    check(result.x==20&&result.y==0,"upstream Shift body drag constrains dominant axis");
    TransformDrag rotate{simple,{100,25},TransformMode::Rotate};result=rotate.updated({50,75},true,false);
    check(std::abs(result.rotation-90)<1e-7&&pointsNear(transformPoint(simple,{.5,.5}),transformPoint(result,{.5,.5})),"upstream quarter rotation retains exact center");
    result=rotate.updated({99,45},true,true);check(std::fmod(result.rotation,15)==0,"upstream Shift rotation snaps to fifteen degrees");
    TransformDrag resize{simple,{100,50},TransformMode::Resize,4};result=resize.updated({150,50},true,true);
    check(result.width==150&&result.height==50,"upstream held Shift temporarily disables default ratio lock");
    result=resize.updated({150,50},false,true);check(std::abs(result.width/result.height-2)<1e-7,"Shift enables proportional resize when ratio is otherwise unlocked");
    result=resize.updated({-30,70},false,false);check(result.flipX&&!result.flipY&&result.width==30&&result.height==70&&result.x==-30,"crossing opposite horizontal edge flips source while keeping positive size");
    result=resize.updated({130,-20},false,false);check(!result.flipX&&result.flipY&&result.height==20&&result.y==-20,"crossing opposite vertical edge flips source while keeping positive size");
    result=resize.updated({-30,-20},false,false);check(result.flipX&&result.flipY&&result.x==-30&&result.y==-20,"crossing both opposite edges flips both source axes");
    auto offsetStart=TransformPoint{103,54};TransformDrag offset{simple,offsetStart,TransformMode::Resize,4};
    check(samePlacement(offset.updated(offsetStart,true,false),simple),"pointsNear-handle grab compensates initial pointer offset rather than snapping handle to pointer");
    check(samePlacement(resize.updated({1e9,0},false,false),simple)&&samePlacement(resize.updated({std::numeric_limits<double>::quiet_NaN(),0},false,false),simple),"invalid or excessive pointer input preserves initial valid transform");
    simple.width=400;simple.height=300;simple.rotation=37;TransformGeometry geometry(simple,1.5,37,-21,2);
    for(int i=0;i<8;++i){auto hit=geometry.hit(geometry.handles[i],20);check(hit&&hit->first==TransformMode::Resize&&hit->second==i,"upstream rotated geometry hits every corner and midpoint under zoom pan and DPI");}
    for(int i=0;i<8;i+=2){auto a=geometry.handles[i],b=geometry.handles[(i+2)%8];auto hit=geometry.hit({a.x*.75+b.x*.25,a.y*.75+b.y*.25},20);check(hit&&hit->second==i+1,"upstream rotated full edge routes to its midpoint resize handle");}
    auto hit=geometry.hit(geometry.rotation,20);check(hit&&hit->first==TransformMode::Rotate,"upstream outward rotation stem remains fixed length on screen at high DPI");
    auto center=transformPoint(simple,{.5,.5});check(!geometry.hit({37+center.x*1.5,-21+center.y*1.5},2),"transform body is not misidentified as a resize handle");
    Document d;d.id=newID();d.width=400;d.height=300;d.active=0;d.layers={layer(100,50,solid(220,30,40))};d.layers[0].x=100;d.layers[0].y=80;
    auto source=d.layers[0].image;LayerHandleEdit edit(d,true,1);edit.draft.width=160;edit.draft.height=80;edit.draft.rotation=25;auto preview=edit.preview();
    check(d.layers[0].width==100&&preview.layers[0].width==160&&preview.layers[0].image==source&&d.revision==preview.revision,"upstream transform drafts preserve live document revision and source asset");
    History history;history.push(d);auto changed=preview;check(history.undo(changed)&&changed.layers[0].image==source&&samePlacement(changed.layers[0],d.layers[0])&&!history.canUndo(),"one transform undo restores exact source and original pose");
    check(history.redo(changed)&&samePlacement(changed.layers[0],preview.layers[0]),"one transform redo restores exact final draft");
    auto path=root/L"handles.comp";saveProject(preview,path);auto loaded=loadProject(path);check(samePlacement(loaded.layers[0],preview.layers[0])&&clipboardEqual(composite(loaded),composite(preview)),"handle-transformed raster appearance survives save and reopen");
    addMask(d.layers[0],true);d.layers[0].mask=std::make_shared<GrayImage>(100,50,uint8_t(255));d.layers[0].maskPlacement=static_cast<Placement>(d.layers[0]);d.layers[0].maskPlacement->x+=13;
    auto mask=d.layers[0].mask;LayerHandleEdit linked(d,false,2);linked.draft.x+=20;auto linkPreview=linked.preview();
    check(linkPreview.layers[0].mask==mask&&linkPreview.layers[0].maskPlacement->x==d.layers[0].maskPlacement->x+20,"linked mask follows layer draft without resampling original gray pixels");
    d.layers[0].maskLinked=false;LayerHandleEdit unlinked(d,false,3);unlinked.draft.width*=1.5;auto unlinkedPreview=unlinked.preview();
    check(unlinkedPreview.layers[0].mask==mask&&samePlacement(*unlinkedPreview.layers[0].maskPlacement,*d.layers[0].maskPlacement),"unlinked mask remains in its document placement during image transform");
    check(canHandleTransform(d)&&canHandleTransform(d,true)&&!canHandleTransform(d,false,{"missing"}),"visible image and independent mask support handles while stale selected roots are rejected");
    d.layers[0].visible=false;check(!canHandleTransform(d),"hidden raster has no interactive transform handles");d.layers[0].visible=true;d.layers[0].image.reset();check(!canHandleTransform(d),"upstream blank layer without source raster has no handles");
    auto fractional=original;fractional.x=31.49;fractional.width=200.6;fractional.rotation=37.6;auto rounded=roundedHandlePlacement(fractional);
    check(rounded.x==31&&rounded.width==201&&rounded.rotation==38,"upstream mouse gesture rounds origin dimensions and degrees on release");
    check(shortcutDefinitions().size()==178&&shortcutCommand({'T',ShortcutCtrl},{})==TransformControls&&shortcutDefinition(ShowTransformControls)&&shortcutProblem({}).empty(),"Ctrl T retains stable custom shortcut identity and show-controls action has conflict-free defaults");
}
