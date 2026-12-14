#include "../src/project_write.h"
#include <future>
static void projectWriteTests(const fs::path& root){
    Document d;d.id=newID();d.width=8;d.height=6;d.layers={layer(8,6,solid(100,40,70))};d.active=0;d.revision=17;
    d.layers[0].mask=std::make_shared<GrayImage>(8,6,uint8_t(200));auto original=d.layers[0].image;
    auto released=std::make_shared<std::promise<void>>();auto gate=released->get_future().share();
    auto path=root/L"后台保存 🌈.comp";
    ProjectWrite work(d,path,[gate]{if(gate.wait_for(std::chrono::seconds(5))!=std::future_status::ready)throw std::runtime_error("Background test gate timeout.");});
    check(!work.done()&&work.revision==17&&work.destination==path,"project writer captures destination and exact revision without blocking caller");
    makeEditable(d.layers[0]);std::fill(d.layers[0].image->pixels.begin(),d.layers[0].image->pixels.end(),solid(200,20,30));d.layers[0].mask=std::make_shared<GrayImage>(*d.layers[0].mask);d.layers[0].mask->pixels[0]=17;d.layers[0].name=L"Changed after save";
    check(d.layers[0].image!=original,"editing a document with an active project snapshot detaches raster assets");
    released->set_value();work.finish();auto saved=loadProject(path);
    check(work.done()&&saved.layers[0].image->at(0,0).r==100&&saved.layers[0].name!=d.layers[0].name,"background package preserves captured pixels and metadata while source is edited");
    check(saved.layers[0].mask->pixels[0]==200&&d.layers[0].mask->pixels[0]==17,"background snapshot retains its own mask pixels");
    check(saved.id==d.id&&saved.layers[0].id==d.layers[0].id,"background write preserves project and layer identities");
    const auto savedManifest=path/L"manifest.json";
    const auto oldPreview=loadSavedProjectPreview(savedManifest);
    const auto oldOutput=flattenJPEG(composite(saved),{});
    auto similar=[](Pixel actual,Pixel expected){return actual.a==255&&std::abs(int(actual.r)-expected.r)<=4&&
        std::abs(int(actual.g)-expected.g)<=4&&std::abs(int(actual.b)-expected.b)<=4;};
    check(oldPreview&&oldPreview->width==8&&oldPreview->height==6&&similar(oldPreview->at(4,3),oldOutput.at(4,3)),
          "saved preview uses the captured mask and pixels over white without upscaling");
    d.layers[0].mask->pixels[0]=200; // Use a uniform test tile for the lossy JPEG comparison.
    d.revision=18;ProjectWrite second(d,path);second.finish();auto latest=loadProject(path);
    check(latest.layers[0].image->at(0,0).r==200&&latest.layers[0].name==d.layers[0].name,"subsequent background save writes latest committed state");
    bool backup=false;for(const auto& entry:fs::directory_iterator(root))if(entry.path().filename().wstring().find(L"后台保存 🌈.comp.backup-")==0){auto previous=loadProject(entry.path());backup=previous.layers[0].image->at(0,0).r==100;}
    check(backup,"background overwrite retains previous package as intact recovery copy");
    const auto latestPreview=loadSavedProjectPreview(savedManifest);
    check(latestPreview&&similar(latestPreview->at(5,4),flattenJPEG(composite(latest),{}).at(5,4))&&
          latestPreview->at(5,4).r>oldPreview->at(5,4).r+50,
          "overwrite regenerates saved preview from the new revision");
    ProjectWrite invalid(d,root/L"not-a-comp.png");rejects([&]{invalid.finish();},"background write reports invalid destination on its caller");check(invalid.done(),"failed background writer reaches completed state");
    auto corrupt=root/L"cannot-overwrite.comp";fs::create_directory(corrupt);{std::ofstream out(corrupt/L"manifest.json");out<<"invalid";}
    ProjectWrite refused(d,corrupt);rejects([&]{refused.finish();},"background write refuses unsupported or corrupt destination");
    {std::ifstream in(corrupt/L"manifest.json");std::string text;in>>text;check(text=="invalid","failed background save leaves existing user package bytes intact");}
    auto concurrent=root/L"independent.comp";Document other=d;other.id=newID();other.revision=99;ProjectWrite left(d,path),right(other,concurrent);left.finish();right.finish();
    check(loadProject(path).id==d.id&&loadProject(concurrent).id==other.id,"independent project workers write separate destinations without state contamination");
    bool staging=false;for(const auto& entry:fs::directory_iterator(root))staging=staging||entry.path().filename().wstring().find(L".saving-")!=std::wstring::npos;
    check(!staging,"project workers leave no staging package after success or failure");

    Document wide;wide.id=newID();wide.width=2049;wide.height=101;
    wide.layers={layer(1000,101,solid(230,70,40)),layer(1000,101,solid(10,0,0))};
    wide.layers[1].x=1000;
    wide.layers[1].visible=false;
    auto widePath=root/L"wide-preview.comp";
    saveProject(wide,widePath);
    auto preview=loadSavedProjectPreview(widePath/L"manifest.json");
    check(preview&&preview->width==1024&&preview->height==50&&similar(preview->at(240,25),solid(230,70,40))&&
          similar(preview->at(800,25),solid(255,255,255)),
          "wide project preview downsizes proportionally and omits hidden layers");
    const auto digest=projectDigest(widePath);
    const auto jpeg=widePath/L"QuickLook"/L"Preview.jpg";
    {std::ofstream damaged(jpeg,std::ios::binary|std::ios::trunc);damaged<<"not an image";}
    rejects([&]{loadSavedProjectPreview(widePath/L"manifest.json");},"damaged derived preview reports a read failure");
    check(loadProject(widePath).layers.size()==2&&projectDigest(widePath)==digest,
          "damaged preview cannot affect editable project loading or external change fingerprint");
    fs::remove(jpeg);
    check(!loadSavedProjectPreview(widePath/L"manifest.json"),"older projects or missing preview return no cached preview");
    saveProject(wide,widePath);
    check(fs::is_regular_file(jpeg),"resaving a project without a cached preview generates one");
    wide.width=8100;wide.height=1000;
    saveProject(wide,widePath);
    check(loadProject(widePath).width==8100&&!loadSavedProjectPreview(widePath/L"manifest.json"),
          "large project saves normally and replaces old preview without serving stale pixels");
}
