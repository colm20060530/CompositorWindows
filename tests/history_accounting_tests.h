static void historyAccountingTests(){
    Document empty;empty.id=newID();empty.width=empty.height=4;Document base=empty;base.layers={layer(4,4,solid(10,20,30))};base.active=0;base.layers[0].mask=std::make_shared<GrayImage>(4,4,128);
    History metadata(32,1);metadata.push(empty,base);auto moved=base;moved.layers[0].x=1;metadata.push(base,moved);check(metadata.retainedBytes(moved)==0,"history excludes immutable source and mask buffers that are still in the current document");
    check(metadata.undo(moved)&&moved.layers[0].x==0&&metadata.undo(moved)&&moved.layers.empty(),"metadata edits preserve earlier import undo when live source exceeds the history allowance");check(metadata.redo(moved)&&moved.layers[0].image==base.layers[0].image,"a single large redo transaction remains recoverable after leaving its live document");
    History pixels;auto painted=base;painted.layers[0].image=std::make_shared<Image>(*base.layers[0].image);painted.layers[0].image->at(0,0)=solid(200,10,30);pixels.push(base,painted);check(pixels.retainedBytes(painted)==64,"history charges old changed image once and excludes unchanged live mask");
    auto twice=painted;twice.layers[0].x=2;pixels.push(painted,twice);check(pixels.retainedBytes(twice)==64,"multiple snapshots sharing an old image do not multiply retained bytes");auto masked=twice;masked.layers[0].mask=std::make_shared<GrayImage>(4,4,255);pixels.push(twice,masked);check(pixels.retainedBytes(masked)==80,"changed masks add only their exclusive gray bytes to history");
    History redo;redo.push(base,painted);auto current=painted;check(redo.undo(current)&&redo.retainedBytes(current)==64,"redo-only image buffers participate in history accounting after undo");check(redo.redo(current)&&redo.retainedBytes(current)==64,"redo swaps current and retained images without double charging either buffer");
    auto tile=std::make_shared<std::array<uint16_t,4096>>();tile->fill(123);auto hard=std::make_shared<SelectionMask>();hard->tiles[{0,0}]={0,tile};auto soft=std::make_shared<SelectionMask>();soft->tiles[{0,0}]={0,tile};auto selection=std::make_shared<PixelSelection>();selection->mask=hard;selection->softMask=soft;auto selected=base;selected.pixelSelection=selection;History selections;selections.push(selected,selected);check(selections.retainedBytes(selected)==0,"current hard and soft selection coverage does not consume history allowance");selections.push(selected,base);check(selections.retainedBytes(base)==8384,"history deduplicates shared hard and soft selection tile storage across snapshots");
    History entries(2,1024);current=base;for(int i=0;i<5;++i){auto prior=current;current.layers[0].x=i+1;entries.push(prior,current);}check(entries.undo(current)&&entries.undo(current)&&!entries.undo(current),"history still enforces its transaction count limit independently of source size");
    History defaults;
    current=base;
    for(int i=1;i<=101;++i){
        Document prior=current;
        current.layers[0].x=i;
        defaults.push(prior,current,i);
    }
    bool named=true;
    for(int i=101;i>=2;--i){
        named=named&&defaults.undoCommand()==i&&defaults.undo(current)&&defaults.redoCommand()==i;
    }
    check(named&&!defaults.canUndo()&&current.layers[0].x==1,"default history retains the latest 100 named transactions");
    check(defaults.redo(current)&&defaults.undoCommand()==2&&defaults.redoCommand()==3,"redo preserves action identities");
    defaults.push(current,base,102);
    check(defaults.undoCommand()==102&&!defaults.redoCommand(),"new edits discard obsolete redo names");
    History disabled(0,0);disabled.push(empty,base);check(!disabled.canUndo()&&!disabled.canRedo(),"zero transaction allowance does not accidentally retain a mandatory undo");
    History bounded(32,1);bounded.push(empty,base);bounded.push(base,painted);current=painted;check(bounded.undo(current)&&!bounded.canUndo()&&bounded.canRedo(),"exclusive bytes evict older history while retaining the closest complete undo and redo transaction");
}
