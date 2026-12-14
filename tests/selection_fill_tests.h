#include "../src/selection_fill_ops.h"
static void selectionFillTests(const fs::path& root){
    Document d;d.id=newID();d.width=100;d.height=80;d.active=0;
    Layer photo=layer(20,20,solid(20,60,140));photo.x=20;photo.y=20;addMask(photo,true);d.layers={photo};
    d.pixelSelection=marqueeSelection({10,10,30,30},MarqueeShape::Rectangle,false,100,80);
    auto original=d.layers[0].image;auto filled=fillSelectionCanvas(d,false,solid(230,20,10));
    check(filled&&filled->layers[0].image!=original&&filled->layers[0].x==10&&filled->layers[0].y==10,"selected fill grows image source grid to include selected canvas area");
    auto visible=composite(*filled);check(visible.at(12,12).r==230&&visible.at(25,25).r==230&&visible.at(35,35).b==140&&visible.at(50,50).a==0,"selected fill paints outside and inside source while preserving unselected pixels");
    check(filled->layers[0].mask==photo.mask&&filled->layers[0].maskPlacement&&samePlacement(*filled->layers[0].maskPlacement,photo)&&d.layers[0].image==original&&original->at(0,0).b==140,"selected fill growth preserves original image and implicit mask document placement");
    History history;history.push(d);auto changed=*filled;check(history.undo(changed)&&changed.layers[0].image==original,"one undo restores selected-fill source image");check(history.redo(changed)&&changed.layers[0].image==filled->layers[0].image,"redo restores selected-fill result");
    auto path=root/L"selection-fill.comp";saveProject(*filled,path);auto loaded=loadProject(path);auto reopened=composite(loaded);check(std::memcmp(visible.pixels.data(),reopened.pixels.data(),visible.pixels.size()*4)==0&&loaded.layers[0].maskPlacement,"selected fill and independent mask placement survive project save and reopen");
    d.pixelSelection.reset();d.layers[0].x=-4;d.layers[0].y=5;d.layers[0].mask.reset();auto full=fillSelectionCanvas(d,false,solid(240,30,10));
    check(full&&full->layers[0].x==-4&&full->layers[0].image->at(0,5).b==140&&full->layers[0].image->at(4,5).r==240,"full canvas fill retains existing off-canvas pixels");
    auto canvas=composite(*full);check(canvas.at(0,0).r==240&&canvas.at(99,79).r==240,"full fill covers canvas beyond original layer without changing canvas size");
    d.layers={photo};d.layers[0].maskLinked=false;d.layers[0].maskPlacement=Placement{20,20,20,20};d.pixelSelection=marqueeSelection({10,10,30,30},MarqueeShape::Rectangle,false,100,80);
    auto gray=fillSelectionCanvas(d,true,solid(0,0,0));check(gray&&gray->layers[0].image==photo.image&&gray->layers[0].maskPlacement&&gray->layers[0].maskPlacement->x==10&&gray->layers[0].mask->at(2,2)==0&&gray->layers[0].mask->at(25,25)==255,"independent mask fill expands mask while preserving source image and outside background");
    auto maskPath=root/L"selection-fill-mask.comp";saveProject(*gray,maskPath);auto maskLoaded=loadProject(maskPath);check(maskLoaded.layers[0].mask->pixels==gray->layers[0].mask->pixels&&samePlacement(*maskLoaded.layers[0].maskPlacement,*gray->layers[0].maskPlacement),"grown mask fill survives project save and reopen");
    d.pixelSelection.reset();auto wholeMask=fillSelectionCanvas(d,true,solid(0,0,0));check(wholeMask&&wholeMask->layers[0].mask->width==100&&wholeMask->layers[0].mask->height==80&&wholeMask->layers[0].mask->at(0,0)==0&&wholeMask->layers[0].mask->at(99,79)==0,"whole canvas mask fill expands independent mask across canvas");
    d.layers={layer(100,80,{})};d.pixelSelection=featherPixelSelection(marqueeSelection({30,20,70,60},MarqueeShape::Rectangle,false,100,80),8,100,80);auto soft=fillSelectionCanvas(d,false,solid(200,50,20));auto cov=d.pixelSelection->coverage(29,40);check(soft&&cov>0&&cov<1&&std::abs(int(soft->layers[0].image->at(29,40).a)-int(std::lround(cov*255)))<=1,"canvas fill preserves feathered selection coverage and premultiplied alpha");
    d.layers={photo};d.layers[0].mask.reset();d.layers[0].x=38;d.layers[0].y=30;d.layers[0].width=24;d.layers[0].height=16;d.layers[0].rotation=90;d.layers[0].flipX=true;
    d.pixelSelection=marqueeSelection({32,20,45,35},MarqueeShape::Rectangle,false,100,80);auto rotated=fillSelectionCanvas(d,false,solid(240,30,10));bool valid=rotated.has_value();
    if(rotated){const auto& result=rotated->layers[0];for(int y=0;y<result.image->height;++y)for(int x=0;x<result.image->width;++x){auto p=sourceDocumentPoint(result,x+.5,y+.5,result.image->width,result.image->height);if(p.first>=32&&p.first<45&&p.second>=20&&p.second<35){auto q=result.image->at(x,y);valid&=q.r==240&&q.g==30&&q.b==10;}}}
    check(valid&&rotated->layers[0].rotation==90&&rotated->layers[0].flipX,"selected fill uses document-space coverage for rotated flipped source");
    d.layers={layer(100,80,solid(240,30,10))};d.pixelSelection.reset();check(!fillSelectionCanvas(d,false,solid(240,30,10)),"filling identical canvas is a no-op");
    d.pixelSelection=marqueeSelection({0,0,0,0},MarqueeShape::Rectangle,false,100,80);check(!fillSelectionCanvas(d,false,solid(1,2,3)),"explicit empty selection cannot turn into a full fill");
    d.pixelSelection=movedPixelSelection(marqueeSelection({0,0,10,10},MarqueeShape::Rectangle,false,100,80),1000,1000);check(!fillSelectionCanvas(d,false,solid(1,2,3)),"selection moved entirely off canvas changes nothing");
    d.pixelSelection.reset();d.layers[0].visible=false;check(!fillSelectionCanvas(d,false,solid(1,2,3)),"hidden target cannot be filled");d.layers[0].visible=true;
    std::atomic<bool> cancel{true};rejects([&]{fillSelectionCanvas(d,false,solid(1,2,3),&cancel);},"pre-canceled fill does not publish partial pixels");check(d.layers[0].image->at(0,0).r==240,"pre-canceled fill preserves original document");
}
