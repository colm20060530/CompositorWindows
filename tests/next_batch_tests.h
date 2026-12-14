static void nextBatchTests(const fs::path& root){
    check(shortcutProblem({}).empty(),"Windows shortcut defaults are unique and valid");
    check(shortcutCommand({'Z',5},{})==Redo&&shortcutCommand({'Y',1},{})==0,"modern redo Ctrl Shift Z avoids Photoshop Ctrl Y proof-color conflict");
    check(shortcutCommand({'K',7},{})==KeyboardShortcuts&&shortcutCommand({'G',3},{})==ToggleClipping,"Photoshop shortcut editor and clipping defaults");
    check(shortcutCommand({VK_OEM_6,1},{})==LayerUp&&shortcutCommand({VK_OEM_4,0},{})==SmallerBrush,"layer order and brush bracket shortcuts");
    ShortcutOverrides values{{"brush-tool",{'K',0}}};
    check(shortcutProblem(values).empty()&&shortcutCommand({'K',0},values)==BrushTool&&shortcutCommand({'B',0},values)==0,"remap disables old default and enables new shortcut");
    auto conflict=values;conflict["move-tool"]={'K',0};check(!shortcutProblem(conflict).empty(),"duplicate effective shortcuts rejected");
    auto cleared=values;cleared["move-tool"]={};check(shortcutCommand({'V',0},cleared)==0&&shortcutProblem(cleared).empty(),"unassigned shortcuts are supported");
    for(ShortcutChord c:std::vector<ShortcutChord>{{VK_F4,2},{VK_DELETE,3},{'A',1},{'Q',3},{VK_RETURN,0},{'B',8},{0,1}}){auto bad=values;bad["brush-tool"]=c;check(!shortcutProblem(bad).empty(),"reserved unsupported or malformed chord rejected");}
    auto settings=root/L"快捷键.json";check(saveShortcuts(settings,values),"shortcut JSON written to Unicode portable path");
    ShortcutOverrides loaded;check(loadShortcuts(settings,loaded)&&loaded==values,"shortcut settings roundtrip stable action IDs");
    check(!saveShortcuts(settings,conflict)&&loadShortcuts(settings,loaded)&&loaded==values,"conflict save preserves previous file");
    check(!saveShortcuts(root/L"missing"/L"shortcuts.json",values),"shortcut save failure reports failure");
    for(const char* bad:{"{","{\"version\":2,\"overrides\":{}}","{\"version\":1,\"overrides\":{\"unknown\":{\"key\":65,\"modifiers\":0}}}","{\"version\":1,\"overrides\":{\"brush-tool\":{\"key\":66.5,\"modifiers\":0}}}","{\"version\":1,\"overrides\":{\"brush-tool\":{\"key\":4294967361,\"modifiers\":0}}}"}){
        {std::ofstream out(settings);out<<bad;}loaded=values;check(!loadShortcuts(settings,loaded)&&loaded==values,"invalid settings rejected atomically without losing live assignments");
    }
    check(saveShortcuts(settings,{})&&loadShortcuts(settings,loaded)&&loaded.empty(),"restore defaults persists across reload");
    check(shortcutLabel({'K',7})==L"Ctrl+Alt+Shift+K"&&shortcutLabel({}).empty(),"Windows chord labels and unassigned display");
    Document seed;seed.id=newID();seed.width=100;seed.height=80;seed.active=1;
    auto a=layer(4,6,solid(255,0,0)),b=layer(8,6,solid(0,0,255)),hidden=layer(2,2,solid(0,255,0));a.x=10;a.y=12;b.x=30;b.y=12;hidden.visible=false;hidden.x=70;
    Layer group;group.id=newID();group.isGroup=true;group.width=100;group.height=80;a.parentID=group.id;hidden.parentID=group.id;
    seed.layers={a,b,hidden,group};std::set<std::string> selected{a.id,b.id,group.id};
    auto members=selectionTransformMembers(seed,selected);check(members.size()==2,"selected group plus descendant transforms each visible pixel layer once");
    auto box=selectionTransformBox(seed,selected);check(box&&box->x==10&&box->y==12&&box->width==28&&box->height==6,"multi selection bounding box includes visible selected members only");
    check(!selectionTransformBox(seed,{hidden.id})&&!selectionTransformBox(seed,{"missing"}),"no visible pixel selection has no transform box");
    Document d=seed;Layer after=*box;after.x+=5;after.y-=3;transformSelection(d,selected,*box,after);
    check(d.layers[0].x==15&&d.layers[1].x==35&&d.layers[0].y==9&&d.layers[2].x==70&&d.layers[3].x==0,"translation moves both members while hidden layers and folder records stay put");
    check(d.layers[0].image==a.image&&d.layers[1].image==b.image&&d.layers[0].parentID==group.id,"multi transform preserves assets hierarchy and identities");
    d=seed;after=*box;after.width*=2;after.height*=2;transformSelection(d,selected,*box,after);
    check(d.layers[0].x==10&&d.layers[1].x==50&&d.layers[0].width==8&&d.layers[1].height==12,"multi scaling preserves relative placement in shared box");
    d=seed;after=*box;after.rotation=90;transformSelection(d,selected,*box,after);
    check(std::abs(d.layers[0].rotation-90)<1e-8&&std::abs(d.layers[1].rotation-90)<1e-8&&std::abs(d.layers[0].y)<1e-8,"multi rotation uses shared center rather than separate layer centers");
    d=seed;flipSelection(d,selected,true);check(d.layers[0].x==34&&d.layers[1].x==10&&d.layers[0].flipX&&d.layers[1].flipX,"multi horizontal flip mirrors positions about selection center");
    flipSelection(d,selected,true);check(d.layers[0].x==a.x&&d.layers[1].x==b.x&&!d.layers[0].flipX,"double multi flip restores placements");
    d=seed;d.layers[0].mask=std::make_shared<GrayImage>(4,6);d.layers[0].mask->at(1,1)=0;d.layers[0].maskPlacement=Placement(d.layers[0]);d.layers[1].mask=std::make_shared<GrayImage>(8,6);d.layers[1].mask->at(2,2)=0;d.layers[1].maskLinked=false;d.layers[1].maskPlacement=Placement(d.layers[1]);auto maskA=maskTransform(d.layers[0]),maskB=maskTransform(d.layers[1]);after=*box;after.x+=5;transformSelection(d,selected,*box,after);
    check(maskTransform(d.layers[0]).x==maskA.x+5&&maskTransform(d.layers[1]).x==maskB.x,"multi transform moves linked mask and preserves independent mask position");
    History history;history.push(seed);auto changed=d;check(history.undo(d)&&d.layers[0].x==a.x&&!history.canUndo(),"multi transform undo is one snapshot");check(history.redo(d)&&d.layers[0].x==changed.layers[0].x,"multi transform redo restores members");
    saveProject(d,root/L"multi-transform.comp");auto reopen=loadProject(root/L"multi-transform.comp");check(pixelEqual(composite(d),composite(reopen))&&reopen.layers[0].x==d.layers[0].x&&maskTransform(reopen.layers[1]).x==maskB.x,"multi transform and mask offsets survive project reopen");
    auto revision=d.revision;auto before=d;after=*box;after.width=0;rejects([&]{transformSelection(d,selected,*box,after);},"zero selection transform extent rejected");check(d.revision==revision&&d.layers[0].x==before.layers[0].x,"invalid multi transform does not partially update document");
}
