#pragma once
#include "psd_text_fixture.h"
#include "psd_vector_upstream_fixture.h"
// PSDVector.swift/PSDRoundTripTests.swift structures, with real descriptors.
namespace psdFixture {
inline Bytes vectorNumber(double n,const char* type="doub"){Writer w;w.key(type);if(std::string(type)=="long")w.n(uint32_t(n),4);else if(std::string(type)=="bool")w.n(n!=0,1);else {if(std::string(type)=="UntF")w.key("#Pxl");textReal(w,n);}return w.b;}
inline Bytes vectorObject(const std::vector<std::pair<std::string,Bytes>>& items){Writer w;w.key("Objc");textDescriptor(w,items,false);return w.b;}
inline Bytes vectorColor(double r=0,double g=110,double b=255){Writer w;textDescriptor(w,{{"Clr ",vectorObject({{"Rd  ",vectorNumber(r)},{"Grn ",vectorNumber(g)},{"Bl  ",vectorNumber(b)}})}});return w.b;}
inline Bytes vectorOrigin(int type,std::array<double,4> box,std::array<double,4> radii={0,0,0,0},bool invalid=false){
    std::vector<std::pair<std::string,Bytes>> rs;int i=0;for(auto k:{"topLeft","topRight","bottomRight","bottomLeft"})rs.push_back({k,vectorNumber(radii[i++],"UntF")});
    auto origin=vectorObject({{"keyOriginType",vectorNumber(type,"long")},{"keyOriginShapeBBox",textRect(box)},{"keyOriginRRectRadii",vectorObject(rs)},{"keyShapeInvalidated",vectorNumber(invalid,"bool")}});Writer list;list.key("VlLs");list.n(1,4);list.add(origin);Writer w;w.n(1,4);textDescriptor(w,{{"keyDescriptorList",list.b}});return w.b;
}
inline Bytes vectorStroke(bool fill,bool stroke,double width=8,bool dash=false){Writer dashList;dashList.key("VlLs");dashList.n(dash?1:0,4);if(dash)dashList.add(vectorNumber(4));Writer w;textDescriptor(w,{{"fillEnabled",vectorNumber(fill,"bool")},{"strokeEnabled",vectorNumber(stroke,"bool")},{"strokeStyleLineWidth",vectorNumber(width,"UntF")},{"strokeStyleLineDashSet",dashList.b},{"strokeStyleContent",vectorObject({{"Clr ",vectorObject({{"Rd  ",vectorNumber(255)},{"Grn ",vectorNumber(255)},{"Bl  ",vectorNumber(0)}})}})}});return w.b;}
inline Bytes vectorPath(const std::vector<std::array<double,2>>& points,int width=200,int height=200,bool closed=true){Writer w;w.n(3,4);w.n(0,4);w.n(6,2);w.b.resize(w.b.size()+24);w.n(8,2);w.b.resize(w.b.size()+24);w.n(closed?0:3,2);w.n(points.size(),2);w.b.resize(w.b.size()+22);for(auto p:points){w.n(closed?1:4,2);for(int i=0;i<3;++i){w.n(uint32_t(int32_t(p[1]/height*16777216)),4);w.n(uint32_t(int32_t(p[0]/width*16777216)),4);}}return w.b;}
inline Spec vectorShape(int kind=1,double radius=0){Spec s;s.w=s.h=0;s.name=L"PSD 矢量形状";s.extras={{"vogk",vectorOrigin(kind,{20,30,120,80},{radius,radius,radius,radius})},{"SoCo",vectorColor()}};return s;}
inline std::vector<Spec> vectorDemo(){Spec bg;bg.name=L"背景";bg.w=960;bg.h=640;bg.r=235;bg.g=240;bg.b=248;bg.rle=true;
    auto rect=vectorShape();rect.name=L"可编辑矩形";rect.extras={{"vogk",vectorOrigin(1,{60,80,420,240})},{"SoCo",vectorColor(40,130,230)}};
    auto round=vectorShape();round.name=L"可编辑圆角矩形";round.extras={{"vogk",vectorOrigin(2,{60,320,420,510},{40,40,40,40})},{"SoCo",vectorColor(55,175,105)}};
    auto ellipse=vectorShape();ellipse.name=L"可编辑椭圆";ellipse.extras={{"vogk",vectorOrigin(5,{560,120,850,470})},{"SoCo",vectorColor(240,165,45)}};return {bg,rect,round,ellipse};}
inline std::vector<Spec> vectorRasterDemo(){Spec bg=vectorDemo()[0];auto triangle=vectorShape();triangle.name=L"复杂路径 · 转像素";triangle.extras={{"vmsk",vectorPath({{120,470},{350,100},{520,470}},960,640)},{"SoCo",vectorColor(95,90,220)},{"vstk",vectorStroke(true,true,12)}};auto stroke=vectorShape();stroke.name=L"形状描边 · 转换提示";stroke.extras={{"vogk",vectorOrigin(5,{600,180,850,440})},{"SoCo",vectorColor(230,90,60)},{"vstk",vectorStroke(true,true)}};return {bg,triangle,stroke};}
}
