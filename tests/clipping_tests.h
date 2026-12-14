// Fixtures translated from LiveMaskTests.swift / GroupTests.swift (MIT).
// Windows CPU/WIC replaces CGContext; no Mac golden images are claimed.
static bool pixelEqual(const Image& a,const Image& b){return a.width==b.width&&a.height==b.height&&memcmp(a.pixels.data(),b.pixels.data(),a.pixels.size()*4)==0;}
static void clippingTests(const fs::path& root){
    auto fixture=[](const std::vector<uint8_t>& alpha,Pixel color){auto l=layer(2,2,color);l.sampling=LayerSampling::Nearest;for(size_t i=0;i<4;++i){l.image->pixels[i]=solid(color.r,color.g,color.b,alpha[i]);}return l;};
    auto alphaEqual=[](const Image& im,const std::vector<uint8_t>& expected){for(size_t i=0;i<expected.size();++i)if(im.pixels[i].a!=expected[i])return false;return true;};
    Document d;d.id=newID();d.width=d.height=2;d.active=1;d.layers={fixture({255,128,32,0},solid(0,0,0)),fixture({255,255,255,255},solid(255,0,0))};
    auto original=d;auto base=d.layers[0].id,target=d.layers[1].id;
    check(!canToggleClipping(d,0)&&canToggleClipping(d,1),"upstream bottom sibling cannot create clipping while upper sibling can");
    check(!toggleClipping(d,0)&&toggleClipping(d,1)&&d.layers[1].maskSourceID==base,"create clipping links upper layer to lower sibling");
    auto result=composite(d);check(alphaEqual(result,{255,128,32,0}),"clipping stack preserves soft base alpha instead of thickening it");
    bool noFringe=true;for(auto p:result.pixels)noFringe&=p.r==p.a&&p.g==0&&p.b==0;check(noFringe,"clipped color preserves soft edges without black fringe");
    d.layers[1].opacity=.5;check(alphaEqual(composite(d),{255,128,32,0}),"translucent clipped child leaves shared base alpha unchanged");d.layers[1].opacity=1;
    d.layers[0].opacity=.5;check(alphaEqual(composite(d),{128,64,16,0}),"base opacity controls entire shared clipping stack alpha");d.layers[0].opacity=1;
    auto white=fixture({255,255,255,255},solid(255,255,255));d.layers.insert(d.layers.begin(),white);d.active=2;
    result=composite(d);bool whiteEdges=true;for(auto p:result.pixels)whiteEdges&=p.r==255&&p.a==255;check(whiteEdges,"clipped red over white has no dark soft-edge fringe");d.layers.erase(d.layers.begin());d.active=1;
    d.layers.push_back(fixture({255,255,255,255},solid(0,255,0)));d.active=2;toggleClipping(d,2);
    check(d.layers[2].maskSourceID==base,"second clipped child shares original base rather than previous child");
    check(alphaEqual(composite(d),{255,128,32,0}),"multiple clipped children preserve one base alpha");
    toggleClipping(d,2);check(d.layers[2].maskSourceID.empty()&&d.layers[1].maskSourceID==base,"releasing top child retains lower clipping");toggleClipping(d,2);
    History history;history.push(d);toggleClipping(d,1);check(d.layers[1].maskSourceID.empty()&&d.layers[2].maskSourceID.empty(),"releasing lower clipped child releases contiguous children above");
    check(history.undo(d)&&d.layers[2].maskSourceID==base,"clipping release undo restores whole shared stack");check(history.redo(d)&&d.layers[1].maskSourceID.empty(),"clipping release redo restores released stack");history.undo(d);
    d.active=2;moveSibling(d,-1);moveSibling(d,-1);check(d.layers.front().id!=base&&d.layers.front().maskSourceID.empty(),"moving clipped child below base releases detached dependency");
    d=original;d.layers[0].maskSourceID=d.layers[1].id;d.layers[1].visible=false;
    d.layers[1].image=fixture({255,0,128,255},solid(0,0,0)).image;d.layers[0].image=fixture({255,255,255,255},solid(255,0,0)).image;
    result=composite(d);check(alphaEqual(result,{255,0,128,255}),"hidden black source supplies its alpha independent of color and visibility");
    d.layers[1].opacity=.5;check(alphaEqual(composite(d),{128,0,64,128}),"hidden source opacity attenuates dependency coverage");d.layers[1].opacity=1;
    addMask(d.layers[0]);fillMask(d.layers[0],128);check(alphaEqual(composite(d),{128,0,64,128}),"target raster mask multiplies independent live alpha");d.layers[0].mask.reset();
    addMask(d.layers[1]);fillMask(d.layers[1],128);check(alphaEqual(composite(d),{128,0,64,128}),"source raster mask contributes to live alpha");d.layers[1].maskEnabled=false;check(alphaEqual(composite(d),{255,0,128,255}),"disabled source mask does not attenuate clipping");d.layers[1].mask.reset();
    d.layers[1].x=1;check(alphaEqual(composite(d),{0,255,0,128}),"moving hidden source changes document-space clipping coverage");d.layers[1].x=0;
    d.layers.push_back(fixture({0,255,255,255},solid(0,0,255)));d.layers.back().visible=false;d.layers[1].maskSourceID=d.layers[2].id;
    check(alphaEqual(composite(d),{0,0,128,255}),"independent clipping dependency chains multiply alpha");
    check(!canLinkClipping(d,0,2)&&!canLinkClipping(d,0,0),"cycle and self-link commands are refused before mutation");
    auto bad=d;bad.layers[2].maskSourceID=bad.layers[0].id;rejects([&]{validate(bad);},"reject cyclic clipping document");bad=d;bad.layers[0].maskSourceID=newID();rejects([&]{validate(bad);},"reject missing clipping source");
    bad=d;bad.layers[2].image.reset();bad.layers[2].isGroup=true;rejects([&]{validate(bad);},"reject group used as clipping source");bad=d;bad.layers[0].image.reset();bad.layers[0].isGroup=true;rejects([&]{validate(bad);},"reject group with clipping dependency");
    auto package=root/L"clipping.comp";saveProject(d,package);auto loaded=loadProject(package);
    check(loaded.layers[0].maskSourceID==d.layers[1].id&&loaded.layers[1].maskSourceID==d.layers[2].id,"maskSourceID dependency chain persists in project");
    check(pixelEqual(composite(d),composite(loaded)),"clipping project reopen preserves composited pixels");
    auto png=root/L"clipping.png";savePNG(composite(d),png);check(pixelEqual(loadImage(png),composite(d)),"PNG export contains clipping alpha and color");
    nlohmann::json manifest;{std::ifstream in(package/L"manifest.json");in>>manifest;}check(manifest["version"]==5,"clipping-only project uses upstream format version five");
    auto writeManifest=[&](const nlohmann::json& value){std::ofstream out(package/L"manifest.json");out<<value.dump(2);};
    auto lower=manifest;auto source=lower["layers"][0]["maskSourceID"].get<std::string>();for(char& c:source)if(c>='A'&&c<='F')c=char(c-'A'+'a');lower["layers"][0]["maskSourceID"]=source;writeManifest(lower);check(loadProject(package).layers[0].maskSourceID==d.layers[1].id,"case-insensitive clipping UUIDs canonicalize on load");
    auto broken=manifest;broken["version"]=4;writeManifest(broken);rejects([&]{loadProject(package);},"reject clipping field before format version five");
    broken=manifest;broken["layers"][0]["maskSourceID"]=42;writeManifest(broken);rejects([&]{loadProject(package);},"reject non-string clipping source field");
    broken=manifest;broken["layers"][2]["maskSourceID"]=d.layers[0].id;writeManifest(broken);rejects([&]{loadProject(package);},"project loader rejects clipping cycles");rejects([&]{saveProject(d,package);},"refuse overwriting project with damaged clipping graph");writeManifest(manifest);
    auto before=composite(d);auto originalTarget=d.layers[0].image;d.active=2;check(clippingDependentsOfDeletion(d,2)==std::vector<int>{1},"delete finds direct dependents outside removed subtree");
    deleteSubtree(d,true);check(d.layers.size()==2&&d.layers[1].maskSourceID.empty()&&pixelEqual(before,composite(d)),"baking and deleting hidden source retains chained appearance");
    d=loaded;d.active=1;deleteSubtree(d,true);check(d.layers[0].maskSourceID.empty()&&pixelEqual(before,composite(d))&&d.layers[0].image!=originalTarget,"bake only live dependency into new target pixels");
    d=loaded;d.active=1;deleteSubtree(d,false);check(d.layers[0].maskSourceID.empty()&&composite(d).at(0,0).a==255,"remove-links deletion reveals original target pixels");
    d=original;toggleClipping(d,1);d.active=1;duplicateSubtree(d,L" copy");check(d.layers[d.active].maskSourceID==base,"duplicate clipped child preserves external base link");
    d=original;toggleClipping(d,1);d.active=0;addGroup(d,L"group",false);auto group=d.layers[d.active].id;
    placeLayer(d,layerIndex(d,base),group);check(d.layers[layerIndex(d,target)].maskSourceID.empty(),"moving base into different folder releases detached child");
    d=original;toggleClipping(d,1);Layer folder;folder.id=newID();folder.name=L"group";folder.isGroup=true;folder.width=folder.height=2;d.layers.insert(d.layers.begin(),folder);d.layers[1].parentID=d.layers[2].parentID=folder.id;d.active=0;duplicateSubtree(d,L" copy");
    auto duplicate=d.layers[d.active].id;int copiedBase=-1,copiedChild=-1;for(int i=0;i<int(d.layers.size());++i)if(d.layers[i].parentID==duplicate){if(d.layers[i].maskSourceID.empty())copiedBase=i;else copiedChild=i;}
    check(copiedBase>=0&&copiedChild>=0&&d.layers[copiedChild].maskSourceID==d.layers[copiedBase].id&&d.layers[copiedChild].maskSourceID!=base,"duplicated folder remaps internal clipping references");
    d=original;toggleClipping(d,1);d.layers.insert(d.layers.begin(),folder);d.layers[1].parentID=d.layers[2].parentID=folder.id;addMask(d.layers[0]);fillMask(d.layers[0],128);
    check(alphaEqual(composite(d),{128,64,16,0}),"folder raster mask clips shared stack once");
    d.active=0;ungroup(d);check(d.layers[1].maskSourceID==base&&alphaEqual(composite(d),{255,128,32,0}),"ungroup preserves adjacent child clipping and discards folder mask");
    d=original;toggleClipping(d,1);auto newLayer=fixture({255,255,255,255},solid(0,255,0));d.layers.push_back(newLayer);d.active=2;moveSibling(d,-1);check(d.layers[d.active].maskSourceID==base&&d.layers.back().maskSourceID==base,"moving ordinary layer into clipping stack adopts shared base");
    // Dirty updates must match full export even when painting a hidden alpha source.
    d=original;d.layers[0].maskSourceID=d.layers[1].id;d.layers[1].visible=false;d.active=1;auto partial=composite(d);auto dirty=stroke(d.layers[1],.5,.5,1.5,1.5,.6,solid(0,0,0),true);compositeRegion(d,partial,canvasRegion(d.layers[1],dirty,2,2));check(pixelEqual(partial,composite(d)),"painting alpha source dirty update equals full clipped render");
    CompositeCache cache;check(pixelEqual(composite(d,&cache),composite(d)),"clipping preview and uncached export agree with source cache enabled");
    d=original;toggleClipping(d,1);d.active=1;d.layers[1].x=.125;d.layers[1].width=2.25;CompositeCache clippedCache;
    check(pixelEqual(composite(d,&clippedCache),composite(d))&&clippedCache.raster,"transformed clipped source cache cold frame equals uncached render");auto cacheRaster=clippedCache.raster.get();
    bool cachedExact=true;for(int i=0;i<36;++i){auto placement=static_cast<Placement>(d.layers[1]);placement.x+=i*.03125;placement.rotation=i*10.;addMask(d.layers[1]);d.layers[1].maskLinked=false;setMaskPlacement(d.layers[1],placement);d.layers[1].blend=Blend(i%BlendCount);cachedExact&=pixelEqual(composite(d,&clippedCache),composite(d));}
    check(cachedExact&&clippedCache.raster.get()==cacheRaster,"clipped mask transforms reuse raw source cache with exact pixels across all blends");
    d.layers[1].image=std::make_shared<Image>(*d.layers[1].image);d.layers[1].image->at(0,0)=solid(0,255,0);++d.revision;check(pixelEqual(composite(d,&clippedCache),composite(d))&&clippedCache.source==d.layers[1].image,"editing clipped pixels invalidates cached source");
    d=original;d.layers[1].image.reset();toggleClipping(d,1);d.active=0;deleteSubtree(d,true);check(d.layers.size()==1&&!d.layers[0].image&&d.layers[0].maskSourceID.empty(),"bake deletion safely handles blank clipped target without image asset");
    // Shared stack uses the base blend mode on the backdrop, child mode inside.
    bool blends=true;for(int i=0;i<BlendCount;++i){d=original;d.layers[0].image=fixture({255,128,32,0},solid(70,90,120)).image;d.layers[0].blend=Blend(i);d.layers[1].blend=Blend::Screen;toggleClipping(d,1);d.layers.insert(d.layers.begin(),white);auto im=composite(d);
        for(size_t j=0;j<4;++j){auto basePixel=d.layers[1].image->pixels[j];auto a=basePixel.a;Pixel opaque=solid(70,90,120);if(a)for(int c=0;c<3;++c)(&opaque.b)[c]=uint8_t(std::min(255u,(unsigned((&basePixel.b)[c])*255+a/2)/a));auto mixed=over(opaque,d.layers[2].image->pixels[j],1,Blend::Screen);for(int c=0;c<3;++c)(&mixed.b)[c]=uint8_t(((&mixed.b)[c]*a+127)/255);mixed.a=a;auto expected=over(white.image->pixels[j],mixed,1,Blend(i));blends&=memcmp(&expected,&im.pixels[j],4)==0;}}
    check(blends,"all 24 base blend modes composite restored-alpha stack against backdrop");
    // Adding a hidden clipping pair must not change unrelated masked/blended layers.
    Document unrelated;unrelated.id=newID();unrelated.width=unrelated.height=16;unrelated.active=2;
    auto backdrop=layer(16,16,solid(50,70,90,210));Layer outer;outer.id=newID();outer.isGroup=true;outer.width=outer.height=16;outer.opacity=.81;addMask(outer);fillMask(outer,113);
    auto content=layer(7,11,solid(110,190,60,197));content.parentID=outer.id;content.x=3.125;content.y=2.375;content.width=12.5;content.height=9.25;content.rotation=13;content.flipX=true;content.opacity=.73;addMask(content);fillMask(content,117);unrelated.layers={backdrop,outer,content};
    bool unchanged=true;for(int i=0;i<BlendCount;++i){unrelated.layers[2].blend=Blend(i);auto expected=composite(unrelated);auto withClipping=unrelated;auto a=layer(1,1,solid(0,0,0)),b=layer(1,1,solid(255,0,0));a.visible=b.visible=false;b.maskSourceID=a.id;withClipping.layers.push_back(a);withClipping.layers.push_back(b);unchanged&=pixelEqual(expected,composite(withClipping));}
    check(unchanged,"adding hidden clipping pair preserves unrelated raster masks folder masks and all 24 blend pixels");
}
