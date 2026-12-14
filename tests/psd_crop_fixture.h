#pragma once
#include "psd_vector_fixture.h"

namespace psdFixture {
inline std::vector<Spec> oversizedEditableDemo(){
    Spec text;
    text.name=L"超预算文字层";
    text.x=-31880;text.y=40;text.w=32000;text.h=320;text.rle=true;
    text.r=200;text.g=65;text.b=35;text.a=192;
    // This fixture uses a mask whose coordinates are stored relative to the source layer.
    text.mask=true;text.mx=31900;text.my=35;text.mw=45;text.mh=75;text.maskValue=0;text.maskFlags=1;
    text.extras={{"TySh",tySh()}};
    Spec shape;
    shape.name=L"超预算矢量层";
    shape.x=170;shape.y=-31900;shape.w=360;shape.h=32000;shape.rle=true;
    shape.r=40;shape.g=130;shape.b=210;
    shape.extras={{"vogk",vectorOrigin(1,{170,-31900,530,100})},{"SoCo",vectorColor(40,130,210)}};
    return {text,shape};
}
}
