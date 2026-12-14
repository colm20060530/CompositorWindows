#pragma once
#include "../src/guide_ops.h"
static void guidesTests(const fs::path& root){
    Document d;d.id=newID();d.width=64;d.height=32;d.active=0;d.layers={layer(16,8,solid(70,120,230))};auto pixels=composite(d);
    CanvasGuide v{newID(),GuideAxis::Vertical,10},h{newID(),GuideAxis::Horizontal,8.75};GuideEdit create(d,v,true);
    check(d.guides.empty()&&create.preview()==std::vector<CanvasGuide>{v}&&create.before.layers[0].image==d.layers[0].image,"new guide preview leaves document and source pixels unchanged");
    check(!create.finished(true),"release new guide over ruler cancels without history");auto added=*create.finished(false);History history;history.push(d);d=added;
    check(d.guides==std::vector<CanvasGuide>{v}&&history.undo(d)&&d.guides.empty()&&history.redo(d)&&d.guides.size()==1,"guide creation supports one undo and redo");
    GuideEdit move(d,v,false);move.guide.position=18.25;check(d.guides[0].position==10&&move.preview()[0].position==18.25,"guide movement is a draft with stable UUID");
    auto moved=*move.finished(false);check(moved.guides[0].id==v.id&&moved.guides[0].position==18.25,"guide release preserves fractional document position");
    check(!GuideEdit(d,v,false).finished(false),"clicking existing guide adds no edit");check(GuideEdit(d,v,false).finished(true)->guides.empty(),"existing guide released on ruler is deleted");
    d.guides={v,h};auto before=d;CanvasSizeOptions canvas{74,38,4};resizeCanvas(d,canvas);check(d.guides[0].position==15&&d.guides[1].position==11.75,"canvas resize translates guides with anchored content");
    d=before;canvas={60,30};canvas.contentOffset=CanvasOffset{-4,-2};resizeCanvas(d,canvas);check(d.guides[0].position==6&&d.guides[1].position==6.75,"crop and trim content offset translate both guide axes");
    d=before;rotateCanvas(d,true);check(d.width==32&&d.guides[0].axis==GuideAxis::Horizontal&&d.guides[0].position==10&&d.guides[1].axis==GuideAxis::Vertical&&d.guides[1].position==23.25,"quarter turn changes guide axes and reflects the appropriate position");rotateCanvas(d,false);check(d.guides==before.guides,"opposite quarter turn restores guide identities and positions");
    d=before;flipCanvas(d,true);check(d.guides[0].position==54&&d.guides[1].position==8.75,"horizontal canvas flip mirrors only vertical guides");flipCanvas(d,true);check(d.guides==before.guides,"two canvas flips restore guide coordinates");
    d=before;flipCanvas(d,false);check(d.guides[0].position==10&&d.guides[1].position==23.25,"vertical flip mirrors only horizontal guides");
    d=before;resizeImage(d,{96,64,72,ResizeSampling::Nearest});check(d.guides[0].position==15&&d.guides[1].position==17.5,"nonuniform image resize scales guide positions by their axes");
    d=before;resizeImage(d,{64,32,144,ResizeSampling::Nearest});check(d.guides==before.guides,"print resolution change keeps pixel guide positions");
    d=before;auto withGuides=composite(d);check(std::memcmp(withGuides.pixels.data(),pixels.pixels.data(),pixels.pixels.size()*sizeof(Pixel))==0,"user guides are absent from flattened pixels");
    auto hit=hitCanvasGuide({v,h},{12,10},5);check(hit&&*hit==1,"guide hit testing chooses closest axis in document tolerance");
    hit=hitCanvasGuide({v,h},{10,8.75},5);check(hit&&*hit==0,"guide crossing equal distance keeps first reference");
    check(!hitCanvasGuide({v},{16,0},5),"guide outside fixed screen-distance equivalent is not hit");
    SnapPreferences preference{true,false,false,true};auto targets=transformSnapTargets(d,{0},preference);check(targets.xs==std::vector<double>{10}&&targets.ys==std::vector<double>{8.75},"visible guide coordinates are appended to transform snap targets");
    check(transformSnapTargets(d,{0},preference,false).xs.empty(),"hidden guides do not attract transforms");preference.guides=false;check(transformSnapTargets(d,{0},preference).xs.empty(),"guide target switch independently disables attraction");preference.guides=true;
    check(snappedGuidePosition(d,12,GuideAxis::Vertical,"",preference,true,5)==10,"new guide snaps to another guide on same axis");check(snappedGuidePosition(d,12,GuideAxis::Vertical,v.id,preference,true,5)==12,"moving guide excludes its own original position");
    check(snappedGuidePosition(d,12,GuideAxis::Vertical,"",preference,false,5)==12,"hidden guide does not attract new guide");preference.bounds=true;check(snappedGuidePosition(d,31,GuideAxis::Vertical,"",preference,true,5)==32,"guide can align to canvas center");
    preference={true,true,false,false};check(snappedGuidePosition(d,17,GuideAxis::Vertical,"",preference,true,5)==16,"guide can align to visible image edge");preference.enabled=false;check(snappedGuidePosition(d,17,GuideAxis::Vertical,"",preference,true,5)==17,"master snapping off leaves guide position exact");
    check(rulerMajorStep(1)==100&&rulerMajorStep(.5)==200&&rulerMajorStep(2)==50&&rulerMajorStep(32)==5,"ruler nice steps scale to readable screen tick spacing");
    auto bad=v;bad.position=std::numeric_limits<double>::quiet_NaN();rejects([&]{validateGuides({bad});},"reject nonfinite guide position");bad.position=1000001;rejects([&]{validateGuides({bad});},"reject guide beyond source coordinate bound");bad=v;bad.axis=GuideAxis(3);rejects([&]{validateGuides({bad});},"reject unsupported guide axis");bad=v;bad.id="invalid";rejects([&]{validateGuides({bad});},"reject malformed guide UUID");
    bad=v;for(char& c:bad.id)if(c>='A'&&c<='F')c=char(c-'A'+'a');rejects([&]{validateGuides({v,bad});},"reject case-insensitive repeated guide UUID");
    auto full=before;full.guides.clear();for(int i=0;i<1000;++i)full.guides.push_back({newID(),GuideAxis::Vertical,double(i)});validate(full);rejects([&]{GuideEdit excess(full,{newID(),GuideAxis::Vertical,10},true);},"reject guide creation at source capacity without partial mutation");check(full.guides.size()==1000,"guide capacity refusal preserves prior document");
    d=before;auto package=root/L"guide-roundtrip.comp";saveProject(d,package);auto loaded=loadProject(package);check(loaded.guides==d.guides,"guide UUID axis and fractional position survive project save reopen");
    nlohmann::json original;{std::ifstream in(package/L"manifest.json");in>>original;}check(original["version"]==8&&original["guides"][0]["axis"]=="vertical","guides promote manifest to source version eight");
    auto write=[&](const nlohmann::json& value){std::ofstream out(package/L"manifest.json");out<<value.dump(2);};auto malformed=original;malformed["version"]=7;write(malformed);rejects([&]{loadProject(package);},"reject nonempty guides in pre-eight project");
    malformed=original;malformed["guides"]=nlohmann::json::object();write(malformed);rejects([&]{loadProject(package);},"reject non-array guide data");
    malformed=original;malformed["guides"][0]["axis"]="diagonal";write(malformed);rejects([&]{loadProject(package);},"reject unknown persisted guide direction");
    malformed=original;malformed["guides"][1]["id"]=v.id;write(malformed);rejects([&]{loadProject(package);},"reject duplicate persisted guide identity");
    malformed=original;malformed["guides"][0]["position"]=1000001;write(malformed);rejects([&]{loadProject(package);},"reject invalid persisted guide coordinate");
    malformed=original;malformed["guides"][0]["color"]="unsupported";write(malformed);rejects([&]{saveProject(d,package);},"refuse overwriting unsupported guide fields without discarding data");
    write(original);check(loadProject(package).guides==d.guides,"refused overwrite preserves recoverable guide data");
    check(shortcutDefinitions().size()==178&&shortcutCommand({'R',1},{})==ShowRulers&&shortcutCommand({VK_OEM_1,1},{})==ShowGuides&&shortcutCommand({VK_OEM_1,3},{})==LockGuides&&shortcutProblem({}).empty(),"five new guide actions keep source modifier mappings without shortcut conflicts");
}
