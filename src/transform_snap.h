#pragma once
#include "transform_handles.h"
#include "grid_ops.h"
namespace comp {
// MIT Compositor: LayerTransform.TransformSnap, Crop.snappedMove /
// snappedResizePoint, and Guides.alignmentSnapTargets. Coordinates are pixels.
struct SnapPreferences {bool enabled=true,layers=true,bounds=true,guides=true,grid=false;};
struct SnapLines {
    std::optional<double> x,y;
    bool operator==(const SnapLines& other)const{return x==other.x&&y==other.y;}
};
struct SnapTargets {std::vector<double> xs,ys;};
struct SnapBox {double left,top,right,bottom;};
inline SnapBox transformSnapBox(const Placement& p){
    auto a=transformPoint(p,{0,0});SnapBox box{a.x,a.y,a.x,a.y};
    for(auto unit:std::array<TransformPoint,3>{{{1,0},{1,1},{0,1}}}){auto q=transformPoint(p,unit);box.left=std::min(box.left,q.x);box.right=std::max(box.right,q.x);box.top=std::min(box.top,q.y);box.bottom=std::max(box.bottom,q.y);}
    return box;
}
inline SnapTargets transformSnapTargets(const Document& d,const std::vector<int>& moving,const SnapPreferences& preference,bool showsGuides=true,bool showsGrid=false,LayoutGrid grid={},bool includeCenters=true){
    SnapTargets targets;if(!preference.enabled)return targets;
    if(preference.bounds){targets.xs={0,double(d.width)};targets.ys={0,double(d.height)};if(includeCenters){targets.xs.push_back(d.width/2.);targets.ys.push_back(d.height/2.);}}
    if(preference.layers)for(const auto& entry:layerEntries(d)){
        const auto& l=d.layers[entry.index];if(!entry.visible||l.isGroup||!l.image||std::find(moving.begin(),moving.end(),entry.index)!=moving.end())continue;
        auto box=transformSnapBox(l);targets.xs.push_back(std::round(box.left));if(includeCenters)targets.xs.push_back(std::round((box.left+box.right)/2));targets.xs.push_back(std::round(box.right));targets.ys.push_back(std::round(box.top));if(includeCenters)targets.ys.push_back(std::round((box.top+box.bottom)/2));targets.ys.push_back(std::round(box.bottom));
    }
    if(preference.grid&&showsGrid){auto xs=grid.lines(d.width),ys=grid.lines(d.height);targets.xs.insert(targets.xs.end(),xs.begin(),xs.end());targets.ys.insert(targets.ys.end(),ys.begin(),ys.end());}
    if(preference.guides&&showsGuides)for(const auto& g:d.guides)(g.axis==GuideAxis::Vertical?targets.xs:targets.ys).push_back(g.position);
    return targets;
}
inline std::pair<double,std::optional<double>> transformSnapShift(const std::array<double,3>& guides,const std::vector<double>& targets,double tolerance){
    double best=0;std::optional<double> target;
    if(!std::isfinite(tolerance)||tolerance<0)return {0,{}};
    for(double guide:guides)for(double line:targets){double delta=line-guide;if(!std::isfinite(delta)||std::abs(delta)>tolerance||target&&std::abs(best)<=std::abs(delta))continue;best=delta;target=line;}
    return {best,target};
}
inline Placement snappedTransformMove(Placement draft,const SnapTargets& targets,double tolerance,SnapLines& lines){
    auto box=transformSnapBox(draft);auto x=transformSnapShift({box.left,(box.left+box.right)/2,box.right},targets.xs,tolerance),y=transformSnapShift({box.top,(box.top+box.bottom)/2,box.bottom},targets.ys,tolerance);
    lines={x.second,y.second};draft.x+=x.first;draft.y+=y.first;return draft;
}
inline TransformPoint snappedTransformResize(TransformPoint point,const TransformDrag& drag,bool ratio,bool shift,bool alt,const SnapTargets& targets,double tolerance,SnapLines& lines){
    lines={};if(drag.mode!=TransformMode::Resize||drag.original.rotation!=0||drag.handle<0||drag.handle>=8||!std::isfinite(tolerance)||tolerance<0)return point;
    auto unit=TransformHandles[drag.handle],grab=transformPoint(drag.original,unit);TransformPoint at{grab.x+point.x-drag.start.x,grab.y+point.y-drag.start.y};
    auto update=[&](TransformPoint q){return drag.updated(q,ratio,shift,alt);};
    auto edge=[&](const Placement& p,bool horizontal){double lo=horizontal?p.x:p.y,hi=lo+(horizontal?p.width:p.height),q=horizontal?at.x:at.y;return std::abs(lo-q)<=std::abs(hi-q)?lo:hi;};
    auto nearest=[&](double value,const std::vector<double>& values)->std::optional<double>{std::optional<double> best;for(double candidate:values)if(std::isfinite(candidate)&&std::abs(candidate-value)<=tolerance&&(!best||std::abs(candidate-value)<std::abs(*best-value)))best=candidate;return best;};
    auto draft=update(point);auto x=unit.x!=.5?nearest(edge(draft,true),targets.xs):std::optional<double>{},y=unit.y!=.5?nearest(edge(draft,false),targets.ys):std::optional<double>{};
    if(ratio!=shift&&x&&y){if(std::abs(*x-edge(draft,true))<=std::abs(*y-edge(draft,false)))y.reset();else x.reset();}
    auto result=point;auto nudge=[&](bool horizontal,std::optional<double> target){if(!target)return;double before=edge(update(result),horizontal);auto nudged=result;if(horizontal)nudged.x+=1;else nudged.y+=1;double perPixel=edge(update(nudged),horizontal)-before;if(std::abs(perPixel)<=.01)return;double delta=(*target-before)/perPixel;if(horizontal)result.x+=delta;else result.y+=delta;};
    nudge(true,x);nudge(false,y);lines={x,y};return result;
}
}
