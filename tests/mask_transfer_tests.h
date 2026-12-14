#include "../src/mask_transfer.h"
static void maskTransferTests(const fs::path& root){
    Document d;d.id=newID();d.width=320;d.height=200;d.active=0;
    auto source=layer(120,100,solid(190,80,30)),target=layer(240,160,solid(30,110,190));
    source.x=40;source.y=30;source.mask=std::make_shared<GrayImage>(12,10,uint8_t(255));
    for(int y=2;y<8;++y)for(int x=2;x<6;++x)source.mask->at(x,y)=0;
    d.layers={source,target};const auto initial=d;History history;
    check(canCopyLayerMask(d,source.id,target.id),"different pixel layer accepts a mask copy");
    check(!canCopyLayerMask(d,source.id,source.id)&&!canCopyLayerMask(d,target.id,source.id)&&!canCopyLayerMask(d,"missing",target.id)&&!canCopyLayerMask(d,source.id,"missing"),"mask transfer refuses self missing source and missing mask");
    check(!copyLayerMask(d,target.id,source.id)&&d.layers[0].mask==source.mask&&d.active==0,"invalid mask copy preserves document and active layer");
    history.push(d);check(copyLayerMask(d,source.id,target.id)&&d.active==1,"copy mask selects receiving layer");
    auto& copied=d.layers[1];check(copied.mask==source.mask&&copied.maskEnabled&&copied.maskLinked,"copy initially shares immutable gray asset and preserves enabled linked flags");
    check(copied.maskPlacement&&samePlacement(*copied.maskPlacement,source)&&copied.mask->width==12&&copied.mask->height==10,"copy keeps source document transform and original grid rather than stretching over receiver");
    check(copied.image==target.image&&d.layers[0].image==source.image&&d.layers[0].mask==source.mask&&d.layers.size()==2,"copy changes neither source nor receiving image or layer count");
    auto only=d;only.layers.erase(only.layers.begin());only.active=0;auto rendered=composite(only);
    check(rendered.at(80,70).a==0&&rendered.at(15,15).a==255&&rendered.at(130,70).a==255,"transferred hole stays at source document coordinates and white edges reveal outside");
    check(history.undo(d)&&!d.layers[1].mask&&d.layers[0].mask==source.mask&&!history.canUndo(),"mask copy undo removes only new mask in one step");
    check(history.redo(d)&&d.layers[1].mask==source.mask&&samePlacement(*d.layers[1].maskPlacement,source),"mask copy redo restores exact asset and placement");
    auto beforeAsset=d.layers[1].mask;makeMaskEditable(d.layers[1]);d.layers[1].mask->at(0,0)=17;
    check(d.layers[1].mask!=beforeAsset&&beforeAsset->at(0,0)==255&&d.layers[0].mask->at(0,0)==255,"painting copied mask separates shared pixels from source and undo snapshots");
    d=initial;Placement placed=source;placed.x=73;placed.y=61;placed.rotation=35;placed.flipX=true;placed.flipY=true;placed.sampling=LayerSampling::Nearest;d.layers[0].maskPlacement=placed;d.layers[0].maskLinked=false;d.layers[0].maskEnabled=false;
    d.layers[1].mask=std::make_shared<GrayImage>(2,2,uint8_t(40));auto replaced=d.layers[1].mask;history.clear();history.push(d);copyLayerMask(d,source.id,target.id);
    check(d.layers[1].mask==source.mask&&!d.layers[1].maskEnabled&&!d.layers[1].maskLinked&&samePlacement(*d.layers[1].maskPlacement,placed)&&d.layers[1].maskPlacement->sampling==LayerSampling::Nearest,"replacement inherits independent moved rotated flipped placement sampling and flags");
    check(history.undo(d)&&d.layers[1].mask==replaced&&d.layers[1].maskEnabled&&!d.layers[1].maskPlacement,"replacement undo restores former mask and flags");history.redo(d);
    auto stationary=*d.layers[1].maskPlacement;Placement moved=d.layers[1];moved.x+=10;setLayerPlacement(d.layers[1],moved);check(samePlacement(*d.layers[1].maskPlacement,stationary),"unlinked copied mask remains stationary when receiving layer moves");
    d.layers[1].maskLinked=true;moved.x+=10;setLayerPlacement(d.layers[1],moved);check(std::abs(d.layers[1].maskPlacement->x-stationary.x-10)<.001,"relinking copied mask carries original offset on subsequent movement");
    saveProject(d,root/L"transferred-mask.comp");auto reopened=loadProject(root/L"transferred-mask.comp");
    check(reopened.layers[1].mask->pixels==d.layers[1].mask->pixels&&samePlacement(*reopened.layers[1].maskPlacement,*d.layers[1].maskPlacement)&&!reopened.layers[1].maskEnabled&&reopened.layers[1].maskLinked,"copied mask pixels placement and flags survive save reopen");
    check(!std::memcmp(composite(d).pixels.data(),composite(reopened).pixels.data(),size_t(d.width)*d.height*4),"mask transfer project reopening preserves composed result exactly");
    d=initial;Layer folder;folder.id=newID();folder.isGroup=true;folder.width=320;folder.height=200;folder.mask=source.mask;d.layers.push_back(folder);
    check(!canCopyLayerMask(d,source.id,folder.id)&&!copyLayerMask(d,source.id,folder.id),"upstream forbids receiving mask copy on a folder");
    check(copyLayerMask(d,folder.id,target.id)&&samePlacement(*d.layers[1].maskPlacement,folder),"folder mask can supply a copy to a pixel layer using folder placement");
    d=initial;d.layers[0].mask=std::make_shared<GrayImage>(1,1,uint8_t(0));copyLayerMask(d,source.id,target.id);
    check(d.layers[1].mask->width==1&&d.layers[1].mask->at(0,0)==0&&d.layers[1].maskPlacement,"solid mask is copied without allocating canvas-sized pixels");
    d.layers[0].mask=std::make_shared<GrayImage>(1,1,uint8_t(255));copyLayerMask(d,source.id,target.id);
    check(d.layers[1].mask->at(0,0)==255,"reveal-all mask replacement preserves solid tone");
    check(shortcutDefinition(AddLayerMask)&&shortcutDefinition(AddLayerMask)->original.key==0&&shortcutDefinitions().size()==178,"new add-mask action is customizable without inventing default shortcut");
}
