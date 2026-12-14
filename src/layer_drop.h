// NativeLayerList.swift draggedLayers/place/validateDrop; LayerGroups.swift placeLayer;
// SelectionClipboard.swift duplicateLayer. MIT, Copyright 2026 Wonder Assembly LLC.
// Included in namespace comp, after layer_batch.h.
std::vector<std::string> draggedLayerRoots(const Document& d,const std::set<std::string>& selected){
    std::vector<std::string> roots;
    for(const auto& e:layerEntries(d,true)){const auto& l=d.layers[e.index];if(!selected.count(l.id))continue;
        bool carried=false;for(const auto& id:selected)if(descendantOf(d,e.index,id)){carried=true;break;}
        if(!carried)roots.push_back(l.id);
    }return roots;
}
std::optional<LayerDropTarget> layerDropTarget(const Document& d,const std::vector<LayerEntry>& rows,int row,bool intoFolder){
    if(row<0||row>int(rows.size()))return {};
    if(row==int(rows.size())){if(intoFolder)return {};return LayerDropTarget{{},{},true,false};}
    int i=rows[row].index;if(i<0||i>=int(d.layers.size()))return {};const auto& l=d.layers[i];
    if(intoFolder){if(!l.isGroup)return {};return LayerDropTarget{l.id,{},false,true};}
    return LayerDropTarget{l.parentID,l.id,false,false};
}
bool canDropLayers(const Document& d,const std::set<std::string>& selected,const LayerDropTarget& target,bool copying){
    auto roots=draggedLayerRoots(d,selected);if(roots.empty())return false;
    int parent=layerIndex(d,target.parent),above=layerIndex(d,target.above);
    if(!target.parent.empty()&&(parent<0||!d.layers[parent].isGroup))return false;
    if(!target.above.empty()&&(above<0||d.layers[above].parentID!=target.parent))return false;
    for(const auto& id:roots){
        if(target.parent==id||(parent>=0&&descendantOf(d,parent,id)))return false;
        if(!copying&&(target.above==id||(above>=0&&descendantOf(d,above,id))))return false;
    }
    if(copying&&d.layers.size()+selectedSubtrees(d,std::set<std::string>(roots.begin(),roots.end())).size()>256)return false;
    return true;
}
LayerSelection dropLayers(Document& d,const std::set<std::string>& selected,const LayerDropTarget& target,bool copying,const std::wstring& suffix,std::map<std::string,std::string>* copiedIDs){
    validate(d);if(!canDropLayers(d,selected,target,copying))return {};
    auto roots=draggedLayerRoots(d,selected),order=roots;if(target.intoFolder)std::reverse(order.begin(),order.end());
    Document next=d;std::map<std::string,std::string> copied;LayerSelection result;
    for(const auto& id:order){auto moving=id;
        if(copying){std::map<std::string,std::string> mapping;auto selection=duplicateSelectedLayers(next,{id},suffix,&mapping);moving=selection.primary;copied.insert(mapping.begin(),mapping.end());}
        if(!placeLayer(next,layerIndex(next,moving),target.parent,target.above,target.atBottom))return {};
        // Upstream duplicateLayer selects its copy; a multi-copy leaves the last copy selected.
        if(copying)result={{moving},moving,moving};
    }
    if(!copying){
        bool changed=next.layers.size()!=d.layers.size();
        for(size_t i=0;!changed&&i<d.layers.size();++i)changed=next.layers[i].id!=d.layers[i].id||next.layers[i].parentID!=d.layers[i].parentID||next.layers[i].maskSourceID!=d.layers[i].maskSourceID;
        if(!changed)return {};
        result={std::set<std::string>(roots.begin(),roots.end()),roots.front(),roots.front()};next.active=layerIndex(next,result.primary);
    }
    validate(next);d=std::move(next);if(copiedIDs)*copiedIDs=std::move(copied);return result;
}
