#pragma once
#include "../src/transform_snap.h"
static void transformSnapTests(){
    Document d;d.id=newID();d.width=300;d.height=200;d.active=0;auto a=layer(100,100,solid(220,60,40)),b=layer(40,40,solid(30,100,200));a.x=a.y=10;b.x=b.y=150;d.layers={a,b};
    SnapPreferences preference;auto targets=transformSnapTargets(d,{0},preference);
    check(targets.xs==std::vector<double>({0,300,150,150,170,190})&&targets.ys==std::vector<double>({0,200,100,150,170,190}),"snap targets preserve source canvas and layer edge-center ordering and exclude moving image");
    preference.enabled=false;check(transformSnapTargets(d,{0},preference).xs.empty(),"disabled master generates no targets");preference.enabled=true;preference.layers=false;
    check(transformSnapTargets(d,{0},preference).xs==std::vector<double>({0,300,150}),"canvas-only snapping retains edges and center");preference.bounds=false;
    check(transformSnapTargets(d,{0},preference).xs.empty(),"both target switches off means no attraction");preference.layers=true;
    targets=transformSnapTargets(d,{0},preference);SnapLines lines;Placement p=a;p.x=47;p.y=20;auto moved=snappedTransformMove(p,targets,5,lines);
    check(moved.x==50&&moved.y==20&&lines.x==150&&!lines.y,"moving right edge snaps to other layer left edge independently of vertical axis");
    p.x=30;moved=snappedTransformMove(p,targets,5,lines);check(moved.x==30&&!lines.x,"outside tolerance leaves move and guide unchanged");
    p.x=50;moved=snappedTransformMove(p,targets,0,lines);check(moved.x==50&&lines.x==150,"exact alignment displays a guide with zero offset");
    SnapTargets origin{{0},{0}};p=a;p.x=4;p.y=6;moved=snappedTransformMove(p,origin,10,lines);check(moved.x==0&&moved.y==0&&lines.x==0&&lines.y==0,"both axes independently align to canvas origin");
    auto tie=transformSnapShift({10,20,30},{8,12},3);check(tie.first==-2&&tie.second==8,"equal distance keeps first source target deterministically");
    check(!transformSnapShift({10,20,30},{12},-1).second&&!transformSnapShift({10,20,30},{12},std::numeric_limits<double>::infinity()).second,"invalid tolerances do not attract");
    p=a;p.x=129;p.width=40;p.y=33;SnapTargets odd{{150.5},{}};moved=snappedTransformMove(p,odd,2,lines);check(moved.x==130.5&&lines.x==150.5,"odd canvas center alignment retains half-pixel translation");
    p=a;p.x=87;p.y=50;p.width=100;p.height=20;p.rotation=90;auto box=transformSnapBox(p);check(std::abs(box.left-127)<1e-9&&std::abs(box.right-147)<1e-9&&std::abs(box.top-10)<1e-9,"rotated moving image uses its axis-aligned corner bounds");
    moved=snappedTransformMove(p,SnapTargets{{150},{}},5,lines);check(std::abs(moved.x-90)<1e-9&&lines.x==150,"rotated moving image edge aligns without changing angle");
    d.layers[1].visible=false;check(transformSnapTargets(d,{0},preference).xs.empty(),"hidden layer is excluded from snap targets");d.layers[1].visible=true;d.layers[1].opacity=0;addMask(d.layers[1],false);
    check(transformSnapTargets(d,{0},preference).xs==std::vector<double>({150,170,190}),"opacity and mask do not change rectangular snap targets");
    Layer group;group.id=newID();group.isGroup=true;group.visible=false;d.layers[1].parentID=group.id;d.layers.push_back(group);check(transformSnapTargets(d,{0},preference).xs.empty(),"hidden parent excludes child snap targets");
    d.layers.back().visible=true;check(transformSnapTargets(d,{0,1},preference).xs.empty(),"all moving group or selected members are excluded");d.layers[1].parentID.clear();d.layers[1].rotation=90;d.layers[1].width=40;d.layers[1].height=20;
    check(transformSnapTargets(d,{0},preference).xs==std::vector<double>({160,170,180}),"other rotated layers supply rounded bounding edges and center");
    targets={{150},{150}};TransformDrag drag{a,{110,60},TransformMode::Resize,3};auto point=snappedTransformResize({147,60},drag,false,false,false,targets,5,lines);auto resized=drag.updated(point,false,false);
    check(point.x==150&&resized.x+resized.width==150&&resized.height==100&&lines.x==150&&!lines.y,"source side handle snaps only dragged edge");
    point=snappedTransformResize({130,60},drag,false,false,false,targets,5,lines);check(point.x==130&&!lines.x,"source resize outside tolerance stays free");
    drag.start={110,110};drag.handle=4;point=snappedTransformResize({147,146},drag,false,false,false,targets,5,lines);resized=drag.updated(point,false,false);
    check(resized.x+resized.width==150&&resized.y+resized.height==150&&lines.x==150&&lines.y==150,"free corner independently snaps both edges");
    point=snappedTransformResize({146,148},drag,true,false,false,targets,5,lines);resized=drag.updated(point,true,false);
    check(std::abs(resized.width-resized.height)<1e-9&&std::abs(resized.y+resized.height-150)<1e-9&&bool(lines.x)!=bool(lines.y),"source proportional corner chooses one nearest axis and retains aspect");
    point=snappedTransformResize({147,146},drag,true,true,false,targets,5,lines);resized=drag.updated(point,true,true);
    check(resized.x+resized.width==150&&resized.y+resized.height==150&&lines.x&&lines.y,"Shift reverses ratio before determining resize snapping axes");
    drag.start={110,60};drag.handle=3;point=snappedTransformResize({147,60},drag,false,false,true,targets,5,lines);resized=drag.updated(point,false,false,true);
    check(resized.x+resized.width==150&&resized.x==-30&&resized.width==180,"symmetric resize snaps dragged edge and preserves original center");
    drag.handle=7;drag.start={10,60};point=snappedTransformResize({3,60},drag,false,false,false,SnapTargets{{0},{}},5,lines);resized=drag.updated(point,false,false);
    check(resized.x==0&&resized.x+resized.width==110,"left edge snapping retains opposite anchor");
    drag.handle=3;drag.start={110,60};point=snappedTransformResize({-8,60},drag,false,false,false,SnapTargets{{-10},{}},5,lines);resized=drag.updated(point,false,false);
    check(resized.x==-10&&resized.width==20&&resized.flipX,"resize through opposite edge snaps flipped dragged side");
    drag.original.rotation=20;point=snappedTransformResize({147,60},drag,false,false,false,targets,5,lines);check(point.x==147&&!lines.x&&!lines.y,"turned resize does not snap per original tests");
    drag.original=a;drag.mode=TransformMode::Rotate;point=snappedTransformResize({147,60},drag,false,false,false,targets,5,lines);check(point.x==147&&!lines.x&&!lines.y,"rotation does not snap to alignment targets");
    for(double zoom:{.25,1.,4.}){p=a;p.x=150+9/zoom;p.width=20;moved=snappedTransformMove(p,SnapTargets{{150},{}},10/zoom,lines);check(lines.x&&moved.x==150,"nine screen points attracts consistently across zoom");}
    check(shortcutDefinitions().size()==178&&shortcutCommand({VK_OEM_1,5},{})==ToggleTransformSnap&&shortcutProblem({}).empty(),"source Ctrl Shift semicolon and three new customizable snap actions have no conflicts");
}
