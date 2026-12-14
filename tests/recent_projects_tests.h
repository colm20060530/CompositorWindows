#include "../src/recent_projects.h"
static void recentProjectsTests(const fs::path& root){
    auto base=root/L"recent-tests";fs::create_directories(base);auto a=base/L"中文 & 🎨.comp",b=base/L"other"/L"中文 & 🎨.comp";
    auto make=[](const fs::path& p){fs::create_directories(p);std::ofstream(p/L"manifest.json")<<"{}";};make(a);make(b);
    RecentProjects r;check(r.note(a)&&r.note(b)&&r.paths.size()==2&&RecentProjects::same(r.paths[0],b),"recent successful projects are newest first with Unicode paths");
    check(r.note(a/L"manifest.json")&&r.paths.size()==2&&RecentProjects::same(r.paths[0],a),"manifest and project folder are a single recent record and reopen promotes it");
    auto upper=a.wstring();for(auto& c:upper)c=wchar_t(towupper(c));check(r.note(upper)&&r.paths.size()==2,"Windows recent paths deduplicate case variants");
    auto labels=r.visible();check(recentProjectLabel(labels[0],labels).find(L"&&")!=std::wstring::npos&&recentProjectLabel(labels[0],labels)!=recentProjectLabel(labels[1],labels),"same-name recent entries disambiguate parents and escape native menu ampersands");
    auto file=base/L"preferences.json";check(r.save(file),"recent project preferences save atomically");RecentProjects loaded;check(loaded.load(file)&&loaded.paths==r.paths,"recent UTF-8 paths reload in exact order");
    fs::remove(a/L"manifest.json");check(r.visible().size()==1&&r.paths.size()==2,"missing project is filtered without erasing persistent history");make(a);check(r.visible().size()==2,"restored project reappears without another save or open");
    auto previous=r.paths;auto image=base/L"image.png";std::ofstream(image)<<"not an actual image";check(!r.note(image)&&!r.note(base/L"missing")&&r.paths==previous,"images and absent packages do not pollute recent projects");
    for(int i=0;i<24;++i){auto p=base/(L"bounded-"+std::to_wstring(i)+L".comp");make(p);r.note(p);}check(r.paths.size()==20&&r.paths.front().stem()==L"bounded-23"&&r.paths.back().stem()==L"bounded-4","portable recent storage keeps latest twenty projects");
    auto saved=r.paths;auto invalid=[&](const nlohmann::json& j){std::ofstream(file,std::ios::binary)<<j.dump();return !r.load(file)&&r.paths==saved;};
    check(invalid({{"version",2},{"projects",nlohmann::json::array()}}),"unknown recent settings version leaves live records intact");
    check(invalid({{"version",1},{"projects",{"relative.comp"}}}),"relative recent paths cannot depend on current working directory");
    check(invalid({{"version",1},{"projects",{utf8(std::wstring(L"D:\\a\0b",6))}}}),"recent paths reject embedded NUL");
    check(invalid({{"version",1},{"projects",{1}}}),"non-string recent records reject the entire candidate list");
    check(invalid({{"version",1},{"projects",nlohmann::json::array()},{"extra",true}}),"unexpected recent settings fields are not silently discarded");
    {std::ofstream out(file);out<<"{";}check(!r.load(file)&&r.paths==saved,"corrupt JSON preserves all current recent records");
    fs::remove(file);check(r.load(file)&&r.paths==saved,"missing preferences are accepted without changing current records");
    check(!r.save(base/L"absent"/L"settings.json")&&r.paths==saved,"unwritable recent settings do not mutate history or create directories");
    r.paths.clear();check(r.save(file)&&loaded.load(file)&&loaded.paths.empty()&&fs::exists(b/L"manifest.json"),"clear persists an empty list without deleting project files");
    bool leaked=false;for(const auto& entry:fs::directory_iterator(base))if(entry.path().filename().wstring().find(L".tmp-")!=std::wstring::npos)leaked=true;check(!leaked,"recent settings leave no atomic-write temporary files");
}
