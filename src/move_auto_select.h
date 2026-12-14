#pragma once
#include "transform_handles.h"
namespace comp {
// EditorCanvas.transformPressLayer / LayerTransform.contains, MIT Compositor.
inline bool moveContains(const Placement& p,TransformPoint q){
    double a=p.rotation*3.141592653589793/180,x=q.x-p.x-p.width/2,y=q.y-p.y-p.height/2;
    return std::abs(x*std::cos(a)+y*std::sin(a))<=p.width/2&&std::abs(-x*std::sin(a)+y*std::cos(a))<=p.height/2;
}
struct MovePressTarget {int index=-1;bool picked=false;};
inline std::optional<MovePressTarget> movePressTarget(const Document& d,const std::set<std::string>& selection,TransformPoint point,bool automatic,bool control,bool shift,bool mask=false,std::optional<Placement> draft={}){
    if(!std::isfinite(point.x)||!std::isfinite(point.y))return {};
    std::vector<int> drawn;for(const auto& entry:layerEntries(d))if(entry.visible&&!d.layers[entry.index].isGroup&&d.layers[entry.index].image)drawn.push_back(entry.index);
    int under=-1,underRank=-1,activeRank=-1;
    for(int rank=0;rank<int(drawn.size());++rank){int i=drawn[rank];if(i==d.active)activeRank=rank;if(moveContains(d.layers[i],point)){under=i;underRank=rank;}}
    bool picks=!draft.has_value(),effective=automatic!=control;
    if(control&&(shift||!automatic)&&picks&&under>=0)return MovePressTarget{under,true};
    std::set<std::string> roots;for(const auto& id:selection)if(layerIndex(d,id)>=0)roots.insert(id);
    bool valid=d.active>=0&&d.active<int(d.layers.size());if(roots.empty()&&valid)roots.insert(d.layers[d.active].id);
    if(valid&&(roots.size()>1||d.layers[d.active].isGroup)){
        auto box=selectionTransformBox(d,roots);if((draft&&moveContains(*draft,point))||(!draft&&box&&moveContains(*box,point))||!(picks&&effective)||under<0)return MovePressTarget{d.active,false};
    }
    if(activeRank>=0){const auto& layer=d.layers[d.active];Placement pose=draft.value_or(mask&&layer.mask&&!layer.maskLinked?static_cast<Placement>(maskTransform(layer)):static_cast<Placement>(layer));
        if(moveContains(pose,point)){if(picks&&effective&&under>=0&&under!=d.active&&underRank>activeRank)return MovePressTarget{under,true};return MovePressTarget{d.active,false};}}
    if(picks&&effective&&under>=0)return MovePressTarget{under,true};
    if(activeRank>=0)return MovePressTarget{d.active,false};return {};
}
// LayerGroups.extendSelection: keep the final selected layer; choose a stable
// visible panel-order primary when removing the current primary on Windows.
inline void selectMoveTarget(Document& d,LayerSelection& selected,int index,bool extend){
    if(index<0||index>=int(d.layers.size()))return;normalizeSelection(d,selected);auto id=d.layers[index].id;
    if(!extend){selected.ids={id};selected.primary=selected.anchor=id;d.active=index;return;}
    if(selected.ids.count(id)&&selected.ids.size()>1){selected.ids.erase(id);if(selected.primary==id){for(const auto& entry:layerEntries(d,true))if(selected.ids.count(d.layers[entry.index].id)){selected.primary=d.layers[entry.index].id;break;}}}
    else {selected.ids.insert(id);selected.primary=id;}
    selected.anchor=id;d.active=layerIndex(d,selected.primary);
}
}
