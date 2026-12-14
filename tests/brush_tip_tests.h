#include "../src/brush_tip.h"
void brushTipTests(const fs::path& root){
    check(brushFalloff(0)==1&&brushFalloff(1)==0,"normalized Gaussian is solid at center and zero at rim");
    check(brushFalloff(.2)>brushFalloff(.5)&&brushFalloff(.5)>brushFalloff(.8),"soft tip Gaussian decreases smoothly toward rim");
    check(stepBrushDiameter(40,true)==48&&stepBrushDiameter(48,false)==40,"source brush diameter steps by a fifth");
    check(stepBrushDiameter(1,false)==1&&stepBrushDiameter(1,true)==2&&stepBrushDiameter(2,false)==1,"diameter keys reach one pixel without rounding stalls");
    check(stepBrushDiameter(2000,true)==2000&&stepBrushDiameter(1999,true)==2000,"diameter keys clamp at source two thousand pixel maximum");
    check(stepBrushHardness(.8,true)==1&&stepBrushHardness(.8,false)==.75,"hardness keys snap to next quarter boundary from eighty percent");
    check(stepBrushHardness(0,false)==0&&stepBrushHardness(1,true)==1,"hardness keys clamp at zero and one hundred percent");
    for(double h:{0.,.25,.5,.75,.9,.99}){
        SoftBrushTip tip(h);double maximum=0;
        for(int i=0;i<=20000;++i){double squared=i/20000.;maximum=std::max(maximum,std::abs(std::exp(-tip.at(squared))-std::exp(-brushTipDensity(squared,h))));}
        check(maximum*255<1,"CPU density lookup differs from exact source tip by less than one alpha level");
    }
    auto red=solid(255,0,0);auto single=layer(200,80,{});StrokeCoverage click(single,1,0);stroke(single,100,40,100,40,20,red,false,&click);
    check(single.image->at(100,40).a>=254&&single.image->at(100,50).a>0&&single.image->at(100,50).a<255&&single.image->at(100,60).a==0,"soft click has near opaque pixel center feathered rim and transparent exterior");
    auto singlePixels=single.image->pixels;stroke(single,100,40,100,40,20,red,false,&click);check(memcmp(singlePixels.data(),single.image->pixels.data(),singlePixels.size()*4)==0,"duplicate stationary pointer events do not deposit extra soft paint");
    auto line=layer(200,80,{});StrokeCoverage sparse(line,1,0);stroke(line,20,40,20,40,20,red,false,&sparse);stroke(line,20,40,180,40,20,red,false,&sparse);
    check(line.image->at(100,50).a>single.image->at(100,50).a+60,"upstream soft stroke accumulates more coverage than a single dab");
    check(line.image->at(100,59).a>0&&line.image->at(100,59).a<255&&line.image->at(100,60).a==0,"continuous soft deposition retains a feathered outer rim");
    auto dense=layer(200,80,{});StrokeCoverage many(dense,1,0);stroke(dense,20,40,20,40,20,red,false,&many);for(int x=22;x<=180;x+=2)stroke(dense,x-2,40,x,40,20,red,false,&many);
    int maximumDifference=0;for(size_t i=0;i<line.image->pixels.size();++i)maximumDifference=std::max(maximumDifference,std::abs(int(line.image->pixels[i].a)-dense.image->pixels[i].a));
    std::cout<<"SOFT sparse/dense max alpha difference: "<<maximumDifference<<"\n";check(maximumDifference<=3,"straight soft stroke remains consistent across sparse and dense pointer events");
    auto capped=layer(200,80,{});auto capBase=capped.image;StrokeCoverage half(capped,.5,0);stroke(capped,20,40,20,40,20,red,false,&half);for(int x:{180,20,180,20})stroke(capped,x==180?20:180,40,x,40,20,red,false,&half);
    check(capped.image->at(100,40).a==128&&capped.image->at(100,50).a<=128&&capBase->at(100,40).a==0,"soft self intersections cap whole stroke opacity and keep original pixels immutable");
    StrokeCoverage second(capped,.5,0);stroke(capped,100,40,100,40,20,red,false,&second);check(closeTo(capped.image->at(100,40).a,192),"separate soft strokes accumulate tool opacity normally");
    auto erase=layer(200,80,solid(30,60,90));auto eraseBase=erase.image;StrokeCoverage erasing(erase,.5,0);stroke(erase,100,40,100,40,20,{},true,&erasing);
    auto erased=erase.image->at(100,50);check(closeTo(erase.image->at(100,40).a,127)&&erased.a>127&&erased.a<255&&erased.r<=erased.a&&eraseBase->at(100,40).a==255,"soft eraser feathers premultiplied color and alpha together");
    auto masked=layer(200,80,red);masked.mask=std::make_shared<GrayImage>(200,80,uint8_t(255));auto maskSource=masked.mask;auto imageSource=masked.image;StrokeCoverage maskStroke(masked,.5,0);strokeMask(masked,100,40,100,40,20,0,&maskStroke);
    check(closeTo(masked.mask->at(100,40),127)&&masked.mask->at(100,50)>127&&masked.mask->at(100,50)<255&&masked.mask->at(100,60)==255&&masked.image==imageSource&&maskSource->at(100,40)==255,"soft mask tip hides gradually without modifying original image");
    auto hard=layer(100,100,{}),legacy=hard;StrokeCoverage hardCoverage(hard,1,1);stroke(hard,20,40,80,40,10,red,false,&hardCoverage);stroke(legacy,20,40,80,40,10,red,false);
    check(memcmp(hard.image->pixels.data(),legacy.image->pixels.data(),hard.image->pixels.size()*4)==0,"one hundred percent hardness preserves the original hard capsule raster");
    auto placed=layer(100,100,{});placed.width=50;placed.height=200;placed.x=25;placed.y=-50;placed.rotation=90;placed.flipX=placed.flipY=true;StrokeCoverage transformed(placed,1,0);stroke(placed,50,50,50,50,8,red,false,&transformed);
    Document document;document.id=newID();document.width=document.height=100;document.active=0;document.layers={placed};auto rendered=composite(document);
    check(rendered.at(50,50).a>240&&rendered.at(61,50).a==0&&rendered.at(50,61).a==0,"soft brush retains document circular support on rotated nonuniform flipped layers");
    auto package=root/L"soft-brush.comp";saveProject(document,package);auto loaded=loadProject(package);check(memcmp(composite(loaded).pixels.data(),rendered.pixels.data(),rendered.pixels.size()*4)==0,"soft raster paint survives existing project format roundtrip");
    ShortcutOverrides old;auto preferences=root/L"old-hardness.shortcuts.json";{std::ofstream file(preferences);file<<R"({"version":1,"overrides":{"brush-tool":{"key":219,"modifiers":4}}})";}
    check(loadShortcuts(preferences,old)&&shortcutCommand({VK_OEM_4,4},old)==BrushTool&&!shortcutChord(*shortcutDefinition(SofterBrush),old).key,"older custom Shift bracket assignment wins over new hardness default");
    old["brush-harder"]={VK_F9,0};check(saveShortcuts(preferences,old)&&loadShortcuts(preferences,old)&&shortcutCommand({VK_F9,0},old)==HarderBrush,"hardness action supports custom shortcut and persistence");
    auto bench=layer(512,512,{});StrokeCoverage speed(bench,1,0);auto began=std::chrono::steady_clock::now();stroke(bench,64,100,64,100,32,red,false,&speed);for(int i=1;i<=60;++i)stroke(bench,64+(i-1)*5,100,64+i*5,100,32,red,false,&speed);
    std::cout<<"BENCHMARK soft 64px / 60 pointer segments: "<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-began).count()<<" ms\n";
    check(!speed.densityTiles.empty()&&speed.tiles.empty()&&bench.image->at(300,100).a==255,"soft brush allocates density only for touched tiles");
    auto untouched=layer(512,512,{});StrokeCoverage outside(untouched,1,0);stroke(untouched,-100,-100,-80,-80,20,red,false,&outside);check(outside.densityTiles.empty(),"off-image soft brush allocates no density tiles");
}
