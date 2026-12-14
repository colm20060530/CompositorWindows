#pragma once
#include "core.h"
namespace comp {
// MIT upstream EditorCanvas.swift rightMouseDown/Dragged/Up and
// BrushCursorOverlay.swift circle/hardness geometry. Coordinates are logical
// screen pixels, equivalent to AppKit view points, not document pixels.
struct BrushTipDrag {
    double x=0,y=0;int diameter=40;double hardness=1;bool hardnessShown=false;
    struct Value {int diameter;double hardness;};
    Value move(double px,bool shift,double pointsPerPixel){
        hardnessShown=shift;double dx=px-x;
        if(shift)return {diameter,std::clamp(hardness+dx/200.,0.,1.)};
        double size=std::round(diameter+2*dx/std::max(.0001,pointsPerPixel));
        return {int(std::clamp(size,1.,2000.)),hardness};
    }
};
struct BrushCircle {
    double x=0,y=0,diameter=1;std::optional<double> hardness;
};
inline BrushCircle brushCircle(double x,double y,int diameter,double zoom,double dpi,std::optional<double> hardness={}){
    return {x,y,std::max(dpi,diameter*zoom),hardness};
}
}
