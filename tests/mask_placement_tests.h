// Ported behavior fixtures: upstream MaskTransformTests.swift / LayerMask.swift.
static Document placedFixture(bool revealing=true){
    Document d;d.id=newID();d.width=700;d.height=300;d.active=0;d.layers={layer(400,200,solid(255,0,0))};auto& l=d.layers[0];l.sampling=LayerSampling::Nearest;
    l.mask=std::make_shared<GrayImage>(400,200,uint8_t(revealing?255:0));for(int y=50;y<150;++y)for(int x=100;x<200;++x)l.mask->at(x,y)=revealing?0:255;return d;
}
static void placementTests(const fs::path& root){
    auto base=placedFixture();auto source=base.layers[0].image;auto mask=base.layers[0].mask;
    auto linked=base;Placement moved=linked.layers[0];moved.x=100;setLayerPlacement(linked.layers[0],moved);
    check(!linked.layers[0].maskPlacement&&linked.layers[0].mask==mask&&linked.layers[0].image==source,"linked mask follows layer without resampling either asset");
    auto image=composite(linked);check(image.at(250,100).a==0&&image.at(150,100).a==255,"linked layer movement carries hidden square");
    auto unlinked=base;unlinked.layers[0].maskLinked=false;History h;h.push(unlinked);setLayerPlacement(unlinked.layers[0],moved);image=composite(unlinked);
    check(unlinked.layers[0].maskPlacement&&unlinked.layers[0].maskPlacement->x==0,"unlinked image movement pins mask to original document location");
    check(image.at(150,100).a==0&&image.at(250,100).a==255&&image.at(450,100).a==255,"unlinked hole stays fixed and white mask edge reveals beyond mask extent");
    check(h.undo(unlinked)&&!unlinked.layers[0].maskPlacement&&!unlinked.layers[0].maskLinked&&unlinked.layers[0].x==0,"undo image movement restores unlinked state and implicit placement");
    check(h.redo(unlinked)&&unlinked.layers[0].maskPlacement->x==0&&unlinked.layers[0].x==100,"redo image movement restores pinned placement");
    auto maskOnly=base;maskOnly.layers[0].maskLinked=false;setMaskPlacement(maskOnly.layers[0],moved);image=composite(maskOnly);
    check(maskOnly.layers[0].x==0&&maskOnly.layers[0].mask==mask&&maskOnly.layers[0].image==source,"moving mask alone preserves layer placement and both assets");
    check(image.at(150,100).a==255&&image.at(250,100).a==0&&image.at(20,100).a==255,"independent mask movement shifts hidden square with white background");
    maskOnly.layers[0].maskLinked=true;Placement next=maskOnly.layers[0];next.x=50;setLayerPlacement(maskOnly.layers[0],next);
    check(maskOnly.layers[0].maskPlacement->x==150,"relink retains offset and carries placed mask with subsequent layer movement");
    next.width=800;setLayerPlacement(maskOnly.layers[0],next);check(std::abs(maskOnly.layers[0].maskPlacement->x-250)<.001&&maskOnly.layers[0].maskPlacement->width==800,"linked resize scales mask offset about layer transform");
    auto dark=placedFixture(false);dark.layers[0].maskLinked=false;setMaskPlacement(dark.layers[0],moved);image=composite(dark);
    check(image.at(20,100).a==0&&image.at(250,100).a==255,"moved hide-all mask keeps hiding outside its pixels");
    Placement back=dark.layers[0];setMaskPlacement(dark.layers[0],back);check(!dark.layers[0].maskPlacement,"moving mask onto layer normalizes to implicit placement");
    auto sameSampling=back;sameSampling.sampling=back.sampling==LayerSampling::Nearest?LayerSampling::High:LayerSampling::Nearest;check(samePlacement(back,sameSampling),"same placement ignores sampling like upstream");
    GrayImage low(1,1,127),high(1,1,128);check(maskBackground(low)==0&&maskBackground(high)==255,"mask background threshold rounds majority edge at half gray");
    auto rotated=base;rotated.layers[0].maskLinked=false;Placement pose=rotated.layers[0];pose.x=50;pose.y=30;pose.width=240;pose.height=140;pose.rotation=37;pose.flipX=true;setMaskPlacement(rotated.layers[0],pose);
    auto prior=composite(rotated);auto beforeMask=rotated.layers[0].mask;auto changed=strokeMask(rotated.layers[0],130,80,210,100,8,0);auto full=composite(rotated);compositeRegion(rotated,prior,canvasRegion(rotated.layers[0],changed,rotated.width,rotated.height,true));
    check(memcmp(prior.pixels.data(),full.pixels.data(),full.pixels.size()*4)==0,"rotated scaled placed-mask stroke dirty result matches full render");
    check(rotated.layers[0].mask!=beforeMask&&rotated.layers[0].mask->width==400&&rotated.layers[0].image==source,"placed mask painting preserves own grid and original photo with copy on write");
    auto paint=base;paint.layers[0].maskLinked=false;setMaskPlacement(paint.layers[0],moved);strokeMask(paint.layers[0],300,30,300,30,8,0);
    check(paint.layers[0].mask->at(200,30)==0&&paint.layers[0].mask->at(300,30)==255,"painting coordinates map through independent placement");
    auto uniform=base;fillMask(uniform.layers[0],255);uniform.layers[0].maskLinked=false;setMaskPlacement(uniform.layers[0],moved);makeMaskEditable(uniform.layers[0]);check(uniform.layers[0].mask->width==400&&uniform.layers[0].mask->height==200,"solid placed mask expands to one pixel per document pixel");
    fillMask(uniform.layers[0],255);setLayerPlacement(uniform.layers[0],moved);check(!uniform.layers[0].maskPlacement,"uniform one pixel mask sheds irrelevant placement on layer movement");
    auto group=base;group.layers[0].maskLinked=false;addGroup(group,L"Folder",true);auto box=*groupTransformBox(group,group.active);auto groupMove=box;groupMove.x+=70;transformGroup(group,box,groupMove);auto& child=group.layers[layerIndex(group,base.layers[0].id)];
    check(child.x==70&&child.maskPlacement&&child.maskPlacement->x==0,"group transform leaves unlinked descendant mask fixed");
    child.maskLinked=true;box=*groupTransformBox(group,group.active);groupMove=box;groupMove.x+=30;transformGroup(group,box,groupMove);check(child.maskPlacement->x==30,"group transform carries linked placed descendant mask");
    auto oldPlacement=*child.maskPlacement;auto beforeFlip=composite(group);flipGroup(group,true);auto flipped=composite(group);check(flipped.at(420,100).a==0&&flipped.at(150,100).a==255,"group flip mirrors linked mask coverage about group center");flipGroup(group,true);auto twice=composite(group);check(std::abs(child.maskPlacement->x-oldPlacement.x)<.001&&memcmp(beforeFlip.pixels.data(),twice.pixels.data(),twice.pixels.size()*4)==0,"two group flips restore placed mask pixels");
    auto package=root/L"placed-mask.comp";saveProject(rotated,package);auto loaded=loadProject(package);check(!loaded.layers[0].maskLinked&&samePlacement(*loaded.layers[0].maskPlacement,pose)&&loaded.layers[0].maskPlacement->sampling==pose.sampling,"independent position rotation size flips sampling and link flag roundtrip");
    auto reopened=composite(loaded);check(memcmp(reopened.pixels.data(),full.pixels.data(),full.pixels.size()*4)==0,"placed-mask project save reopen keeps exact Windows composite");
    auto disabled=rotated;disabled.layers[0].maskEnabled=false;saveProject(disabled,root/L"disabled-placed.comp");check(!loadProject(root/L"disabled-placed.comp").layers[0].maskEnabled,"disabled placed mask persists enabled state");
    rejects([&]{Placement bad=pose;bad.width=0;setMaskPlacement(rotated.layers[0],bad);},"zero sized independent mask transform is rejected");
    rejects([&]{Placement bad=pose;bad.x=std::numeric_limits<double>::infinity();setMaskPlacement(rotated.layers[0],bad);},"nonfinite independent transform is rejected");
    nlohmann::json j;{std::ifstream in(package/L"manifest.json");in>>j;}auto original=j;auto write=[&]{std::ofstream out(package/L"manifest.json");out<<j.dump(2);};
    j["layers"][0]["maskPlacement"]["unknown"]=true;write();rejects([&]{loadProject(package);},"unknown placement metadata is rejected");
    j=original;j["layers"][0]["maskPlacement"]["size"]={-1,200};write();rejects([&]{loadProject(package);},"malformed serialized placement is rejected");
    j=original;j["layers"][0].erase("maskFile");write();rejects([&]{loadProject(package);},"independent placement requires actual mask asset");
    j=original;j["layers"][0]["maskLinked"]="no";write();rejects([&]{loadProject(package);},"link flag must be boolean");
    j=original;j["layers"][0]["isGroup"]=true;j["layers"][0].erase("imageFile");j["version"]=8;write();auto placedFolder=loadProject(package);check(placedFolder.layers[0].isGroup&&placedFolder.layers[0].maskPlacement&&sameTransform(*placedFolder.layers[0].maskPlacement,pose),"folder mask placement loads without losing its transform");
    j["layers"][0]["maskPlacement"]["unknown"]=true;write();rejects([&]{saveProject(rotated,package);},"unsupported folder placement metadata cannot be overwritten");
}
