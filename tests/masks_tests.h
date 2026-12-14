// Behavioral fixtures translated from upstream LayerMaskTests.swift (MIT).
// CPU/WIC replaces CGImage/CGContext; these are not Mac golden-image tests.
static void maskTests(const fs::path& root){
    Document d;d.id=newID();d.width=2;d.height=2;d.active=0;d.layers={layer(2,2,solid(255,0,0))};d.layers[0].sampling=LayerSampling::Nearest;
    auto& l=d.layers[0];auto source=l.image;addMask(l);auto initial=l.mask;
    check(initial->width==1&&initial->at(0,0)==255&&source==l.image,"reveal mask is one white pixel and leaves source identity intact");
    addMask(l,false);check(l.mask==initial,"adding a second mask is a no-op");
    check(composite(d).at(1,1).a==255,"white mask reveals original");fillMask(l,0);check(composite(d).at(1,1).a==0,"black mask hides original");
    l.maskEnabled=false;check(composite(d).at(1,1).a==255,"disabled mask bypasses coverage");rejects([&]{strokeMask(l,0,0,1,1,1,0);},"disabled mask refuses painting");l.maskEnabled=true;
    l.mask=std::make_shared<GrayImage>(2,2);l.mask->pixels={255,0,128,255};auto coverage=composite(d);
    check(coverage.at(0,0).a==255&&coverage.at(1,0).a==0&&coverage.at(0,1).a==128,"Gray8 mask preserves full zero and half coverage");
    l.opacity=.5;coverage=composite(d);check(coverage.at(0,0).a==128&&coverage.at(0,1).a==64,"mask multiplies layer opacity");l.opacity=1;
    l.flipX=true;coverage=composite(d);check(coverage.at(0,0).a==0&&coverage.at(1,0).a==255&&coverage.at(1,1).a==128,"linked mask flips with layer pixels");l.flipX=false;
    l.rotation=90;coverage=composite(d);std::vector<int> alphas;for(auto p:coverage.pixels)alphas.push_back(p.a);std::sort(alphas.begin(),alphas.end());check(alphas==std::vector<int>({0,128,255,255}),"linked mask rotates without losing coverage");l.rotation=0;
    Document enlarged=d;enlarged.width=enlarged.height=4;enlarged.layers[0].width=enlarged.layers[0].height=4;coverage=composite(enlarged);
    check(coverage.at(0,0).a==255&&coverage.at(1,1).a==255&&coverage.at(2,0).a==0&&coverage.at(0,2).a==128,"nearest scaled layer carries its mask");
    auto originalMask=l.mask;History history;history.push(d);invertMask(l);check(l.mask!=originalMask&&originalMask->at(0,0)==255&&l.image==source,"mask invert detaches coverage without copying source");
    check(history.undo(d)&&d.layers[0].mask==originalMask,"mask undo restores shared original coverage");check(history.redo(d)&&d.layers[0].mask->at(0,0)==0,"mask redo restores inverse");history.undo(d);
    // Reacquire references after history replaces the document.
    Document brush;brush.id=newID();brush.width=96;brush.height=64;brush.active=0;brush.layers={layer(96,64,solid(80,120,200))};addMask(brush.layers[0]);
    auto photo=brush.layers[0].image;Document before=brush;auto rect=strokeMask(brush.layers[0],8,32,88,32,4,0);auto painted=composite(brush);auto partial=composite(before);
    compositeRegion(brush,partial,canvasRegion(brush.layers[0],rect,96,64,true));check(memcmp(partial.pixels.data(),painted.pixels.data(),painted.pixels.size()*4)==0,"mask dirty composite matches full render");
    bool continuous=true;for(int x=8;x<88;++x)continuous&=painted.at(x,32).a==0;check(continuous&&painted.at(48,2).a==255,"long mask stroke is continuous and preserves surrounding coverage");
    check(photo==brush.layers[0].image&&photo->at(48,32).a==255&&before.layers[0].mask->width==1,"mask stroke preserves original photo and previous mask snapshot");
    strokeMask(brush.layers[0],8,32,88,32,6,255);check(composite(brush).at(48,32).a==255,"white stroke restores pixels hidden by black stroke");
    auto copy=brush;copy.layers[0].rotation=31;copy.layers[0].flipY=true;copy.layers[0].width=80;copy.layers[0].x=7;auto prior=composite(copy);auto dirty=strokeMask(copy.layers[0],10,20,60,40,7,0);auto full=composite(copy);
    compositeRegion(copy,prior,canvasRegion(copy.layers[0],dirty,copy.width,copy.height,true));check(memcmp(prior.pixels.data(),full.pixels.data(),full.pixels.size()*4)==0,"rotated flipped mask dirty bounds match full composite");
    Document folders=d;folders.layers[0].opacity=1;folders.layers[0].mask=std::make_shared<GrayImage>(1,1,uint8_t(128));addGroup(folders,L"Outer",true);auto group=folders.active;addMask(folders.layers[group]);fillMask(folders.layers[group],128);
    check(composite(folders).at(0,0).a==64,"folder mask multiplies child mask");
    auto innerID=folders.layers[group].id;addGroup(folders,L"Nested outer",true);group=layerIndex(folders,innerID);addMask(folders.layers[folders.active]);fillMask(folders.layers[folders.active],128);check(composite(folders).at(0,0).a==32,"nested folder masks multiply independently");
    folders.layers[folders.active].maskEnabled=false;check(composite(folders).at(0,0).a==64,"disabled ancestor mask does not attenuate descendants");
    folders.layers[group].width=1;check(composite(folders).at(1,0).a==0,"folder mask clips outside its transform extent");folders.layers[group].width=2;
    auto folderBefore=folders;auto folderPartial=composite(folders);auto groupDirty=strokeMask(folders.layers[group],0,0,1,1,1,0);compositeRegion(folders,folderPartial,canvasRegion(folders.layers[group],groupDirty,2,2,true));auto folderFull=composite(folders);
    check(memcmp(folderFull.pixels.data(),folderPartial.pixels.data(),16)==0&&folders.layers[group].image==nullptr,"folder mask painting updates descendants without creating folder pixels");
    Document overlap;overlap.id=newID();overlap.width=overlap.height=1;Layer g;g.id=newID();g.isGroup=true;g.width=g.height=1;addMask(g);fillMask(g,128);overlap.layers={g,layer(1,1,solid(255,0,0)),layer(1,1,solid(0,0,255))};overlap.layers[1].parentID=g.id;overlap.layers[2].parentID=g.id;
    check(composite(overlap).at(0,0).a==192,"folder mask remains pass-through instead of masking a flattened group");
    bool blends=true;for(int b=0;b<BlendCount;++b){Document q;q.width=q.height=1;q.layers={layer(1,1,solid(41,101,177)),layer(1,1,solid(201,81,33))};q.layers[1].blend=Blend(b);addMask(q.layers[1]);fillMask(q.layers[1],128);auto expected=over(q.layers[0].image->at(0,0),solid(201,81,33,128),1,Blend(b));auto actual=composite(q).at(0,0);blends&=memcmp(&expected,&actual,4)==0;}check(blends,"all 24 blend modes consume masked premultiplied source");
    auto package=root/L"masks.comp";saveProject(d,package);auto loaded=loadProject(package);check(loaded.layers[0].mask->pixels==d.layers[0].mask->pixels&&loaded.layers[0].maskEnabled,"Gray8 project mask roundtrip");
    auto expected=composite(d),actual=composite(loaded);check(memcmp(expected.pixels.data(),actual.pixels.data(),16)==0,"mask project reopen preserves composited pixels");
    auto png=root/L"mask-export.png";savePNG(expected,png);auto exported=loadImage(png);check(exported.at(1,0).a==0&&exported.at(0,1).a==128,"flattened PNG export includes mask transparency");
    auto groupPackage=root/L"group-masks.comp";saveProject(folderBefore,groupPackage);auto groupLoaded=loadProject(groupPackage);check(groupLoaded.layers[groupLoaded.active].mask&&!groupLoaded.layers[groupLoaded.active].maskEnabled,"disabled group mask survives save and reopen");
    nlohmann::json groupManifest;{std::ifstream in(groupPackage/L"manifest.json");in>>groupManifest;}groupManifest["version"]=5;{std::ofstream out(groupPackage/L"manifest.json");out<<groupManifest.dump(2);}rejects([&]{loadProject(groupPackage);},"folder mask requires format version six or later");
    auto duplicates=brush;duplicateSubtree(duplicates,L" copy");auto oldMask=duplicates.layers[0].mask;strokeMask(duplicates.layers[duplicates.active],8,16,88,16,4,0);check(duplicates.layers[0].mask==oldMask&&oldMask->at(40,16)==255&&duplicates.layers[duplicates.active].mask->at(40,16)==0,"duplicate mask detaches on paint and preserves original layer");
    nlohmann::json manifest;{std::ifstream in(package/L"manifest.json");in>>manifest;}check(manifest["version"]==4,"raster mask project writes format version four");auto write=[&](const nlohmann::json& j){std::ofstream out(package/L"manifest.json");out<<j.dump(2);};
    auto modified=manifest;modified["version"]=3;write(modified);rejects([&]{loadProject(package);},"mask fields are rejected on pre-mask project version");
    modified=manifest;modified["layers"][0]["maskFile"]="../outside.png";write(modified);rejects([&]{loadProject(package);},"mask asset traversal is rejected");
    modified=manifest;modified["layers"][0]["maskLinked"]=false;write(modified);check(!loadProject(package).layers[0].maskLinked,"unlinked mask metadata loads without flattening");
    modified=manifest;modified["layers"][0]["maskLinked"]=true;modified["layers"][0].erase("maskEnabled");write(modified);check(loadProject(package).layers[0].maskEnabled,"missing enabled flag defaults true and explicit linked flag is accepted");
    modified=manifest;modified["layers"][0].erase("maskFile");write(modified);rejects([&]{loadProject(package);},"orphan mask metadata is rejected");
    modified=manifest;modified["layers"][0]["maskPlacement"]=modified["layers"][0]["transform"];write(modified);check(loadProject(package).layers[0].maskPlacement.has_value(),"placed mask metadata loads without losing placement");
    write(manifest);auto asset=package/L"images"/wide(d.layers[0].id+".mask.png");fs::remove(asset);rejects([&]{loadProject(package);},"missing mask fails instead of revealing source");rejects([&]{saveProject(d,package);},"damaged mask project cannot be overwritten");
    savePNG(*d.layers[0].image,asset);rejects([&]{loadProject(package);},"color PNG cannot masquerade as Gray8 mask");
    auto invalid=d;invalid.layers[0].mask=std::make_shared<GrayImage>(1,1);invalid.layers[0].mask->pixels.clear();rejects([&]{validate(invalid);},"malformed mask pixel buffer is rejected");
}
