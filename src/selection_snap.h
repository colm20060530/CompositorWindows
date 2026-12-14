#pragma once
#include "transform_snap.h"
#include "pixel_selection.h"
namespace comp {
// MIT Compositor Document/Crop.swift: snappedPoint / snappedSelectionOffset.
// Marquee/crop target edges, whereas moved outline edges AND center seek them.
inline SnapTargets selectionSnapTargets(const Document& d,const SnapPreferences& preference,bool shownGuides=true,bool shownGrid=false,LayoutGrid grid={}){
    return transformSnapTargets(d,{},preference,shownGuides,shownGrid,grid,false);
}
inline TransformPoint snappedSelectionPoint(TransformPoint point,const SnapTargets& targets,double tolerance,SnapLines& lines){
    auto x=transformSnapShift({point.x,point.x,point.x},targets.xs,tolerance),y=transformSnapShift({point.y,point.y,point.y},targets.ys,tolerance);lines={x.second,y.second};return {point.x+x.first,point.y+y.first};
}
inline TransformPoint snappedSelectionOffset(const PixelSelectionPtr& origin,TransformPoint offset,const SnapTargets& targets,double tolerance,SnapLines& lines,bool horizontal=true,bool vertical=true){
    lines={};offset={std::round(offset.x),std::round(offset.y)};if(!origin||origin->empty())return offset;
    auto box=origin->mask->bounds;double left=box.left+origin->offsetX+offset.x,right=box.right+origin->offsetX+offset.x,top=box.top+origin->offsetY+offset.y,bottom=box.bottom+origin->offsetY+offset.y;
    auto x=horizontal?transformSnapShift({left,(left+right)/2,right},targets.xs,tolerance):std::pair<double,std::optional<double>>{},y=vertical?transformSnapShift({top,(top+bottom)/2,bottom},targets.ys,tolerance):std::pair<double,std::optional<double>>{};
    lines={x.second,y.second};return {offset.x+x.first,offset.y+y.first};
}
}
