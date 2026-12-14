#include "../src/adjustment_ops.h"
// Document-coordinate crop preview: reference pixels, bounded memory, persistence.
static void cropWindowTests(const fs::path& root){
    auto same=[](const Image& a,const Image& b){return a.width==b.width&&a.height==b.height&&!memcmp(a.pixels.data(),b.pixels.data(),a.pixels.size()*4);};
    Document d;d.id=newID();d.width=48;d.height=32;d.active=0;
    auto base=layer(96,80,solid(40,100,180,210));base.x=-24;base.y=-20;
    for(int y=0;y<80;++y)for(int x=0;x<96;++x)base.image->at(x,y)=solid(uint8_t(x*2),uint8_t(y*3),150,210);
    d.layers={base};auto before=d;PixelRect window{-24,-20,72,60};
    auto whole=compositeWindow(d,window);check(same(whole,*base.image),"crop window reveals all four off-canvas edges without resampling");
    for(int mode=0;mode<BlendCount;++mode){auto scene=d;auto top=layer(20,18,solid(190,70,40,128));top.x=-10;top.y=-8;top.rotation=17;top.blend=Blend(mode);scene.layers.push_back(top);
        auto preview=compositeWindow(scene,window);cropCanvas(scene,{-24,-20,96,80});check(same(preview,composite(scene)),"outside crop matches expanded canvas for every blend and rotated placement");}
    auto group=Layer{};group.id=newID();group.isGroup=true;group.width=96;group.height=80;group.opacity=.7;group.x=-24;group.y=-20;addMask(group,true);
    d.layers[0].parentID=group.id;addMask(d.layers[0],true);d.layers[0].maskLinked=false;d.layers[0].maskPlacement=Placement{-18,-15,96,80};d.layers.insert(d.layers.begin(),group);d.active=1;
    auto top=layer(40,40,solid(230,80,20,128));top.x=-20;top.y=-10;top.parentID=group.id;top.maskSourceID=base.id;d.layers.push_back(top);
    auto invert=adjustmentLayer(d,AdjustmentKind::Invert);d.layers.push_back(invert);
    auto masked=compositeWindow(d,window);auto expanded=d;cropCanvas(expanded,{-24,-20,96,80});check(same(masked,composite(expanded)),"outside window preserves group opacity group mask independent mask clipping and adjustment");
    auto mask=compositeWindow(d,window,1);check(same(mask,maskPreview(expanded,1)),"standalone mask crop uses original document coordinates");
    auto noise=adjustmentLayer(d,AdjustmentKind::AddNoise);d.layers.push_back(noise);
    auto full=compositeWindow(d,window),part=compositeWindow(d,{-10,-5,35,25});bool overlap=true;
    for(int y=0;y<part.height;++y)for(int x=0;x<part.width;++x)overlap&=!memcmp(&part.at(x,y),&full.at(x+14,y+15),4);
    check(overlap,"crop pan preserves coordinate-dependent noise seeds and adjustment masks");
    d=before;auto blur=adjustmentLayer(d,AdjustmentKind::GaussianBlur);auto settings=std::make_shared<LayerAdjustment>(*blur.adjustment);settings->tone.values[0]=2;blur.adjustment=settings;d.layers.push_back(blur);
    full=compositeWindow(d,window);part=compositeWindow(d,{-10,-5,35,25});overlap=true;for(int y=0;y<part.height;++y)for(int x=0;x<part.width;++x)overlap&=!memcmp(&part.at(x,y),&full.at(x+14,y+15),4);
    check(overlap,"Gaussian crop window includes full filter support without viewport seams");
    for(double angle:{0.,33.,90.}){auto motion=adjustmentLayer(d,AdjustmentKind::MotionBlur);auto motionSettings=std::make_shared<LayerAdjustment>(*motion.adjustment);motionSettings->tone.values[0]=angle;motionSettings->tone.values[1]=9;motion.adjustment=motionSettings;auto scene=d;scene.layers.push_back(motion);auto big=compositeWindow(scene,window),smallWindow=compositeWindow(scene,{-10,-5,35,25});int difference=0;for(int y=0;y<smallWindow.height;++y)for(int x=0;x<smallWindow.width;++x)for(int c=0;c<4;++c)difference=std::max(difference,std::abs(int((&smallWindow.at(x,y).b)[c])-int((&big.at(x+14,y+15).b)[c])));check(difference<=1,"chained Gaussian and motion crop windows retain pixels when panning");}
    check(d.width==48&&d.height==32&&d.layers[0].image==base.image&&d.layers[0].x==-24,"crop preview never changes source document geometry or assets");
    saveProject(d,root/L"crop-window.comp");auto loaded=loadProject(root/L"crop-window.comp");check(same(composite(d),composite(loaded)),"crop preview leaves saved project and ordinary composite unchanged");
    savePNG(composite(d),root/L"crop-window.png");auto png=loadImage(root/L"crop-window.png");check(png.width==48&&png.height==32,"uncommitted crop export keeps original canvas dimensions");
    rejects([&]{compositeWindow(d,{-2000000,-2000000,2000000,2000000});},"outside preview rejects enormous viewport before allocating");
    rejects([&]{compositeWindow(d,{10,10,0,0});},"outside preview rejects inverted viewport");
    check(compositeWindow(before,{900000,900000,900010,900010}).at(0,0).a==0,"distant crop uses bounded transparent window");
}
