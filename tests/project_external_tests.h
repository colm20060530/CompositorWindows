#include "../src/project_watch.h"
static void projectExternalTests(const fs::path& root){
    auto dir=root/L"external-checks";fs::create_directory(dir);auto path=dir/L"Watched.comp";fs::create_directory(path);{std::ofstream out(path/L"manifest.json",std::ios::binary);out<<"abc";}
    auto digest=projectDigest(path);std::string hex;for(auto byte:digest.value){const char* digits="0123456789abcdef";hex+=digits[byte>>4];hex+=digits[byte&15];}
    check(hex=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad","project fingerprint uses real SHA256 and tolerates missing images directory");
    fs::last_write_time(path/L"manifest.json",fs::file_time_type::clock::now()+std::chrono::hours(1));check(projectDigest(path)==digest,"metadata-only project touch retains content fingerprint");
    {std::ofstream out(path/L"manifest.json",std::ios::binary);out<<"abc";}check(projectDigest(path)==digest,"identical manifest rewrite does not change fingerprint");
    fs::create_directory(path/L"images");{std::ofstream out(path/L"images/a.png",std::ios::binary);out<<"123";}auto asset=projectDigest(path);check(asset!=digest,"adding an asset changes fingerprint even when manifest is unchanged");
    {std::ofstream out(path/L"images/a.png",std::ios::binary);out<<"456";}check(projectDigest(path)==asset,"upstream fast fingerprint explicitly does not read equal-sized asset contents");
    {std::ofstream out(path/L"images/a.png",std::ios::binary);out<<"4567";}check(projectDigest(path)!=asset,"asset byte-count changes are detected without decoding images");
    auto sized=projectDigest(path);fs::rename(path/L"images/a.png",path/L"images/b.png");check(projectDigest(path)!=sized,"asset names participate in project fingerprint");
    auto beforeFolder=projectDigest(path);fs::create_directory(path/L"images/not-an-asset");check(projectDigest(path)==beforeFolder,"project fingerprint ignores directories among assets");
    ProjectWatch watcher(path);check(watcher.available(),"native parent directory notification is armed");
    auto event=[&]{for(int i=0;i<100;++i){if(watcher.takeEvent())return true;Sleep(10);}return false;};
    {std::ofstream out(path/L"manifest.json",std::ios::binary);out<<"def";}check(event(),"native watcher detects in-place manifest edits");
    auto moved=dir/L"Moved.comp";fs::rename(path,moved);check(event(),"native watcher detects package directory rename");fs::rename(moved,path);check(event(),"native watcher survives package restoration by path");
    Document d;d.id=newID();d.width=8;d.height=6;d.layers={layer(8,6,solid(60,90,120))};d.active=0;auto valid=dir/L"Valid.comp";
    ProjectDigest written;saveProject(d,valid,&written);check(written==projectDigest(valid),"atomic save supplies fingerprint of its own staged bytes");
    auto loaded=readProjectDisk(valid);check(loaded.document&&loaded.document->id==d.id&&loaded.digest==written,"disk observation loads validated document with stable content fingerprint");
    auto same=readProjectDisk(valid,written);check(!same.document&&same.digest==written,"unchanged observed project avoids image decode and reload");
    std::atomic<bool> canceled{true};rejects([&]{readProjectDisk(valid,{},&canceled);},"canceled disk observation does not read or install a project");
    ProjectDiskRead background(valid,{},41,7);auto result=background.finish();check(background.done()&&result.document&&background.epoch==41&&background.event==7,"background disk read keeps owner generation and event identity");
    d.layers[0].name=L"Changed outside";saveProject(d,valid);auto changed=readProjectDisk(valid,written);check(changed.document&&changed.digest!=written&&changed.document->layers[0].name==d.layers[0].name,"atomic external replacement is observed as changed document");
    auto good=valid/L"manifest.json";{std::ofstream out(good);out<<"{";}rejects([&]{readProjectDisk(valid,written);},"half-written project is rejected before returning installable snapshot");
    check(written!=projectDigest(valid),"corrupt manifest still differs without being installed");
}
