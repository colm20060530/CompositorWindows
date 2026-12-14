#pragma once
#include "../src/transform_handles.h"
static void extendedTransformTests(const fs::path& root){
    Document d;d.id=newID();d.width=640;d.height=400;d.active=0;
    Layer folder;folder.id=newID();folder.name=L"Folder";folder.isGroup=true;folder.width=640;folder.height=400;
    Layer nested=folder;nested.id=newID();nested.parentID=folder.id;
    auto a=layer(90,60,solid(220,40,30));a.x=80;a.y=70;a.rotation=27;a.parentID=nested.id;
    auto b=layer(70,100,solid(40,90,220));b.x=230;b.y=100;b.flipX=true;b.parentID=folder.id;
    auto hidden=layer(50,50,solid(40,220,30));hidden.x=350;hidden.y=200;hidden.visible=false;hidden.parentID=folder.id;
    auto external=layer(40,50,solid(180,40,200));external.x=460;external.y=100;
    addMask(folder,true);addMask(a,true);a.mask=std::make_shared<GrayImage>(90,60,uint8_t(255));a.maskPlacement=static_cast<Placement>(a);a.maskPlacement->x+=13;
    addMask(b,true);b.mask=std::make_shared<GrayImage>(70,100,uint8_t(255));b.maskLinked=false;
    d.layers={folder,nested,a,b,hidden,external};validate(d);
    auto target=handleTarget(d);check(target&&target->kind==HandleTargetKind::Group&&target->members==std::vector<int>({2,3}),"upstream folder handles collect visible pixel descendants through nested folders");
    std::set<std::string> roots{folder.id,a.id,external.id};auto multi=handleTarget(d,false,roots);
    check(multi&&multi->members==std::vector<int>({2,3,5}),"upstream selected folder and descendant count each visible raster once across folders");
    LayerHandleEdit edit(d,true,1,false,roots);auto originalBox=edit.original;
    // Independent uniform affine oracle for center AND all four image corners.
    constexpr double factor=1.5,angle=60,pi=3.141592653589793;
    double centerX=originalBox.x+originalBox.width/2,centerY=originalBox.y+originalBox.height/2;
    edit.draft.width*=factor;edit.draft.height*=factor;edit.draft.x=centerX+13-edit.draft.width/2;edit.draft.y=centerY-9-edit.draft.height/2;edit.draft.rotation=angle;
    auto frame=edit.preview();bool oracleMatches=true,assetsSame=true;
    auto sourceCorner=[](const Layer& l,double u,double v){if(l.flipX)u=1-u;if(l.flipY)v=1-v;double x=(u-.5)*l.width,y=(v-.5)*l.height,r=l.rotation*3.141592653589793/180;return TransformPoint{l.x+l.width/2+x*std::cos(r)-y*std::sin(r),l.y+l.height/2+x*std::sin(r)+y*std::cos(r)};};
    for(int i:multi->members){
        const auto& old=d.layers[i];const auto& changed=frame.layers[i];assetsSame&=old.image==changed.image&&old.mask==changed.mask;
        for(double u:{0.,1.})for(double v:{0.,1.}){auto q=sourceCorner(old,u,v),actual=sourceCorner(changed,u,v);double dx=(q.x-centerX)*factor,dy=(q.y-centerY)*factor;TransformPoint expected{centerX+13+dx*std::cos(angle*pi/180)-dy*std::sin(angle*pi/180),centerY-9+dx*std::sin(angle*pi/180)+dy*std::cos(angle*pi/180)};oracleMatches&=std::hypot(actual.x-expected.x,actual.y-expected.y)<1e-7;}
    }
    check(oracleMatches,"shared-box rotate and proportional scale match independent affine oracle at every selected corner");
    check(assetsSame&&samePlacement(frame.layers[0],folder)&&samePlacement(frame.layers[1],nested)&&samePlacement(frame.layers[4],hidden)&&frame.layers[0].mask==folder.mask,"group draft preserves images masks folder records and hidden descendants");
    check(samePlacement(maskTransform(frame.layers[3]),maskTransform(b))&&frame.layers[3].mask==b.mask,"unlinked member mask stays in document coordinates under shared transform");
    auto maskPoint=sourceCorner(maskTransform(a),.5,.5),maskActual=sourceCorner(maskTransform(frame.layers[2]),.5,.5);double mdx=(maskPoint.x-centerX)*factor,mdy=(maskPoint.y-centerY)*factor;
    check(std::hypot(maskActual.x-(centerX+13+mdx*std::cos(angle*pi/180)-mdy*std::sin(angle*pi/180)),maskActual.y-(centerY-9+mdx*std::sin(angle*pi/180)+mdy*std::cos(angle*pi/180)))<1e-7,"independently placed linked member mask follows the same group affine mapping");
    auto expected=frame;edit.draft=originalBox;check(samePlacement(edit.preview().layers[2],a)&&!edit.preview().layers[3].maskPlacement&&!b.maskPlacement,"returning shared draft to original box restores exact poses and optional mask placement");
    edit.draft=originalBox;edit.draft.x+=40;edit.draft.y+=20;frame=edit.preview();check(frame.layers[2].x==a.x+40&&frame.layers[3].y==b.y+20&&frame.layers[5].x==external.x+40&&samePlacement(frame.layers[4],hidden),"shared translation moves visible roots and children while hidden member remains unchanged");
    for(int i=0;i<20;++i){edit.draft=originalBox;edit.draft.x+=i;edit.draft.width*=1+i*.01;edit.preview();}edit.draft=originalBox;edit.draft.x+=40;edit.draft.y+=20;
    check(clipboardEqual(composite(edit.preview()),composite(frame))&&d.layers[2].image==a.image&&samePlacement(d.layers[2],a),"many shared previews rebuild from original box without drift or source mutation");
    History history;history.push(d);auto committed=expected;check(history.undo(committed)&&samePlacement(committed.layers[2],a)&&samePlacement(committed.layers[3],b)&&!history.canUndo(),"one group transform undo restores every member and mask placement");
    check(history.redo(committed)&&clipboardEqual(composite(committed),composite(expected)),"group transform redo restores same complete appearance");
    saveProject(expected,root/L"group-handles.comp");auto loaded=loadProject(root/L"group-handles.comp");check(clipboardEqual(composite(loaded),composite(expected))&&loaded.layers[2].parentID==nested.id&&loaded.layers[3].maskLinked==false,"shared handle transform persists hierarchy masks and appearance on reopen");
    auto hiddenDoc=d;hiddenDoc.layers[0].visible=false;check(!handleTarget(hiddenDoc)&&!handleTarget(hiddenDoc,false,{folder.id,a.id}),"hidden ancestor excludes all its descendants from group handles");
    auto emptyDoc=d;emptyDoc.layers[2].image.reset();emptyDoc.layers[3].image.reset();check(!handleTarget(emptyDoc),"folder with no visible raster has no interactive transform target");
    auto partial=handleTarget(hiddenDoc,false,{folder.id,external.id});check(partial&&partial->members==std::vector<int>{5},"mixed hidden and visible multi-selection transforms only visible member");
    auto limited=d;limited.layers[2].width=.01;LayerHandleEdit invalid(limited,true,2);invalid.draft.width=1;invalid.draft.height=1;
    rejects([&]{invalid.preview();},"valid shared box producing an out-of-budget child rejects entire candidate before mutation");
    check(limited.layers[2].width==.01&&limited.layers[3].image==b.image&&samePlacement(limited.layers[3],b),"failed group candidate leaves all original layers intact");
    // MaskTransformTests: red source, white mask with a black square.
    Document masked;masked.id=newID();masked.width=400;masked.height=200;masked.active=0;masked.layers={layer(400,200,solid(220,30,40))};auto& l=masked.layers[0];l.mask=std::make_shared<GrayImage>(400,200,uint8_t(255));
    for(int y=50;y<150;++y)for(int x=100;x<200;++x)l.mask->at(x,y)=0;
    auto image=l.image;auto gray=l.mask;LayerHandleEdit linked(masked,true,3,true);check(linked.kind==HandleTargetKind::Layer,"upstream linked mask thumbnail edits layer and mask together");linked.draft.x+=100;auto linkedFrame=linked.preview();
    check(linkedFrame.layers[0].x==100&&!linkedFrame.layers[0].maskPlacement&&linkedFrame.layers[0].mask==gray&&linkedFrame.layers[0].image==image,"linked thumbnail transform carries mask grid and immutable image together");
    l.maskLinked=false;LayerHandleEdit maskEdit(masked,true,4,true);check(maskEdit.kind==HandleTargetKind::Mask&&samePlacement(maskEdit.original,l),"upstream unlinked mask thumbnail starts independent placement edit");maskEdit.draft.x+=100;auto maskFrame=maskEdit.preview();auto out=composite(maskFrame);
    check(samePlacement(maskFrame.layers[0],l)&&maskFrame.layers[0].image==image&&maskFrame.layers[0].mask==gray&&maskFrame.layers[0].maskPlacement->x==100,"independent mask edit changes placement only and never resamples source pixels");
    check(out.at(150,100).a==255&&out.at(250,100).a==0&&out.at(20,100).a==255,"upstream black square moves while white outside mask pixels keeps revealing");
    maskFrame.layers[0].maskLinked=true;LayerHandleEdit relinked(maskFrame,false,5,true);relinked.draft.x+=50;auto relinkedFrame=relinked.preview();check(relinked.kind==HandleTargetKind::Layer&&relinkedFrame.layers[0].maskPlacement->x==150&&relinkedFrame.layers[0].image==image,"relinking carries previously independent mask with subsequent layer handle move");
    l.mask=std::make_shared<GrayImage>(400,200,uint8_t(0));for(int y=50;y<150;++y)for(int x=100;x<200;++x)l.mask->at(x,y)=255;LayerHandleEdit hideEdit(masked,true,6,true);hideEdit.draft.x+=100;out=composite(hideEdit.preview());
    check(out.at(20,100).a==0&&out.at(250,100).a==255&&out.at(150,100).a==0,"upstream moved hide-all mask keeps hiding outside its own grid");
    maskEdit.draft.rotation=90;maskEdit.draft.width=300;maskEdit.draft.height=150;auto transformedMask=maskEdit.preview();saveProject(transformedMask,root/L"mask-handles.comp");loaded=loadProject(root/L"mask-handles.comp");
    check(clipboardEqual(composite(loaded),composite(transformedMask))&&samePlacement(*loaded.layers[0].maskPlacement,maskEdit.draft)&&!loaded.layers[0].maskLinked,"independent mask resize rotation and link state persist with unchanged image source");
    history.clear();history.push(masked);committed=hideEdit.preview();check(history.undo(committed)&&!committed.layers[0].maskPlacement&&!history.canUndo()&&committed.layers[0].image==image,"one independent mask undo restores optional placement and source image");
}
