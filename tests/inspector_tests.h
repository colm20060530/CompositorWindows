#include "../src/inspector_ops.h"
static void inspectorTests(){
    check(inspectorNumber(L" 12.25 ")==12.25,"inspector parses fractional document values");
    check(inspectorNumber(L"125 %",true)==125,"inspector accepts explicit percentage suffix");
    for(auto s:{L"",L"-",L"1x",L"nan",L"inf",L"1e9999",L"12%"})check(!inspectorNumber(s),"incomplete invalid or nonfinite inspector text is not applied");
    Placement p;p.x=10;p.y=20;p.width=200;p.height=100;p.rotation=17;p.flipX=true;
    auto change=[&](InspectorField field,double value,bool ratio=false){return inspectorPlacement(p,field,value,ratio,100,50);};
    auto w=*change(InspectorField::Width,300,true);check(w.width==300&&w.height==150&&w.x==10&&w.y==20,"ratio width changes height about original top-left");
    auto h=*change(InspectorField::Height,25,true);check(h.width==50&&h.height==25,"ratio height changes width proportionally");
    check(change(InspectorField::Width,300)->height==100,"unlocked width leaves height alone");
    check(inspectorPlacement(p,InspectorField::Width,0,false,100,50,true)->width==1&&inspectorPlacement(p,InspectorField::Height,40000,false,100,50,true)->height==30000,"scrub dimensions use upstream field limits");
    check(inspectorPlacement(p,InspectorField::X,40000,false,100,50,true)->x==30000&&inspectorPlacement(p,InspectorField::Y,-40000,false,100,50,true)->y==-30000,"coordinate label scrub uses upstream thirty-thousand range");
    check(change(InspectorField::Width,60000)->width==60000&&change(InspectorField::X,70000)->x==70000,"typed and stepped transforms use geometry validity rather than narrower label scrub range");
    check(!change(InspectorField::Width,0)&&!change(InspectorField::X,1000001)&&!change(InspectorField::Scale,0),"invalid typed transforms retain previous draft instead of silently clamping");
    check(change(InspectorField::Angle,360)->rotation==0&&change(InspectorField::Angle,-17.25)->rotation==-17.25,"rotation preserves fractions and wraps full turns");
    auto s=*change(InspectorField::Scale,150);check(s.width==150&&s.height==75&&s.x+s.width/2==110&&s.y+s.height/2==70,"scale uses source dimensions and preserves document center");
    check(s.rotation==p.rotation&&s.flipX&&s.sampling==p.sampling,"percentage scaling preserves rotation flips and sampling");
    check(inspectorValue(p,InspectorField::Scale,100)==200,"displayed scale is width divided by source width");
    auto t=*inspectorPlacement(s,InspectorField::Scale,200,false,100,50);check(samePlacement(t,p),"repeated scale percent uses immutable pixel reference without compounding");
    check(!change(InspectorField::Width,std::numeric_limits<double>::infinity())&&!inspectorPlacement(p,InspectorField::Scale,100,false,0,50),"nonfinite and invalid source dimensions are rejected");
    check(!inspectorPlacement(p,InspectorField::Scale,30000,false,2000,2000),"percentage cannot overflow supported layer dimensions");
    auto g=*inspectorPlacement(p,InspectorField::Scale,50,false,p.width,p.height);check(g.width==100&&g.height==50,"group and independent mask scale reference is initial box");
}
