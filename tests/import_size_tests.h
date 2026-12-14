#pragma once
#include "../src/import_size.h"
static void importSizeTests(const fs::path& root){
    struct Case {int iw,ih,cw,ch;double width,height;};
    const Case cases[]={
        {2400,1200,640,480,640,320},{960,1600,640,480,288,480},
        {120,80,640,480,120,80},{640,480,640,480,640,480},
        {1280,480,640,480,640,240},{640,960,640,480,320,480},
        {1921,1081,641,479,641,1081.*641/1921},{1,1200,640,480,.4,480},
        {1200,1,640,480,640,640./1200},{1,1,1,1,1,1},
        {481,801,1280,800,481.*800/801,800},{333,222,1001,799,333,222}};
    for(const auto& c:cases){
        auto p=importedPlacement(c.iw,c.ih,c.cw,c.ch,ImportSize::FitCanvas);
        check(std::abs(p.width-c.width)<1e-9&&std::abs(p.height-c.height)<1e-9,"import fit handles landscape portrait one-axis oversize small and fractional extents");
        check(std::abs(p.width*c.ih-p.height*c.iw)<1e-6&&p.width<=c.iw&&p.height<=c.ih,"import fit preserves aspect ratio and never upscales");
        check(std::abs(p.x*2+p.width-c.cw)<1e-9&&std::abs(p.y*2+p.height-c.ch)<1e-9,"import placement centers in canvas coordinates including half pixels");
        auto original=importedPlacement(c.iw,c.ih,c.cw,c.ch,ImportSize::Original);
        check(original.width==c.iw&&original.height==c.ih&&original.x==(c.cw-c.iw)/2.&&original.y==(c.ch-c.ih)/2.,"original-size import keeps source extents even outside canvas");
    }
    for(auto mode:{ImportSize::FitCanvas,ImportSize::Original}){
        Document d;d.id=newID();d.width=160;d.height=100;Layer group;group.id=newID();group.name=L"Import group";group.isGroup=true;d.layers={group};d.active=0;
        auto image=std::make_shared<Image>(320,200);for(int y=0;y<200;++y)for(int x=0;x<320;++x)image->at(x,y)=solid(uint8_t(x),uint8_t(y),uint8_t(x+y));
        auto initial=d;History history;history.push(d);auto imported=importedImageLayer(image,L"原图",d.width,d.height,mode);auto id=imported.id;insertLayer(d,imported);
        check(d.width==160&&d.height==100&&d.layers.size()==2&&d.active==1&&d.layers[1].parentID==group.id,"both import modes preserve canvas and insert into active group");
        check(d.layers[1].image==image&&image->width==320&&image->height==200&&image->at(319,199).r==63,"fit changes transform only and retains original image identity and edge pixels");
        auto expected=composite(d);auto path=root/(mode==ImportSize::FitCanvas?L"import-fit.comp":L"import-original.comp");saveProject(d,path);auto read=loadProject(path);auto actual=composite(read);
        check(read.layers[1].id==id&&read.layers[1].parentID==group.id&&samePlacement(read.layers[1],imported)&&read.layers[1].image->width==320&&read.layers[1].image->height==200,"project reopen retains import placement hierarchy IDs and full-resolution source");
        check(expected.pixels.size()==actual.pixels.size()&&!memcmp(expected.pixels.data(),actual.pixels.data(),actual.pixels.size()*4),"import composite roundtrip is byte exact");
        check(!memcmp(image->pixels.data(),read.layers[1].image->pixels.data(),image->pixels.size()*4),"project retains every source pixel beyond the visible canvas");
        saveProject(read,path);auto overwritten=loadProject(path);check(samePlacement(overwritten.layers[1],imported)&&overwritten.layers[1].image->width==320,"import project overwrite keeps full source and transform");
        check(history.undo(d)&&d.layers.size()==initial.layers.size()&&d.width==160&&d.height==100,"one undo removes only imported layer");
        check(history.redo(d)&&d.layers[1].image==image&&samePlacement(d.layers[1],imported),"redo restores import with unchanged original pixels");
    }
    {auto image=std::make_shared<Image>(320,200);auto placed=importedImageLayer(image,L"Drop",160,100,ImportSize::FitCanvas,std::make_pair(37.75,62.25));check(placed.x==std::floor(37.75-placed.width/2)&&placed.y==std::floor(62.25-placed.height/2)&&placed.image==image,"dropped fitted image follows source floor centering and retains full pixels");auto original=importedImageLayer(image,L"Drop",160,100,ImportSize::Original,std::make_pair(37.75,62.25));check(original.width==320&&original.height==200&&original.x==-123&&original.y==-38,"dropped original image stays full sized at the requested canvas position");rejects([&]{importedImageLayer(image,L"Bad",160,100,ImportSize::Original,std::make_pair(std::numeric_limits<double>::infinity(),0.));},"nonfinite image drop positions are rejected");}
    auto preference=root/L"导入尺寸.settings";
    check(loadImportSize(preference)==ImportSize::FitCanvas,"missing import preference defaults to fit canvas");
    for(auto mode:{ImportSize::Original,ImportSize::FitCanvas})check(saveImportSize(preference,mode)&&loadImportSize(preference)==mode,"import size preference atomically persists either mode");
    for(const auto& invalid:{std::string(""),std::string("original trailing"),std::string("fit invalid"),std::string("99"),std::string(33,'x')}){
        std::ofstream out(preference);out<<invalid;out.close();check(loadImportSize(preference)==ImportSize::FitCanvas,"malformed import preference safely falls back to fit canvas");
    }
    check(saveImportSize(preference,ImportSize::Original)&&!saveImportSize(preference,ImportSize(99))&&loadImportSize(preference)==ImportSize::Original,"invalid preference write cannot replace valid saved choice");
    auto directory=root/L"import-setting-directory";fs::create_directory(directory);check(!saveImportSize(directory,ImportSize::FitCanvas)&&fs::is_directory(directory),"failed preference write preserves destination directory");
    rejects([&]{importedPlacement(0,10,100,100,ImportSize::FitCanvas);},"reject invalid image dimensions");
    rejects([&]{importedPlacement(10,10,100,0,ImportSize::FitCanvas);},"reject invalid canvas dimensions");
    rejects([&]{importedPlacement(10,10,100,100,ImportSize(99));},"reject invalid import size mode");
    rejects([&]{importedImageLayer({},L"Bad",100,100,ImportSize::FitCanvas);},"reject missing import source");
}
