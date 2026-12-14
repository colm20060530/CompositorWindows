#pragma once
#include "core.h"
namespace comp {
// MIT upstream EditorSession+Brush.swift smoothed/shiftLineStart and
// Rendering/EditorCanvas.swift brush axis constraint. Screen points become
// DPI-independent Windows pixels; coordinates below are document coordinates.
struct BrushPoint {double x=0,y=0;};
struct BrushEndpoint {BrushPoint point;std::string layer;bool mask=false;};
struct BrushInput {
    BrushPoint anchor{},pointer{},last{};
    std::optional<BrushPoint> axisAnchor;
    std::optional<bool> horizontal;
    double smoothing=0,zoom=1;
    void begin(BrushPoint from,BrushPoint click,bool shift,double amount,double scale){
        anchor=from;pointer=last=click;axisAnchor=shift?std::optional<BrushPoint>(click):std::nullopt;horizontal.reset();
        smoothing=std::isfinite(amount)?std::clamp(amount,0.,100.):0;zoom=std::max(.01,scale);
    }
    std::optional<BrushPoint> smooth(BrushPoint p){
        pointer=p;if(smoothing<=0){anchor=p;return p;}
        double dx=p.x-anchor.x,dy=p.y-anchor.y,d=std::hypot(dx,dy),radius=smoothing/zoom;
        if(d<=radius)return {};double step=(d-radius)/d;
        anchor={anchor.x+dx*step,anchor.y+dy*step};return anchor;
    }
    std::optional<BrushPoint> move(BrushPoint p,bool shift){
        if(shift){
            if(!axisAnchor){axisAnchor=last;horizontal.reset();}
            auto a=*axisAnchor;double dx=p.x-a.x,dy=p.y-a.y;
            if(!horizontal&&std::hypot(dx,dy)>=3)horizontal=std::abs(dx)>=std::abs(dy);
            p=horizontal?( *horizontal?BrushPoint{p.x,a.y}:BrushPoint{a.x,p.y}):a;
        }else{axisAnchor.reset();horizontal.reset();}
        last=p;return smooth(p);
    }
    std::optional<BrushPoint> finish()const{
        if(smoothing>0&&(pointer.x!=anchor.x||pointer.y!=anchor.y))return pointer;return {};
    }
};
inline std::optional<BrushPoint> shiftBrushStart(const std::optional<BrushEndpoint>& end,const std::string& layer,bool mask){
    if(end&&end->layer==layer&&end->mask==mask)return end->point;return {};
}
// Windows feel adjustment requested after testing smoothing=100. Keep the
// source Shift constraint, but replace its hard string dead zone with a timed
// exponential follower. This is deliberately not claimed as Mac pixel parity.
struct BrushFollower {
    BrushInput constraint;
    BrushPoint anchor{},pointer{};
    double smoothing=0,zoom=1;
    void begin(BrushPoint from,BrushPoint click,bool shift,double amount,double scale){
        constraint.begin(from,click,shift,0,scale);anchor=from;pointer=click;
        smoothing=std::isfinite(amount)?std::clamp(amount,0.,100.):0;zoom=std::max(.01,scale);
    }
    std::optional<BrushPoint> smooth(BrushPoint p){
        pointer=p;if(smoothing<=0){anchor=p;return p;}return {};
    }
    std::optional<BrushPoint> move(BrushPoint p,bool shift){return smooth(*constraint.move(p,shift));}
    std::optional<BrushPoint> finish()const{
        if(smoothing>0&&(pointer.x!=anchor.x||pointer.y!=anchor.y))return pointer;return {};
    }
    std::optional<BrushPoint> advance(double seconds,bool released=false){
        if(!finish()||!std::isfinite(seconds)||seconds<=0)return {};
        // Bound one frame after UI stalls: elapsed wall time must not teleport
        // the brush. Mouse events only update the destination, not filter gain.
        double dt=std::min(seconds,.016),tau=.008+.00072*smoothing;
        if(released)tau=std::min(tau,.024);
        double dx=pointer.x-anchor.x,dy=pointer.y-anchor.y,d=std::hypot(dx,dy);
        double fraction=-std::expm1(-dt/tau);
        if(released)fraction=std::min(fraction,8/(d*zoom));
        if(d*zoom<=.25)anchor=pointer;
        else anchor={anchor.x+dx*fraction,anchor.y+dy*fraction};
        return anchor;
    }
};
}
