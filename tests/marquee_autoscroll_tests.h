#include "../src/marquee_autoscroll.h"
static void marqueeAutoscrollTests(){
    auto approximately=[](double a,double b){return std::abs(a-b)<1e-9;};
    for(double dpi:{1.,1.25,1.5,2.}){
        auto delta=[&](double x,double y){return marqueeScrollDelta(x*dpi,y*dpi,18*dpi,18*dpi,818*dpi,618*dpi,dpi);};
        auto c=delta(418,318);check(c.x==0&&c.y==0,"autoscroll interior leaves viewport still at four display scales");
        auto boundary=delta(806,318);check(boundary.x==0&&boundary.y==0,"source twelve-point margin excludes its exact inner boundary");
        auto first=delta(807,318);check(approximately(first.x,-2.4*dpi)&&first.y==0,"right edge starts with source two-point base and proportional acceleration");
        auto left=delta(18,318),right=delta(818,318),top=delta(418,18),bottom=delta(418,618);
        check(approximately(left.x,6.8*dpi)&&approximately(right.x,-6.8*dpi)&&approximately(top.y,6.8*dpi)&&approximately(bottom.y,-6.8*dpi),"all four source pan signs and speeds are independent of display scale");
        auto corner=delta(1000,1000);check(approximately(corner.x,-40*dpi)&&approximately(corner.y,-40*dpi),"outside corner scrolls both axes at source forty-point cap");
        auto extreme=delta(-1000,-1000);check(approximately(extreme.x,40*dpi)&&approximately(extreme.y,40*dpi),"extreme outside negative coordinates keep bounded positive pan");
        auto a=delta(810,318),b=delta(840,318);check(std::abs(a.x)<std::abs(b.x),"autoscroll accelerates continuously with distance beyond margin");
    }
    auto empty=marqueeScrollDelta(0,0,18,18,18,18,1);check(empty.x==0&&empty.y==0,"zero editable viewport cannot run autoscroll");
    auto invalid=marqueeScrollDelta(NAN,0,0,0,100,100,1);check(invalid.x==0&&invalid.y==0,"invalid pointer cannot contaminate viewport");
    check(marqueeScrollFrames(1./60)==1&&marqueeScrollFrames(1./30)==2&&marqueeScrollFrames(.5)==3,"native timer coalescing integrates elapsed source frames with bounded stall catchup");
    check(marqueeScrollFrames(-1)==0&&marqueeScrollFrames(NAN)==0,"invalid or backward elapsed time never moves viewport");
}
