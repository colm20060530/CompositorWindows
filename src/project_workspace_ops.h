#pragma once
#include "layer_groups.h"
#include <map>
namespace comp {
// Translation of ProjectWorkspace.copyLayers. Construct and validate off to
// the side; the caller owns the single target undo transaction.
inline LayerSelection copyProjectLayers(Document& target,const Document& source,const std::set<std::string>& selected,std::optional<std::pair<double,double>> point={},const std::atomic<bool>* cancel=nullptr){
    auto canceled=[&]{if(cancel&&cancel->load())throw std::runtime_error("Operation canceled.");};canceled();validate(source);validate(target);
    const auto roots=draggedLayerRoots(source,selected);if(roots.empty())return {};
    std::set<std::string> included;
    for(size_t i=0;i<source.layers.size();++i)for(const auto& root:roots)
        if(source.layers[i].id==root||descendantOf(source,int(i),root)){included.insert(source.layers[i].id);break;}
    Document next=target;std::vector<Layer> copied;std::map<std::string,std::string> ids;
    for(const auto& l:source.layers)if(included.count(l.id)){copied.push_back(l);ids[l.id]=newID();}
    // Preflight before expensive baking or detaching an asset.
    next=target;
    for(auto l:copied){l.id=ids.at(l.id);l.parentID=ids.count(l.parentID)?ids.at(l.parentID):"";l.maskSourceID=ids.count(l.maskSourceID)?ids.at(l.maskSourceID):"";next.layers.push_back(std::move(l));}
    validate(next);
    double ax=source.width/2.,ay=source.height/2.;
    auto root=std::find_if(source.layers.begin(),source.layers.end(),[&](const Layer& l){return std::find(roots.begin(),roots.end(),l.id)!=roots.end();});
    bool pictured=false;double left=0,top=0,right=0,bottom=0;
    for(const auto& l:copied)if(!l.isGroup){if(!pictured){left=l.x;top=l.y;right=l.x+l.width;bottom=l.y+l.height;pictured=true;}else{left=std::min(left,l.x);top=std::min(top,l.y);right=std::max(right,l.x+l.width);bottom=std::max(bottom,l.y+l.height);}}
    if(roots.size()==1||!pictured){if(root!=source.layers.end()){ax=root->x+root->width/2;ay=root->y+root->height/2;}}
    else {ax=(left+right)/2;ay=(top+bottom)/2;}
    const double dx=(point?point->first:target.width/2.)-ax,dy=(point?point->second:target.height/2.)-ay;
    next=target;
    for(auto l:copied){canceled();
        if(!l.maskSourceID.empty()&&!included.count(l.maskSourceID)){
            if(!l.adjustment){l.image=bakeClipping(source,layerIndex(source,l.id),cancel);l.shape.reset();}
            l.maskSourceID.clear();
        }
        // Raster assets follow the editor's existing copy-on-write contract;
        // both makeEditable and makeMaskEditable detach before mutation.
        l.id=ids.at(l.id);l.parentID=ids.count(l.parentID)?ids.at(l.parentID):"";
        l.maskSourceID=ids.count(l.maskSourceID)?ids.at(l.maskSourceID):"";
        l.x+=dx;l.y+=dy;if(l.maskPlacement){l.maskPlacement->x+=dx;l.maskPlacement->y+=dy;}
        next.layers.push_back(std::move(l));
    }
    LayerSelection selection;for(const auto& id:roots)selection.ids.insert(ids.at(id));
    next.active=layerIndex(next,ids.at(root->id));selection.primary=selection.anchor=ids.at(root->id);
    canceled();validate(next);target=std::move(next);return selection;
}
struct ProjectTabLayout {std::vector<size_t> visible,hidden;};
inline ProjectTabLayout projectTabLayout(const std::vector<int>& widths,int available,size_t active,int pill=88,int gap=6){
    ProjectTabLayout out;int used=0;for(size_t i=0;i<widths.size();++i){out.visible.push_back(i);used+=widths[i]+(i?gap:0);}
    if(used<=available||available<=0)return out;
    while(out.visible.size()>1&&used+pill+gap>available){auto i=out.visible.front();out.hidden.push_back(i);out.visible.erase(out.visible.begin());used-=widths[i]+gap;}
    if(std::find(out.hidden.begin(),out.hidden.end(),active)!=out.hidden.end()){
        out.hidden.erase(std::find(out.hidden.begin(),out.hidden.end(),active));
        used+=widths[active]-widths[out.visible.front()];out.hidden.push_back(out.visible.front());out.visible.front()=active;
        while(out.visible.size()>1&&used+pill+gap>available){auto i=out.visible[1];used-=widths[i]+gap;out.hidden.push_back(i);out.visible.erase(out.visible.begin()+1);}
        std::sort(out.hidden.begin(),out.hidden.end());
    }
    return out;
}
}
