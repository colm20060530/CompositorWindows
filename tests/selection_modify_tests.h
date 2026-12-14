#pragma once
#include "../src/selection_modify.h"
#include "../src/selection_edits.h"
#include "../src/selection_copy_ops.h"
static void selectionModifyTests(const fs::path& root){
    auto rect=[](int l,int t,int r,int b){return marqueeSelection({l,t,r,b},MarqueeShape::Rectangle,true,128,96);};
    auto hard=rect(40,20,88,76),soft=featherPixelSelection(hard,12,128,96);
    check(soft->mask==hard->mask&&soft->feather==12&&!samePixelSelection(hard,soft),"feather keeps immutable original geometry and is a distinct history state");
    check(soft->coverage(39,48)>.4&&soft->coverage(40,48)<.6&&soft->coverage(25,48)>0&&soft->coverage(64,48)>.99,"feather fades inside and outside rather than shrinking the selection");
    // Independent separable Gaussian oracle, including canvas clamping.
    auto reference=[](int p,int lo,int hi,int side,double sigma){int radius=int(std::ceil(4*sigma));double sum=0,norm=0;for(int k=-radius;k<=radius;++k){double weight=std::exp(-k*k/(2*sigma*sigma));norm+=weight;int at=std::clamp(p+k,0,side-1);if(at>=lo&&at<hi)sum+=weight;}return sum/norm;};
    for(int amount:{1,6,12,80,250}){auto s=featherPixelSelection(hard,amount,128,96);double worst=0;for(int y=0;y<96;y+=3)for(int x=0;x<128;x+=3){double expected=reference(x,40,88,128,amount/2.)*reference(y,20,76,96,amount/2.);worst=std::max(worst,std::abs(s->coverage(x,y)-expected));}check(worst<.00003,"Gaussian direct and FFT paths match independent oracle within 2/65535");}
    auto repeated=featherPixelSelection(soft,16,128,96),once=featherPixelSelection(hard,20,128,96);
    check(repeated->feather==20&&samePixelSelection(repeated,once)&&repeated->softMask->bits(40,48)==once->softMask->bits(40,48),"repeated feather uses quadrature on original geometry, never reblurs rounded coverage");
    check(featherPixelSelection(repeated,250,128,96)->feather==250,"repeated feather saturates at 250");
    auto full=featherPixelSelection(rect(0,0,128,96),30,128,96);check(full->coverage(0,0)==1&&full->coverage(127,95)==1,"Gaussian clamps canvas extent so all-selected canvas remains opaque");
    auto shifted=movedPixelSelection(full,24,0);check(shifted->coverage(23,40)>.45&&shifted->coverage(24,40)<.55&&shifted->feather==30,"moving full-canvas feather rebuilds the newly exposed soft boundary");
    auto inverse=inversePixelSelection(soft,128,96);check(inverse->feather==12&&std::abs(inverse->coverage(39,48)+soft->coverage(39,48)-1)<.00003,"inverse preserves feather and complementary coverage");
    check(!inversePixelSelection(full,128,96),"inverse of feathered all-selection remains nil");
    check(combinePixelSelection(soft,rect(1,1,3,3),PixelSelectionMode::Add)->feather==0,"new boolean selection resets feather as upstream applySelection does");
    auto expanded=resizePixelSelection(hard,8,128,96),contracted=resizePixelSelection(hard,-8,128,96);
    bool roundMatches=true;for(int y=10;y<86;++y)for(int x=30;x<98;++x)for(int sy=0;sy<4;++sy)for(int sx=0;sx<4;++sx){double xx=x+(sx+.5)/4,yy=y+(sy+.5)/4;double dx=std::max({40.-xx,0.,xx-88.}),dy=std::max({20.-yy,0.,yy-76.});double distance=std::hypot(dx,dy);if(std::abs(distance-8)>.05)roundMatches&=expanded->contains(xx,yy)==(distance<8);}
    check(roundMatches&&expanded->coverage(32,12)==0&&expanded->contains(33,48),"D2D round band matches analytic rounded rectangle at quarter-pixel samples");
    check(samePixelSelection(contracted,rect(48,28,80,68)),"contract rectangle removes the requested radius on every side");
    auto empty=resizePixelSelection(hard,-500,128,96);check(empty&&empty->empty(),"over-contract leaves explicit empty selection rather than nil");
    auto contractFull=resizePixelSelection(rect(0,0,128,96),-5,128,96);check(!contractFull->contains(0,40)&&contractFull->contains(5,40)&&!contractFull->contains(127,40),"contract includes canvas edges");
    auto expandFull=resizePixelSelection(rect(0,0,128,96),500,128,96);check(samePixelSelection(expandFull,rect(0,0,128,96)),"maximum expand clips to canvas");
    auto ring=combinePixelSelection(rect(10,10,110,86),rect(40,30,80,66),PixelSelectionMode::Subtract);auto ering=resizePixelSelection(ring,5,128,96),cring=resizePixelSelection(ring,-5,128,96);
    check(ering->contains(43,48)&&!ering->contains(50,48)&&!cring->contains(37,48)&&cring->contains(33,48),"expand shrinks holes and contract enlarges holes with correct winding");
    auto grownSoft=resizePixelSelection(soft,5,128,96);check(grownSoft->feather==12&&grownSoft->coverage(34,48)>.4&&grownSoft->coverage(35,48)<.6,"resize preserves feather and regenerates scalar coverage for its new outline");
    auto outside=movedPixelSelection(hard,-60,0);auto outsideContract=resizePixelSelection(outside,-2,128,96);check(outsideContract->contains(-15,40),"contract preserves off-canvas geometry like source path subtraction");
    auto tinyMask=std::make_shared<SelectionMask>();auto tile=std::make_shared<std::array<uint16_t,4096>>();(*tile)[30*64+30]=1;storeSelectionTile(*tinyMask,0,0,tile);auto tiny=std::make_shared<PixelSelection>();tiny->mask=tinyMask;
    check(!resizePixelSelection(tiny,1,128,96)->empty(),"subpixel island survives geometric reconstruction without 50 percent threshold loss");
    Document d;d.id=newID();d.width=128;d.height=96;d.active=0;d.layers={layer(128,96,{})};d.pixelSelection=soft;auto before=d.layers[0].image;
    check(editSelectedPixels(d,false,SelectionPixelEdit::Fill,solid(220,60,20))&&d.layers[0].image->at(39,48).a>100&&d.layers[0].image->at(39,48).a<140&&before->at(39,48).a==0,"fill uses actual soft alpha and detaches undo image");
    d.layers={layer(128,96,solid(80,120,160))};editSelectedPixels(d,false,SelectionPixelEdit::Clear,{});check(d.layers[0].image->at(39,48).a>115&&d.layers[0].image->at(39,48).a<150,"clear partially erases the feathered boundary");
    d.layers={layer(128,96,solid(80,120,160))};editSelectedPixels(d,false,SelectionPixelEdit::Invert,{});check(d.layers[0].image->at(39,48).r>110&&d.layers[0].image->at(39,48).r<140,"invert interpolates original and adjusted pixels through soft coverage");
    d.layers={layer(128,96,{})};StrokeCoverage brush(d.layers[0],1);brush.selection=soft;brush.canvasWidth=128;brush.canvasHeight=96;stroke(d.layers[0],20,48,100,48,20,solid(255,0,0),false,&brush);check(std::abs(d.layers[0].image->at(39,48).a-std::lround(255*soft->coverage(39,48)))<=1,"brush consumes soft coverage outside the hard outline");
    d.layers={layer(128,96,solid(255,0,0))};addSelectionMask(d,true);check(d.layers[0].mask->at(39,48)>100&&d.layers[0].mask->at(39,48)<140&&!d.pixelSelection,"mask from selection retains feather and consumes selection");
    d.layers={layer(128,96,solid(255,0,0))};d.pixelSelection=soft;layerViaSelectionCopy(d,false,L"Soft copy");check(d.layers.back().x<40&&d.layers.back().image->at(39-int(d.layers.back().x),48-int(d.layers.back().y)).a>100,"selection copy includes the soft fringe beyond hard bounds");
    auto path=root/L"soft-copy.comp";saveProject(d,path);auto loaded=loadProject(path);check(std::memcmp(loaded.layers.back().image->pixels.data(),d.layers.back().image->pixels.data(),d.layers.back().image->pixels.size()*sizeof(Pixel))==0,"soft copy pixels survive project save and reopen");
    History history;d.pixelSelection=hard;history.push(d);d.pixelSelection=soft;history.push(d);d.pixelSelection=grownSoft;history.undo(d);check(d.pixelSelection==soft&&d.pixelSelection->softMask==soft->softMask,"undo restores immutable feather coverage without recomputation");history.redo(d);check(d.pixelSelection==grownSoft,"redo restores geometry and feather together");
    std::atomic<bool> canceled{true};rejects([&]{featherPixelSelection(hard,5,128,96,&canceled);},"canceled feather rejects before live state changes");rejects([&]{resizePixelSelection(hard,5,128,96,&canceled);},"canceled resize rejects before live state changes");
    rejects([&]{featherPixelSelection(hard,251,128,96);},"invalid feather radius rejected");rejects([&]{resizePixelSelection(hard,501,128,96);},"invalid expand radius rejected");
    ShortcutOverrides keys;check(shortcutCommand({VK_F6,4},keys)==FeatherSelection,"Shift F6 opens feather and supports custom shortcut system");
    keys["brush-tool"]={VK_F6,4};auto keyfile=root/L"old-feather-key.json";{std::ofstream out(keyfile);out<<R"({"version":1,"overrides":{"brush-tool":{"key":117,"modifiers":4}}})";}ShortcutOverrides restored;check(loadShortcuts(keyfile,restored)&&shortcutCommand({VK_F6,4},restored)==BrushTool,"older user assignment wins over newly added feather default");
    auto start=std::chrono::steady_clock::now();auto large=marqueeSelection({256,128,768,640},MarqueeShape::Rectangle,true,1024,768);auto largeSoft=featherPixelSelection(large,250,1024,768);auto largeExpanded=resizePixelSelection(large,500,1024,768);check(largeSoft->coverage(255,384)>0&&largeExpanded->contains(0,384),"maximum radius on 1024x768 completes with usable coverage");std::cout<<"SELECTION-MODIFY 1024x768 feather250 + expand500: "<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count()<<" ms\n";
}
