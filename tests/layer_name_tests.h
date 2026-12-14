#include "../src/layer_name_ops.h"
static void layerNameTests(const fs::path& root){
    Document d;d.id=newID();d.width=8;d.height=8;d.active=0;d.layers={layer(8,8,solid(20,60,120))};auto id=d.layers[0].id;auto image=d.layers[0].image;auto before=composite(d);
    for(auto blank:{L"",L" \t\r\n",L"\u3000\u00a0\u202f",L"\u2000\u200a\u2028\u2029\u205f"})check(!renameLayerName(d,id,blank),"source blank and Unicode whitespace-only layer names are rejected");
    check(renameLayerName(d,id,L"\u3000  中文 🎨 & name \t\r\n")&&d.layers[0].name==L"中文 🎨 & name","rename trims source Unicode whitespace while preserving Chinese emoji and ampersands");
    check(!renameLayerName(d,id,L" 中文 🎨 & name ")&&!renameLayerName(d,"missing",L"Other"),"same trimmed name and stale layer ID create no change");
    check(!renameLayerName(d,id,std::wstring(L"a\0b",3))&&d.layers[0].name==L"中文 🎨 & name","embedded NUL cannot truncate a layer name during later native display");
    auto after=composite(d);check(d.layers[0].image==image&&memcmp(after.pixels.data(),before.pixels.data(),before.pixels.size()*sizeof(Pixel))==0,"rename preserves source image identity and exported pixels");
    d.layers[0].isGroup=true;d.layers[0].image.reset();check(renameLayerName(d,id,L" Folder ")&&d.layers[0].name==L"Folder","folders use the same source rename operation");
    d.layers[0].isGroup=false;d.layers[0].image=image;renameLayerName(d,id,L"持久名称 🎨");auto package=root/L"renamed.comp";saveProject(d,package);check(loadProject(package).layers[0].name==d.layers[0].name,"UTF-16 native layer name round trips the project UTF-8 manifest");
    check(shortcutDefinitions().size()==178&&shortcutDefinition(RenameLayer)&&!shortcutDefinition(RenameLayer)->original.key&&shortcutProblem({}).empty(),"rename is configurable with no invented default shortcut or existing conflicts");
}
