// LayerMerge.swift / PixelFilter.trimmed fixtures; Windows compositor replaces CGContext.
static void mergeTests(const fs::path& root){
    Image alphaGrid(256,256);
    for(int a=0;a<256;++a)for(int c=0;c<256;++c){uint8_t v=uint8_t(std::min(c,a));alphaGrid.at(c,a)={v,uint8_t(a-v),uint8_t(std::min(255-c,a)),uint8_t(a)};}
    auto alphaPath=root/L"premultiplied-grid.png";savePNG(alphaGrid,alphaPath);auto alphaRead=loadImage(alphaPath);
    check(pixelEqual(alphaRead,alphaGrid),"PNG roundtrip exactly preserves all 32896 valid premultiplied channel alpha pairs");
    for(int cycle=0;cycle<5;++cycle){auto path=root/(L"alpha-cycle-"+std::to_wstring(cycle)+L".png");savePNG(alphaRead,path);alphaRead=loadImage(path);}
    check(pixelEqual(alphaRead,alphaGrid),"five repeated PNG saves never accumulate translucent color drift");
    check(alphaGrid.at(100,173).b==100&&alphaGrid.at(100,173).g==73,"PNG writer leaves original premultiplied source buffer untouched");
    Document d;d.id=newID();d.width=10;d.height=8;d.active=-1;
    check(!canMergeLayers(d)&&!mergeLayers(d),"empty merge is unavailable and leaves document intact");
    auto base=layer(3,2,solid(0,0,255));base.name=L"下层 Base";base.x=2;base.y=3;
    auto top=layer(2,2,solid(255,0,0,128));top.x=3;top.y=3;top.opacity=.5;
    d.layers={base,top};d.active=0;check(!canMergeLayers(d)&&!mergeLayers(d),"bottom sibling cannot merge down");
    d.active=1;auto original=d;auto expected=composite(d);History history;history.push(d);
    check(canMergeLayers(d)&&mergeLayers(d)&&d.layers.size()==1&&d.active==0,"merge down replaces exactly two layers and selects result");
    const auto mergedID=d.layers[0].id;
    check(d.layers[0].id!=base.id&&d.layers[0].id!=top.id&&d.layers[0].name==base.name,"merge creates new identity with lower layer name");
    check(d.layers[0].x==2&&d.layers[0].y==3&&d.layers[0].width==3&&d.layers[0].height==2&&d.layers[0].image->width==3,"merge trims alpha bounds without shifting document pixels");
    check(d.layers[0].visible&&d.layers[0].opacity==1&&d.layers[0].blend==Blend::Normal&&!d.layers[0].mask&&d.layers[0].maskSourceID.empty()&&!d.layers[0].maskPlacement,"merged pixel layer resets baked appearance and mask metadata");
    check(pixelEqual(composite(d),expected),"normal translucent merge preserves composited pixels");
    check(base.image->at(0,0).b==255&&top.image->at(0,0).a==128,"merge never mutates shared source assets");
    check(history.undo(d)&&d.layers.size()==2&&d.layers[0].image==base.image&&pixelEqual(composite(d),expected),"merge undo restores original layers and shared source pixels");
    check(history.redo(d)&&d.layers.size()==1&&d.layers[0].id==mergedID,"merge redo restores the same result identity");
    auto package=root/L"merge.comp";saveProject(d,package);auto reopened=loadProject(package);
    check(reopened.layers[0].id==mergedID&&reopened.layers[0].name==base.name&&pixelEqual(composite(reopened),expected),"merged cropped layer survives project save and reopen");
    auto png=root/L"merge.png";savePNG(composite(d),png);check(pixelEqual(loadImage(png),expected),"merged PNG export retains alpha and pixels");
    bool allBlends=true;for(int mode=0;mode<BlendCount;++mode){d=original;d.layers[1].blend=Blend(mode);auto before=composite(d);mergeLayers(d);allBlends&=pixelEqual(composite(d),before);}check(allBlends,"all 24 upper blend modes bake into isolated merge pixels");
    d=original;addMask(d.layers[0],true);d.layers[0].mask=std::make_shared<GrayImage>(3,2,uint8_t(128));addMask(d.layers[1],true);d.layers[1].mask=std::make_shared<GrayImage>(2,2,uint8_t(64));
    auto before=composite(d);mergeLayers(d);check(pixelEqual(composite(d),before),"merge bakes both raster masks and layer opacity exactly once");
    d=original;addMask(d.layers[1],false);d.layers[1].maskEnabled=false;before=composite(d);mergeLayers(d);check(pixelEqual(composite(d),before),"disabled mask is not accidentally applied during merge");
    d=original;d.layers[1].rotation=37;d.layers[1].width=4.5;d.layers[1].x=1.25;d.layers[1].flipX=true;before=composite(d);mergeLayers(d);check(pixelEqual(composite(d),before),"rotated scaled fractional flipped layers bake at document pixel centers");
    d=original;d.layers[1].visible=false;before=composite(d);mergeLayers(d);check(pixelEqual(composite(d),before)&&d.layers[0].visible,"hidden upper layer is removed but contributes no pixels");
    d=original;d.layers[0].visible=false;d.layers[1].visible=false;mergeLayers(d);check(d.layers.size()==1&&d.layers[0].width==10&&d.layers[0].height==8&&composite(d).at(3,3).a==0,"fully hidden merge produces full canvas transparent layer as upstream trim fallback");
    d=original;d.layers[0].x=-30;d.layers[1].x=-30;mergeLayers(d);check(d.layers[0].image->width==10&&composite(d).at(0,0).a==0,"merge ignores pixels outside canvas and handles empty rendered extent");
    d=original;d.layers[0].image=std::make_shared<Image>(*d.layers[0].image);d.layers[0].image->at(0,0)={};d.layers[0].image->at(1,0)=solid(0,0,255,1);d.layers[1].visible=false;mergeLayers(d);check(composite(d).at(3,3).a==1,"trim includes alpha one instead of dropping nearly transparent pixels");
    Layer folder;folder.id=newID();folder.isGroup=true;folder.name=L"组 Group";folder.width=10;folder.height=8;
    d=original;d.layers.insert(d.layers.begin(),folder);d.layers[1].parentID=folder.id;d.layers[2].parentID=folder.id;d.active=0;d.layers[0].opacity=.5;addMask(d.layers[0],true);d.layers[0].mask=std::make_shared<GrayImage>(1,1,uint8_t(128));
    auto groupOriginal=d;before=composite(d);check(canMergeLayers(d)&&mergeLayers(d)&&d.layers.size()==1&&d.layers[0].name==folder.name&&!d.layers[0].isGroup,"merge group replaces folder and all pixel descendants with group named pixel layer");
    check(pixelEqual(composite(d),before),"group opacity and raster mask bake once into merged group");
    d=groupOriginal;d.active=1;check(!canMergeLayers(d),"first child cannot merge with a layer outside its folder");
    d.active=2;auto isolatedPair=composite(original);mergeLayers(d);auto pairResult=composite(d);auto isolatedPixel=isolatedPair.at(3,3);for(int c=0;c<4;++c)(&isolatedPixel.b)[c]=uint8_t((int((&isolatedPixel.b)[c])*128+127)/255);auto expectedParentPixel=over(Pixel{},isolatedPixel,.5,Blend::Normal);check(d.layers.size()==2&&d.layers[d.active].parentID==folder.id&&d.layers[0].opacity==.5&&memcmp(&pairResult.at(3,3),&expectedParentPixel,4)==0,"merge down isolates pair then retains ancestor opacity as upstream pass-through rule");
    Layer nested=folder;nested.id=newID();nested.parentID=folder.id;nested.name=L"Nested";nested.opacity=.7;
    d=groupOriginal;d.layers.insert(d.layers.begin()+1,nested);d.layers[2].parentID=nested.id;before=composite(d);d.active=0;mergeLayers(d);check(d.layers.size()==1&&pixelEqual(composite(d),before),"group merge includes nested descendants in hierarchy render order");
    d=groupOriginal;d.layers.resize(1);d.active=0;check(!canMergeLayers(d)&&!mergeLayers(d),"empty group merge is disabled");
    d=original;d.layers.insert(d.layers.begin(),folder);d.active=1;check(!canMergeLayers(d),"merge down refuses a folder as lower sibling");
    d=original;d.layers[0].image=std::make_shared<Image>(*d.layers[0].image);d.layers[0].image->at(0,0)={};d.layers[1].maskSourceID=d.layers[0].id;before=composite(d);mergeLayers(d);check(pixelEqual(composite(d),before)&&d.layers[0].maskSourceID.empty(),"merge bakes internal clipping stack without alpha thickening");
    auto dependent=layer(10,8,solid(0,255,0));dependent.name=L"Dependent";
    d=original;dependent.maskSourceID=d.layers[0].id;d.layers.push_back(dependent);d.active=1;auto dependentImage=dependent.image;mergeLayers(d);
    check(d.layers.size()==2&&d.layers[1].maskSourceID==d.layers[0].id&&d.layers[1].image==dependentImage,"external clipping dependent retargets merged identity without changing pixels");
    d=original;auto source=layer(10,8,solid(0,0,0,32));source.visible=false;d.layers.insert(d.layers.begin(),source);d.layers[1].maskSourceID=source.id;d.active=2;
    Document isolated=original;before=composite(isolated);mergeLayers(d);Document only=d;only.layers.erase(only.layers.begin());only.active=0;
    check(d.layers.size()==2&&d.layers[0].id==source.id&&d.layers[1].maskSourceID.empty()&&pixelEqual(composite(only),before),"merge disconnects source outside plan instead of baking external clipping");
    d=groupOriginal;auto outer=folder;outer.id=newID();outer.name=L"Outer";outer.opacity=.4;d.layers[0].parentID=outer.id;d.layers.insert(d.layers.begin(),outer);d.active=1;auto isolatedGroup=composite(groupOriginal);mergeLayers(d);
    auto nestedPixel=composite(d).at(3,3);auto expectedNested=over(Pixel{},isolatedGroup.at(3,3),.4,Blend::Normal);check(d.layers.size()==2&&d.layers[1].parentID==outer.id&&d.layers[0].opacity==.4&&memcmp(&nestedPixel,&expectedNested,4)==0,"merge nested group preserves ancestor opacity outside isolated baked subtree");
    d=original;auto untouched=layer(1,1,solid(0,255,0));untouched.x=9;d.layers.push_back(untouched);d.active=1;mergeLayers(d);
    check(d.layers.size()==2&&d.layers[1].id==untouched.id&&d.layers[1].image==untouched.image&&d.active==0,"merge insertion preserves unaffected stacking order and assets");
}
