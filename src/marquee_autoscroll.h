#pragma once
#include <algorithm>
#include <cmath>
namespace comp {
// EditorCanvas.swift marqueeAutoscrollDelta (Compositor 1.4.6, MIT).
// Coordinates and viewport are physical pixels; source speeds are logical
// points per 60 Hz frame. Windows excludes its in-canvas ruler strips.
struct MarqueeScrollDelta {double x=0,y=0;};
inline MarqueeScrollDelta marqueeScrollDelta(double x,double y,double left,double top,double right,double bottom,double dpi){
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(dpi)||dpi<=0||right<=left||bottom<=top)return {};
    auto speed=[&](double past){return past<=0?0.:std::min(40.,2.+past/dpi*.4)*dpi;};
    const double margin=12*dpi;
    return {speed(left+margin-x)-speed(x-(right-margin)),speed(top+margin-y)-speed(y-(bottom-margin))};
}
// Native timers can coalesce. Integrate elapsed time, without catching up a
// stalled modal loop in one large jump. Apple uses one delta per 60 Hz tick.
inline double marqueeScrollFrames(double seconds){return std::isfinite(seconds)?std::clamp(seconds*60.,0.,3.):0.;}
}
