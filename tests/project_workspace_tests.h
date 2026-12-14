#include "../src/project_workspace_ops.h"
static void projectWorkspaceTests(const fs::path& root){
    Document source;source.id=newID();source.width=100;source.height=80;source.layers={layer(8,6,solid(90,40,180))};source.active=0;
    source.layers[0].x=12;source.layers[0].y=17;auto image=source.layers[0].image;
    Document target;target.id=source.id;target.width=200;target.height=120;target.layers=source.layers;target.active=0;
    auto oldID=target.layers[0].id;auto result=copyProjectLayers(target,source,{oldID});
    check(target.layers.size()==2&&target.layers[0].id==oldID&&target.layers[1].id!=oldID&&target.active==1,"cross-project copy treats same document/layer IDs as separate sessions and appends at top");
    check(target.layers[1].x==96&&target.layers[1].y==57&&result.ids.count(target.layers[1].id)&&result.primary==target.layers[1].id,"single copied root centers at destination and selects remapped primary");
    check(target.layers[1].image==image,"cross-project snapshot shares immutable assets without eager image copy");
    makeEditable(target.layers[1]);target.layers[1].image->at(0,0)=solid(255,0,0);
    check(source.layers[0].image==image&&image->at(0,0).r==90,"editing copied raster detaches source asset");
    source.layers[0].mask=std::make_shared<GrayImage>(8,6,uint8_t(128));source.layers[0].maskPlacement=Placement{9,4,8,6};source.layers[0].maskLinked=false;source.layers[0].opacity=.7;source.layers[0].blend=Blend::Multiply;source.layers[0].visible=false;
    Document masked;masked.id=newID();masked.width=100;masked.height=80;copyProjectLayers(masked,source,{oldID},std::make_pair(16.,20.));
    auto& m=masked.layers[0];check(m.x==12&&m.y==17&&m.maskPlacement->x==9&&m.maskPlacement->y==4&&!m.maskLinked&&!m.visible&&m.blend==Blend::Multiply&&m.opacity==.7,"drop point preserves mask placement and appearance metadata");
    makeMaskEditable(m);m.mask->at(0,0)=0;check(source.layers[0].mask->at(0,0)==128,"copied mask edits detach independently");
    source.layers[0].visible=true;source.layers[0].mask.reset();source.layers[0].maskPlacement.reset();source.layers[0].opacity=1;source.layers[0].blend=Blend::Normal;
    addGroup(source,L"Parent",true);auto group=source.layers[source.active].id;auto child=oldID;
    source.layers.push_back(layer(4,4,solid(10,200,70)));source.layers.back().x=60;source.layers.back().maskSourceID=child;source.layers.back().parentID=group;
    auto clipped=source.layers.back().id;Document nested;nested.id=newID();nested.width=200;nested.height=120;
    auto grouped=copyProjectLayers(nested,source,{group,child});
    check(grouped.ids.size()==1&&nested.layers.size()==3&&nested.layers[1].parentID==nested.layers[0].id&&nested.layers[2].parentID==nested.layers[0].id,"parent plus descendant selection copies one complete subtree");
    check(nested.layers[2].maskSourceID==nested.layers[1].id,"internal clipping source remaps to copied child");
    check(nested.layers[0].x+nested.layers[0].width/2==100&&nested.layers[0].y+nested.layers[0].height/2==60,"group anchor follows root transform rather than invented member bounding box");
    Document external;external.id=newID();external.width=100;external.height=80;copyProjectLayers(external,source,{clipped});
    check(external.layers.size()==1&&external.layers[0].parentID.empty()&&external.layers[0].maskSourceID.empty()&&external.layers[0].image!=source.layers.back().image,"external clipping is baked and external parent link removed");
    check(source.layers.back().maskSourceID==child,"copy never mutates external clipping in source document");
    Document multi;multi.id=newID();multi.width=200;multi.height=200;copyProjectLayers(multi,source,{child,clipped});
    double left=std::min(multi.layers[0].x,multi.layers[1].x),right=std::max(multi.layers[0].x+multi.layers[0].width,multi.layers[1].x+multi.layers[1].width);
    check((left+right)/2==100&&multi.layers[1].x-multi.layers[0].x==48,"multiple roots center their unrotated bounds while preserving relative positions");
    Document capped;capped.id=newID();for(int i=0;i<256;++i)capped.layers.push_back(layer(1,1,{}));capped.active=0;auto before=capped.layers.front().id;
    rejects([&]{copyProjectLayers(capped,source,{group});},"cross-project copy validates capacity before installation");
    check(capped.layers.size()==256&&capped.layers.front().id==before,"capacity error leaves destination intact");
    auto saved=root/L"workspace-copy.comp";saveProject(nested,saved);auto loaded=loadProject(saved);check(loaded.layers.size()==nested.layers.size()&&loaded.layers[2].maskSourceID==nested.layers[2].maskSourceID,"copied hierarchy and clipping survive project serialization");
    auto empty=copyProjectLayers(nested,source,{"deleted"});check(empty.ids.empty(),"deleted copied roots do not resurrect stale snapshots");
    Document styled;styled.id=newID();styled.width=100;styled.height=80;
    ShapeDraft shape(ShapeKind::Rectangle,{2,3},4);shape.update({30,20},false,false);auto shapeItem=*shapeLayer(shape,{.2,.4,.8},4);auto fx=std::make_shared<LayerEffects>();fx->items[1]=defaultEffect(EffectKind::Shadow);shapeItem.effects=fx;styled.layers={shapeItem};styled.active=0;
    auto adjustment=adjustmentLayer(styled,AdjustmentKind::Levels);adjustment.maskSourceID=shapeItem.id;styled.layers.push_back(adjustment);
    Document styledCopy;styledCopy.id=newID();styledCopy.width=100;styledCopy.height=80;copyProjectLayers(styledCopy,styled,{shapeItem.id,adjustment.id});
    check(liveShape(styledCopy.layers[0])&&styledCopy.layers[0].effects==fx&&styledCopy.layers[1].adjustment==adjustment.adjustment,"cross-project copy retains editable shape effects and adjustment metadata");
    check(styledCopy.layers[1].maskSourceID==styledCopy.layers[0].id,"copied adjustment retains internal clipping through remapped IDs");
    Document adjustmentOnly;adjustmentOnly.id=newID();copyProjectLayers(adjustmentOnly,styled,{adjustment.id});check(adjustmentOnly.layers[0].maskSourceID.empty()&&adjustmentOnly.layers[0].adjustment==adjustment.adjustment,"adjustment with external clipping releases dependency without baking or losing parameters");
    auto canceledTarget=styledCopy;std::atomic<bool> stop{true};rejects([&]{copyProjectLayers(canceledTarget,styled,{shapeItem.id},{},&stop);},"canceled cross-project copy stops before modifying target");check(canceledTarget.layers.size()==styledCopy.layers.size(),"cancellation retains target stack");
    auto liveMask=source;liveMask.layers.back().mask=std::make_shared<GrayImage>(1,1,uint8_t(128));auto baked=bakeClipping(liveMask,int(liveMask.layers.size())-1);Document maskCopy;maskCopy.id=newID();copyProjectLayers(maskCopy,liveMask,{clipped});check(maskCopy.layers[0].mask==liveMask.layers.back().mask&&std::memcmp(maskCopy.layers[0].image->pixels.data(),baked->pixels.data(),baked->pixels.size()*sizeof(Pixel))==0,"external clipping bake retains own raster mask without applying it twice");
    for(int dpi:{96,120,144}){
        std::vector<int> widths{100*dpi/96,180*dpi/96,120*dpi/96,220*dpi/96};
        for(size_t active=0;active<4;++active){
            auto layout=projectTabLayout(widths,310*dpi/96,active,78*dpi/96,6*dpi/96);
            std::set<size_t> all(layout.visible.begin(),layout.visible.end());all.insert(layout.hidden.begin(),layout.hidden.end());
            check(all.size()==4&&layout.hidden.size()+layout.visible.size()==4,"overflow partitions every tab exactly once at each DPI");
            check(std::find(layout.visible.begin(),layout.visible.end(),active)!=layout.visible.end(),"selected tab remains visible in overflow at each DPI");
        }
    }
    auto wide=projectTabLayout({100,100,100},1000,0);check(wide.hidden.empty()&&wide.visible.size()==3,"wide tab strip retains all tabs");
    auto narrow=projectTabLayout({100,100,100},10,1);check(narrow.visible==std::vector<size_t>{1},"extremely narrow strip retains selected tab");
    check(shortcutCommand({'W',ShortcutCtrl},{})==CloseProject&&shortcutProblem({}).empty(),"Ctrl W closes project without default shortcut conflicts");
    auto oldKeys=root/L"workspace-old-shortcuts.json";{std::ofstream out(oldKeys);out<<R"({"version":1,"overrides":{"brush-tool":{"key":87,"modifiers":1}}})";}ShortcutOverrides keys;check(loadShortcuts(oldKeys,keys)&&shortcutCommand({'W',1},keys)==BrushTool&&!shortcutChord(*shortcutDefinition(CloseProject),keys).key,"existing user Ctrl W binding wins over new close shortcut");
}
