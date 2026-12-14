#include "../src/canvas_thumbnail.h"
void canvasThumbnailTests(){
    Layer l=layer(20,20,solid(255,0,0));l.x=10;l.y=10;l.width=20;l.height=20;
    auto image=canvasthumb::layer(l,100,100,40,40);
    check(image.at(8,8).r==255&&image.at(28,28).r!=255,"canvas thumbnail places a small layer at document coordinates");
    l.x=60;l.y=60;auto moved=canvasthumb::layer(l,100,100,40,40);
    check(moved.at(8,8).r!=255&&moved.at(28,28).r==255,"canvas thumbnail follows layer move");
    l.x=-10;l.y=10;l.width=20;l.height=20;auto clipped=canvasthumb::layer(l,100,100,40,40);
    check(clipped.at(1,8).r==255&&clipped.at(8,8).r!=255,"canvas thumbnail clips pixels outside canvas");
    l.x=20;l.y=30;l.width=40;l.height=20;l.rotation=90;auto rotated=canvasthumb::layer(l,100,100,40,40);
    check(rotated.at(16,10).r==255&&rotated.at(9,16).r!=255,"canvas thumbnail applies layer rotation");
    l.rotation=0;l.x=20;l.y=20;l.width=40;l.height=40;l.image=std::make_shared<Image>(2,1);l.image->at(0,0)=solid(255,0,0);l.image->at(1,0)=solid(0,0,255);
    auto normal=canvasthumb::layer(l,100,100,40,40);l.flipX=true;auto flipped=canvasthumb::layer(l,100,100,40,40);
    check(normal.at(10,16).r==255&&flipped.at(10,16).b==255,"canvas thumbnail honors layer flips");
    l.opacity=.1;l.visible=false;auto hidden=canvasthumb::layer(l,100,100,40,40);
    check(hidden.at(10,16).b==255,"layer thumbnail is independent of visibility and opacity");
    auto wide=canvasthumb::layer(l,200,100,40,40);
    check(wide.at(1,1).r==50&&wide.at(1,20).r!=50,"thumbnail canvas is proportionally fitted in its slot");
    l.mask=std::make_shared<GrayImage>(8,8,uint8_t(255));l.mask->at(3,3)=0;l.mask->at(4,3)=0;l.mask->at(3,4)=0;l.mask->at(4,4)=0;
    l.maskPlacement=Placement{50,50,40,40};l.maskLinked=false;l.maskEnabled=false;
    auto mask=canvasthumb::mask(l,100,100,40,40);
    check(mask.at(1,1).r==255&&mask.at(28,28).r==0,"independent mask thumbnail shows document placement and edge background");
    l.maskPlacement->x=10;l.maskPlacement->y=10;auto maskMoved=canvasthumb::mask(l,100,100,40,40);
    check(maskMoved.at(12,12).r==0&&maskMoved.at(28,28).r==255,"mask thumbnail follows independent move without changing image placement");
    l.mask=std::make_shared<GrayImage>(8,8,uint8_t(0));l.maskPlacement=Placement{50,50,20,20};auto black=canvasthumb::mask(l,100,100,40,40);
    check(black.at(2,2).r==0&&black.at(22,22).r==0,"hide-all mask continues black beyond its bounds");
}
