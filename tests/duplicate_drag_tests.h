#pragma once
#include "../src/transform_handles.h"
static void duplicateDragTests(const fs::path& root){
    Document d;d.id=newID();d.width=32;d.height=24;d.active=0;auto source=layer(4,4,solid(230,60,30));source.name=L"Source";source.x=2;source.y=3;d.layers={source};
    auto edit=duplicateHandleEdit(d,1,{},L" copy");auto duplicate=edit.duplicateSelection->primary;int index=layerIndex(edit.before,duplicate);
    check(edit.duplicateBefore&&edit.duplicateBefore->layers.size()==1&&edit.before.layers.size()==2&&!edit.persistent&&edit.before.layers[index].name==L"Source copy","canvas duplicate starts an original snapshot and selected named copy");
    check(edit.before.layers[index].image==source.image&&samePlacement(edit.before.layers[index],source)&&edit.before.active==index,"new copy initially preserves placement and immutable source asset");
    edit.draft.x+=8;edit.draft.y+=5;auto moved=edit.preview();index=layerIndex(moved,duplicate);auto render=composite(moved);
    check(samePlacement(moved.layers[layerIndex(moved,source.id)],source)&&moved.layers[index].x==10&&moved.layers[index].y==8&&render.at(3,4).r==230&&render.at(11,9).r==230,"canvas duplicate leaves source pixels in place and displays displaced copy");
    auto first=edit.preview();for(int i=0;i<30;++i){edit.draft.x=edit.original.x+i;edit.preview();}edit.draft.x=edit.original.x+8;
    check(clipboardEqual(composite(edit.preview()),composite(first))&&d.layers.size()==1,"duplicate previews rebuild from fixed copies without drift or source document mutation");
    edit.draft=edit.original;check(edit.preview().layers.size()==2&&edit.preview().layers[index].image==source.image,"duplicate moved back to origin still retains copy without resampling");
    History history;history.push(*edit.duplicateBefore);auto committed=moved;check(history.undo(committed)&&committed.layers.size()==1&&committed.layers[0].image==source.image&&!history.canUndo(),"one duplicate drag undo removes copy and restores entire original document");
    check(history.redo(committed)&&committed.layers.size()==2&&clipboardEqual(composite(committed),render),"duplicate drag redo restores copy identity and exact appearance");
    saveProject(moved,root/L"canvas-duplicate.comp");auto loaded=loadProject(root/L"canvas-duplicate.comp");check(loaded.layers.size()==2&&loaded.layers[index].id==duplicate&&clipboardEqual(composite(loaded),render),"canvas copied placement and layer identity survive project reopen");
    Layer group;group.id=newID();group.isGroup=true;group.width=32;group.height=24;Layer inner=group;inner.id=newID();inner.parentID=group.id;
    auto a=source;a.parentID=inner.id;addMask(a,true);a.mask=std::make_shared<GrayImage>(4,4,uint8_t(255));a.mask->at(1,1)=0;a.maskPlacement=static_cast<Placement>(a);a.maskPlacement->x+=1;
    auto b=layer(4,4,solid(40,100,220));b.x=12;b.y=10;b.parentID=group.id;b.maskSourceID=a.id;
    auto hidden=layer(3,3,solid(70,210,80));hidden.x=24;hidden.y=16;hidden.parentID=group.id;hidden.visible=false;
    Document groups=d;groups.layers={group,inner,a,b,hidden};groups.active=0;validate(groups);
    auto grouped=duplicateHandleEdit(groups,2,{group.id,a.id},L" copy");auto groupCopy=grouped.duplicateIDs.at(group.id),aCopy=grouped.duplicateIDs.at(a.id),bCopy=grouped.duplicateIDs.at(b.id),hiddenCopy=grouped.duplicateIDs.at(hidden.id);
    check(grouped.before.layers.size()==10&&grouped.duplicateSelection->ids==std::set<std::string>{groupCopy}&&grouped.members.size()==2,"selected group plus descendant duplicate the subtree once and transform only visible copied images");
    check(grouped.before.layers[layerIndex(grouped.before,aCopy)].parentID==grouped.duplicateIDs.at(inner.id)&&grouped.before.layers[layerIndex(grouped.before,bCopy)].maskSourceID==aCopy,"copied nested parents and internal clipping source refer to copied IDs");
    grouped.draft.x+=3;grouped.draft.y+=2;auto groupFrame=grouped.preview();
    check(groupFrame.layers[layerIndex(groupFrame,aCopy)].x==a.x+3&&groupFrame.layers[layerIndex(groupFrame,bCopy)].y==b.y+2&&samePlacement(groupFrame.layers[layerIndex(groupFrame,hiddenCopy)],hidden)&&samePlacement(groupFrame.layers[layerIndex(groupFrame,a.id)],a),"group duplicate translates visible copies while hidden copy and original subtree keep their poses");
    check(groupFrame.layers[layerIndex(groupFrame,aCopy)].mask==a.mask&&maskTransform(groupFrame.layers[layerIndex(groupFrame,aCopy)]).x==maskTransform(a).x+3,"placed linked mask shares original gray source and follows copied image");
    groups.layers[2].maskLinked=false;auto independent=duplicateHandleEdit(groups,3,{group.id},L" copy");independent.draft.x+=3;auto independentFrame=independent.preview();auto independentA=independent.duplicateIDs.at(a.id);
    check(samePlacement(maskTransform(independentFrame.layers[layerIndex(independentFrame,independentA)]),maskTransform(groups.layers[2]))&&!independentFrame.layers[layerIndex(independentFrame,independentA)].maskLinked,"unlinked copied mask retains its original document position during duplicate movement");
    groups.layers.push_back(source);groups.layers.back().id=newID();groups.layers.back().x=23;groups.active=5;auto multi=duplicateHandleEdit(groups,4,{group.id,groups.layers.back().id},L" copy");
    check(multi.duplicateSelection->ids.size()==2&&multi.before.layers.size()==12&&multi.members.size()==3&&multi.duplicateSelection->primary==multi.duplicateIDs.at(groups.layers.back().id),"multi-root canvas duplicate preserves primary copy and visible membership");
    multi.draft.x+=4;auto multiFrame=multi.preview();bool unchanged=true;for(const auto& old:groups.layers)unchanged&=samePlacement(multiFrame.layers[layerIndex(multiFrame,old.id)],old);
    check(unchanged,"multi-root duplicate movement changes no original placement including hidden layers");
    saveProject(groupFrame,root/L"canvas-duplicate-group.comp");loaded=loadProject(root/L"canvas-duplicate-group.comp");check(loaded.layers.size()==10&&loaded.layers[layerIndex(loaded,bCopy)].maskSourceID==aCopy&&clipboardEqual(composite(loaded),composite(groupFrame)),"duplicated nested group masks and internal clipping survive project reopen");
    auto hiddenDoc=d;hiddenDoc.layers[0].visible=false;rejects([&]{duplicateHandleEdit(hiddenDoc,5,{},L" copy");},"hidden canvas target rejects duplication before copying");
    Document capped=d;for(int i=1;i<256;++i){auto l=source;l.id=newID();capped.layers.push_back(l);}rejects([&]{duplicateHandleEdit(capped,6,{},L" copy");},"layer capacity overflow rejects duplicate candidate before source replacement");check(capped.layers.size()==256&&capped.layers[0].image==source.image,"failed duplicate leaves capacity-bound document intact");
}
