#pragma once
#include "../src/new_canvas.h"
static void newCanvasTests(const fs::path& root){
    NewCanvasDraft draft;auto defaults=draft.options();check(defaults&&defaults->width==1920&&defaults->height==1080&&defaults->resolution==72&&defaults->background==NewCanvasBackground::Transparent,"new canvas uses author screen defaults independent of previous print unit");
    check(canvasPresets().size()==10&&draft.preset()==3,"ten Windows adapted presets retain the default Full HD screen preset");
    const std::pair<int,int> windowsSizes[]={{1280,720},{1366,768},{1600,900},{1920,1080},{2560,1440},{3840,2160}};
    for(size_t i=0;i<6;++i){const auto& preset=canvasPresets()[i];check(preset.width==windowsSizes[i].first&&preset.height==windowsSizes[i].second&&preset.group==0,"Windows display preset has expected independently specified resolution and group");}
    for(const auto& preset:canvasPresets()){draft.setPixels(preset.width,preset.height);auto o=draft.options();check(o&&o->width==preset.width&&o->height==preset.height,"new canvas preset fills exact source pixel dimensions");}
    for(auto unit:{NewCanvasUnit::Pixels,NewCanvasUnit::Inches,NewCanvasUnit::Centimeters,NewCanvasUnit::Millimeters}){
        const wchar_t* input=unit==NewCanvasUnit::Pixels?L"300":unit==NewCanvasUnit::Inches?L"1":unit==NewCanvasUnit::Centimeters?L"2.54":L"25.4";
        check(newCanvasPixels(input,unit,300)==300,"four canvas units convert to independently known 300px size");
    }
    check(newCanvasPixels(L" 2,54 \t",NewCanvasUnit::Centimeters,300)==300,"new canvas accepts decimal comma and surrounding whitespace");
    check(newCanvasPixels(L"8.5",NewCanvasUnit::Inches,300)==2550&&newCanvasPixels(L"11",NewCanvasUnit::Inches,300)==3300,"author US Letter example converts independently to 2550 by 3300 pixels");
    check(newCanvasPixels(L"210",NewCanvasUnit::Millimeters,300)==2480&&newCanvasText(2480,NewCanvasUnit::Millimeters,300)==L"209.97","author A4 example retains millimeter rounding and two decimal display");
    check(newCanvasText(1920,NewCanvasUnit::Inches,72)==L"26.67"&&newCanvasText(2550,NewCanvasUnit::Inches,300)==L"8.5","author inch examples preserve screen and print formatting");
    check(newCanvasPixels(L"1.5",NewCanvasUnit::Pixels,72)==std::nullopt&&newCanvasPixels(L"1.5",NewCanvasUnit::Inches,72)==108,"pixel dimensions reject fractions while print dimensions round to whole pixels");
    for(auto bad:{L"",L" ",L"0",L"-1",L"NaN",L"inf",L"1px",L"1 2",L"1,2,3",L"9999999999999999999999999999999999999999999999999",L"30001"})check(!newCanvasPixels(bad,NewCanvasUnit::Pixels,72),"invalid canvas text cannot enable Create or overflow dimensions");
    check(newCanvasPixels(L"30000",NewCanvasUnit::Pixels,72)==30000&&!newCanvasPixels(L"1",NewCanvasUnit::Inches,0)&&!newCanvasPixels(L"1",NewCanvasUnit::Inches,NAN),"canvas dimension and DPI bounds protect conversion");
    draft={};draft.setPixels(720,360);draft.switchUnit(NewCanvasUnit::Inches);check(draft.width==L"10"&&draft.height==L"5","switching units preserves a known physical canvas");draft.resolution=300;auto print=draft.options();check(print&&print->width==3000&&print->height==1500,"changing DPI in print units changes pixel dimensions");draft.switchUnit(NewCanvasUnit::Pixels);draft.resolution=72;check(draft.options()->width==3000&&draft.options()->height==1500,"changing DPI in pixels only stores resolution");
    draft.width=L"16384";draft.height=L"16384";check(!draft.options(),"combined canvas budget rejects dimensions that individually fit");
    draft={};draft.width=L"not a number";draft.switchUnit(NewCanvasUnit::Millimeters);check(draft.width==L"not a number"&&!draft.options(),"unit switch never silently replaces invalid typed dimensions");
    check(newCanvasText(300,NewCanvasUnit::Centimeters,300)==L"2.54"&&newCanvasText(300,NewCanvasUnit::Millimeters,300)==L"25.4","print unit text uses source two-decimal ungrouped representation");
    for(auto background:{NewCanvasBackground::Transparent,NewCanvasBackground::White,NewCanvasBackground::Black}){
        NewCanvasOptions o{7,5,300,background};auto doc=newCanvasDocument(o);check(doc.layers.size()==1&&doc.active==0&&doc.width==7&&doc.height==5&&doc.resolution==300,"new document creates active editable layer and stores DPI");
        auto image=composite(doc);bool pixels=true;for(auto p:image.pixels){auto expected=background==NewCanvasBackground::Transparent?Pixel{}:background==NewCanvasBackground::White?solid(255,255,255):solid(0,0,0);pixels&=!std::memcmp(&p,&expected,4);}check(pixels,"transparent white black new canvas backgrounds match exact composite pixels");
        auto path=root/(L"new-canvas-"+std::to_wstring(int(background))+L".comp");saveProject(doc,path);auto reloaded=loadProject(path);check(reloaded.width==7&&reloaded.height==5&&reloaded.resolution==300&&reloaded.layers.size()==1&&clipboardEqual(composite(reloaded),image),"new backgrounds DPI and blank layer survive project save and reopen");
    }
    std::atomic<bool> canceled{true};bool refused=false;try{newCanvasDocument({30,20,72,NewCanvasBackground::White},&canceled);}catch(...){refused=true;}check(refused,"canceled background creation cannot return partial document");
    NewCanvasOptions invalid{16384,16384,72,NewCanvasBackground::White};refused=false;try{newCanvasDocument(invalid);}catch(...){refused=true;}check(refused,"oversized new canvas rejected before image allocation");
    auto markers=decodefixture::markers();
    for(unsigned orientation=1;orientation<=8;++orientation){auto bytes=decodefixture::encoded(markers,GUID_ContainerFormatTiff,orientation);auto size=imageByteDimensions(bytes.data(),bytes.size());check(size&&size->first==(orientation>=5?2:3)&&size->second==(orientation>=5?3:2),"clipboard metadata dimensions honor all EXIF orientations without raster decoding");}
    MemoryClipboard clipboard;Image image(17,13);ClipboardPacket p;p.png=encodePNG(image);clipboard.write(p);auto sequence=clipboard.sequence();check(clipboard.dimensions()==std::make_optional(std::make_pair(17,13))&&clipboard.sequence()==sequence,"canvas suggestion reads PNG dimensions without changing clipboard ownership");
    for(bool v5:{false,true}){p={};if(v5)p.dibV5=clipboardDIBV5(image);else p.dib=clipboardDIB(image);clipboard.write(p);check(clipboard.dimensions()==std::make_optional(std::make_pair(17,13)),"canvas suggestion accepts both Windows DIB headers");}
    p.png={0,1,2};clipboard.write(p);check(clipboard.dimensions()==std::make_optional(std::make_pair(17,13)),"unreadable preferred PNG falls back to valid Windows bitmap size");
    p={};p.dib={0,1,2};clipboard.write(p);check(!clipboard.dimensions(),"invalid bitmap suggestion safely falls back to default canvas");
}
