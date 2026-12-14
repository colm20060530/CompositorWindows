#include "../src/brush_input.h"
#include "../src/brush_curve.h"
#include "../src/appearance_input.h"
void brushInputTests(){
    auto approximately=[](double a,double b){return std::abs(a-b)<1e-8;};BrushInput input;
    input.begin({0,0},{0,0},false,20,1);
    check(!input.move({12,8},false),"brush string suppresses small pointer jitter");
    check(!input.move({20,0},false),"brush does not move until string is pulled taut");
    auto p=input.move({30,0},false);check(p&&approximately(p->x,10)&&approximately(p->y,0),"brush string leaves twenty screen points between pointer and paint");
    p=input.move({10,30},false);check(p&&approximately(p->x,10)&&approximately(p->y,10),"string follows a corner from its previous painted anchor");
    auto end=input.finish();check(end&&end->x==10&&end->y==30,"smoothing flushes the remaining tail on release");
    input.begin({0,0},{0,0},false,20,2);p=input.move({30,0},false);check(p&&approximately(p->x,20),"zoom halves the smoothing string in document coordinates");
    input.begin({0,0},{0,0},false,20,.5);check(!input.move({30,0},false),"zoom out preserves screen length of smoothing string");
    input.begin({0,0},{0,0},false,0,1);p=input.move({1,1},false);check(p&&p->x==1&&p->y==1&&!input.finish(),"zero smoothing preserves direct pointer input with no extra tail");
    input.begin({0,0},{0,0},true,0,1);p=input.move({2,1},true);check(p&&p->x==0&&p->y==0&&!input.horizontal,"Shift waits three document pixels to decide stroke axis");
    p=input.move({10,2},true);check(p&&p->x==10&&p->y==0&&input.horizontal==true,"Shift selects horizontal from first clear movement");
    p=input.move({11,40},true);check(p&&p->y==0,"Shift does not switch axis halfway through a stroke");
    p=input.move({12,40},false);check(p&&p->y==40&&!input.axisAnchor,"releasing Shift resumes freehand stroke");
    p=input.move({13,50},true);check(p&&p->x==12&&p->y==50&&input.horizontal==false,"pressing Shift midstroke anchors at the last pointer point");
    input.begin({20,30},{20,30},true,0,1);p=input.move({20,10},true);check(p&&p->x==20&&p->y==10,"Shift supports vertical strokes in either direction");
    input.begin({0,0},{0,0},true,20,1);p=input.move({30,4},true);check(p&&approximately(p->x,10)&&p->y==0,"axis constraint applies before smoothing");
    end=input.finish();check(end&&end->x==30&&end->y==0,"smoothing tail respects the constrained line endpoint");
    std::optional<BrushEndpoint> prior=BrushEndpoint{{3,4},"a",false};
    check(shiftBrushStart(prior,"a",false)->x==3,"Shift click continues the same layer pixels");
    check(!shiftBrushStart(prior,"b",false),"Shift click never bridges different layers");
    check(!shiftBrushStart(prior,"a",true),"Shift click never bridges layer pixels and mask");
    prior->mask=true;check(shiftBrushStart(prior,"a",true)->y==4,"Shift click continues within the same mask");
    check(!shiftBrushStart({},"a",false),"first Shift stroke has no previous line endpoint");
    input.begin({0,0},{0,0},false,500,1);check(input.smoothing==100,"smoothing input clamps to upstream 0 to 100 range");
    input.begin({0,0},{0,0},false,NAN,1);check(input.smoothing==0,"nonfinite smoothing falls back to direct input");
    BrushFollower follower;
    follower.begin({0,0},{0,0},false,100,1);auto first=follower.move({50,0},false);
    check(!first&&follower.anchor.x==0,"smoothed mouse samples queue destinations without moving the brush immediately");
    p=follower.advance(.016);check(p&&p->x>0&&p->x<50,"maximum smoothing continuously follows movements shorter than old string dead zone");
    double held=follower.anchor.x;for(int i=0;i<100;++i)follower.move({50,0},false);
    check(follower.anchor.x==held,"duplicate mouse samples do not change time based smoothing strength");
    for(int i=0;i<80;++i)follower.advance(.016);
    check(follower.anchor.x==50&&!follower.finish(),"stopped pointer is caught up exactly without needing new mouse messages");
    follower.begin({0,0},{0,0},false,100,1);follower.move({150,0},false);p=follower.advance(1);
    check(p&&p->x<28,"a delayed UI frame cannot apply a whole second of motion in one jump");
    double stationary=follower.anchor.x;check(!follower.advance(0)&&!follower.advance(NAN)&&!follower.advance(-1)&&follower.anchor.x==stationary,"invalid frame intervals never move or poison the brush");
    auto slow=follower;follower.begin({0,0},{0,0},false,20,1);follower.move({150,0},false);p=follower.advance(.016);
    check(p&&p->x>slow.anchor.x,"higher smoothing has stronger damping at the same elapsed time");
    BrushFollower half;half.begin({0,0},{0,0},false,100,1);half.move({50,0},false);
    follower.begin({0,0},{0,0},false,100,1);follower.move({50,0},false);
    for(int i=0;i<10;++i)follower.advance(.016);for(int i=0;i<20;++i)half.advance(.008);
    check(approximately(follower.anchor.x,half.anchor.x),"equal elapsed time at different frame rates produces equal damping");
    follower.begin({0,0},{0,0},false,100,.5);follower.move({400,100},false);double maxStep=0;
    for(int i=0;i<200&&follower.finish();++i){auto prev=follower.anchor;follower.advance(.016,true);maxStep=std::max(maxStep,std::hypot(follower.anchor.x-prev.x,follower.anchor.y-prev.y)*.5);}
    check(maxStep<=8.000001&&!follower.finish()&&follower.anchor.x==400&&follower.anchor.y==100,"released tail is bounded in logical screen pixels and reaches final position exactly");
    follower.begin({20,30},{20,30},true,100,1);follower.move({100,40},true);p=follower.advance(.016);check(p&&p->y==30&&p->x>20,"timed follower preserves source horizontal Shift axis constraint");
    follower.move({120,80},false);p=follower.advance(.016);check(p&&p->y>30,"releasing Shift resumes continuous freehand following");
    follower.begin({0,0},{0,0},false,0,1);p=follower.move({12,7},false);check(p&&p->x==12&&p->y==7&&!follower.finish()&&!follower.advance(.016),"zero smoothing remains immediate with no timer tail");
    follower.begin({0,0},{0,0},false,100,1);follower.move({30,40},false);end=follower.finish();check(end&&end->x==30&&end->y==40,"forced tool or document transitions can still complete pending stroke endpoint");
    follower.begin({0,0},{0,0},false,500,1);check(follower.smoothing==100,"continuous strength clamps to one hundred");
    follower.begin({0,0},{0,0},false,NAN,1);check(follower.smoothing==0,"invalid continuous strength safely uses direct input");
    {auto segments=brushCurve({20,80},{20,80},{100,80},{100,20});
    bool curved=false,continuous=!segments.empty();for(size_t i=0;i<segments.size();++i){auto v=segments[i];curved|=v.a.y>83||v.b.y>83;if(i)continuous&=approximately(v.a.x,segments[i-1].b.x)&&approximately(v.a.y,segments[i-1].b.y);}
    check(curved&&continuous&&approximately(segments.front().a.x,20)&&approximately(segments.back().b.x,100),"centripetal brush curve follows sparse turns and connects endpoints");
    auto line=brushCurve({0,0},{10,0},{30,0},{40,0});check(line.size()==1,"straight brush curve does not subdivide unnecessarily");
    BrushCurveState state;check(state.append({0,0})&&!state.append({0,0})&&!state.append({NAN,0}),"curve state ignores duplicate and invalid pointer samples");
    for(int i=1;i<=7;++i)state.append({double(i),0});check(state.samples.size()==4&&state.samples.front().x==4,"curve keeps only the four most recent samples");}
    for(double hardness:{1.,.4})for(bool mask:{false,true}){
        Layer layer;layer.width=128;layer.height=128;layer.image=std::make_shared<Image>(128,128);layer.mask=std::make_shared<GrayImage>(128,128,255);Layer initial=layer;
        StrokeCoverage cov(initial,.6,hardness);if(mask){layer.mask=std::make_shared<GrayImage>(*layer.mask);strokeMask(layer,10,50,20,50,5,0,&cov);}else{layer.image=std::make_shared<Image>(*layer.image);stroke(layer,10,50,20,50,5,solid(200,20,40),false,&cov);}
        auto imageBefore=layer.image->pixels;auto maskBefore=layer.mask->pixels;auto hardBefore=cov.tiles;auto softBefore=cov.densityTiles;bool started=cov.started;
        cov.beginTail();if(mask)strokeMask(layer,20,50,105,60,5,0,&cov);else stroke(layer,20,50,105,60,5,solid(200,20,40),false,&cov);cov.capturingTail=false;
        auto dirty=cov.restoreTail(layer,mask);bool sameImage=std::memcmp(imageBefore.data(),layer.image->pixels.data(),imageBefore.size()*sizeof(Pixel))==0;
        check(!dirty.empty()&&sameImage&&maskBefore==layer.mask->pixels&&hardBefore==cov.tiles&&softBefore==cov.densityTiles&&started==cov.started,"provisional tail restores exact pixels and hard or soft coverage");
        check(dirty.left>=15&&dirty.top>=45&&dirty.right<=111&&dirty.bottom<=66,"restored brush tail reports touched bounds instead of full snapshot tile");
    }
    for(auto end:std::initializer_list<BrushPoint>{{230,170},{15,170},{230,20},{120,180},{240,100}}){Layer work;work.width=256;work.height=192;work.mask=std::make_shared<GrayImage>(256,192,255);Layer original=work;work.mask=std::make_shared<GrayImage>(*work.mask);StrokeCoverage cov(original,.65,1);strokeMask(work,30,30,end.x,end.y,7.5,0,&cov);bool equal=true;double dx=(end.x-30)/7.5,dy=(end.y-30)/7.5,len=dx*dx+dy*dy;for(int y=0;y<192;++y)for(int x=0;x<256;++x){double px=(x+.5)/7.5-4,py=(y+.5)/7.5-4,t=len?std::clamp((px*dx+py*dy)/len,0.,1.):0;double amount=std::clamp((1-std::hypot(px-t*dx,py-t*dy))*7.5+.5,0.,1.);amount=std::lround(amount*255)/255.*.65;auto expected=uint8_t(std::lround(255-255*amount));equal&=work.mask->at(x,y)==expected;}check(equal,"scanline hard mask raster exactly matches exhaustive capsule reference");auto copied=cov;work.mask=std::make_shared<GrayImage>(*work.mask);strokeMask(work,end.x,end.y,40,140,7.5,0,&copied);check(copied.lookupOwner==&copied,"copied stroke coverage invalidates cached tile addresses");}

}
