#include "../src/appearance_input.h"
static void appearanceInputTests(const fs::path& root){
    OpacityDigits digits;
    for(int n=0;n<10;++n)check(digits.type(n,10.+n)==(n?10*n:100),"digit assigns Photoshop tens percent");
    check(digits.type(4,30)==40&&digits.type(5,30.3)==45,"quick digits assign exact percent");
    check(digits.type(0,40)==100&&digits.type(5,40.2)==5,"leading zero assigns five percent");
    check(digits.type(0,50)==100&&digits.type(0,50.2)==1,"double zero clamps to source minimum one percent");
    check(digits.type(1,60)==10&&digits.type(2,60.6)==20,"600ms boundary starts new pair");
    check(digits.type(3,70)==30&&digits.type(4,70.1)==34&&digits.type(5,70.2)==50,"completed pair is consumed before next digit");
    check(digits.type(-1,80)==-1&&digits.type(10,80)==-1&&digits.type(1,NAN)==-1,"invalid digit and nonfinite time rejected");
    Document d;d.id=newID();d.width=d.height=32;auto a=layer(32,32,solid(180,40,20)),b=layer(32,32,solid(20,40,180));b.visible=false;
    Layer group;group.id=newID();group.isGroup=true;group.name=L"Folder";a.parentID=group.id;d.layers={group,a,b};d.active=1;auto sources=d.layers;std::set<std::string> selected{group.id,a.id,b.id};
    check(setSelectedOpacity(d,selected,.5)&&d.layers[0].opacity==.5&&d.layers[1].opacity==.5&&d.layers[2].opacity==.5,"selected folder child and hidden layer take opacity without ancestor deduplication");
    check(d.layers[1].image==a.image&&d.layers[2].image==b.image&&d.layers[1].parentID==group.id&&!d.layers[2].visible,"batch opacity retains pixels hierarchy and visibility");
    check(!setSelectedOpacity(d,selected,.5)&&!setSelectedOpacity(d,{},.2)&&!setSelectedOpacity(d,selected,NAN),"unchanged empty and nonfinite opacity have no edit");
    d.layers=sources;check(setSelectedOpacity(d,{group.id},.3)&&d.layers[1].opacity==1,"folder opacity does not assign descendant own opacity");
    check(!setSelectedOpacity(d,{a.id},2)&&d.layers[1].opacity==1,"clamped unchanged opacity remains no-op");
    check(setSelectedOpacity(d,{a.id},-2)&&d.layers[1].opacity==0,"negative opacity clamps to zero");
    saveProject(d,root/L"appearance.comp");auto reopen=loadProject(root/L"appearance.comp");
    check(reopen.layers[0].opacity==.3&&reopen.layers[1].opacity==0&&!reopen.layers[2].visible,"appearance survives project reopen");
    auto paint=layer(32,32,{});auto pristine=paint.image;StrokeCoverage coverage(paint,.5);
    stroke(paint,10,16,22,16,5,solid(255,0,0),false,&coverage);
    auto first=paint.image->at(16,16);check(first.r==128&&first.a==128,"half opacity brush writes half premultiplied color and alpha");
    auto buffer=paint.image.get();for(int i=0;i<30;++i)stroke(paint,22,16,10,16,5,solid(255,0,0),false,&coverage);
    check(paint.image.get()==buffer&&paint.image->at(16,16).a==128,"self overlap is capped without cloning the buffer per segment");
    check(pristine->at(16,16).a==0&&coverage.tiles.size()==1,"source remains intact and only touched coverage tile allocated");
    StrokeCoverage second(paint,.5);stroke(paint,10,16,22,16,5,solid(255,0,0),false,&second);
    check(closeTo(paint.image->at(16,16).a,192),"separate half opacity stroke accumulates against prior stroke");
    auto erase=layer(32,32,solid(100,160,220));StrokeCoverage eraseCoverage(erase,.5);
    for(int i=0;i<20;++i)stroke(erase,10,16,22,16,5,{},true,&eraseCoverage);
    check(erase.image->at(16,16).a==128&&closeTo(erase.image->at(16,16).b,110),"partial eraser caps entire gesture and preserves premultiplied pixels");
    auto masked=layer(32,32,solid(100,160,220));addMask(masked);makeMaskEditable(masked);auto photo=masked.image;StrokeCoverage maskCoverage(masked,.5);
    for(int i=0;i<20;++i)strokeMask(masked,10,16,22,16,5,0,&maskCoverage);
    check(masked.mask->at(16,16)==128&&masked.image==photo,"half opacity mask black brush caps coverage and leaves original image intact");
    StrokeCoverage whiteCoverage(masked,.5);strokeMask(masked,10,16,22,16,5,255,&whiteCoverage);
    check(masked.mask->at(16,16)==192,"white half opacity mask brush restores coverage proportionally");
    auto empty=layer(512,512,{});StrokeCoverage sparse(empty,.4);stroke(empty,400,400,403,403,3,solid(0,255,0),false,&sparse);
    check(sparse.tiles.size()==1&&empty.image->at(1,1).a==0&&empty.image->at(401,401).a==102,"sparse coverage correctly addresses nonzero tile coordinates");
    StrokeCoverage outside(empty,.5);stroke(empty,-100,-100,-80,-80,3,{},false,&outside);check(outside.tiles.empty(),"off-image gesture allocates no coverage tiles");
    History history;auto original=d;history.push(d);d.layers[1]=masked;check(history.undo(d)&&d.layers[1].image==original.layers[1].image&&!history.canUndo(),"opacity brush and mask changes use ordinary one-step history snapshots");
    check(shortcutDefinitions().size()==178&&shortcutProblem({}).empty(),"120 shortcut actions including Auto Select, Snap, Guides and Grid have valid default assignments");
    for(int n=0;n<10;++n)check(shortcutCommand({'0'+n,0},{})==OpacityDigit0+n,"digit shortcut dispatches stable action identity");
    ShortcutOverrides old{{"brush-tool",{'5',0}}};auto settings=root/L"old-digit.shortcuts.json";
    {std::ofstream file(settings);file<<R"({"version":1,"overrides":{"brush-tool":{"key":53,"modifiers":0}}})";}
    ShortcutOverrides migrated;check(loadShortcuts(settings,migrated)&&shortcutProblem(migrated).empty()&&shortcutCommand({'5',0},migrated)==BrushTool&&!shortcutChord(*shortcutDefinition(OpacityDigit5),migrated).key,"old user digit binding wins over new default without losing other preferences");
    check(saveShortcuts(settings,migrated)&&loadShortcuts(settings,old)&&old==migrated,"migrated cleared digit persists after restart");
    migrated["opacity-digit-5"]={'K',0};check(saveShortcuts(settings,migrated)&&shortcutCommand({'K',0},migrated)==OpacityDigit5,"digit action supports custom nonnumeric key");
}
