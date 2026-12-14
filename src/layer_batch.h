// Translated from SelectionClipboard.swift copiedLayerIDs/duplicateLayers/insertCopy,
// and LiveLayerMask.swift deleteWithLiveMaskChoice/finishDeletingLayers.
// MIT, Copyright (c) 2026 Wonder Assembly LLC. Included in namespace comp.
static std::set<std::string> selectedSubtrees(const Document& d,const std::set<std::string>& selected){
    std::set<std::string> removed;
    for(int i=0;i<int(d.layers.size());++i){
        if(selected.count(d.layers[i].id)){removed.insert(d.layers[i].id);continue;}
        for(const auto& id:selected)if(descendantOf(d,i,id)){removed.insert(d.layers[i].id);break;}
    }
    return removed;
}
std::vector<int> clippingDependentsOfSelectionDeletion(const Document& d,const std::set<std::string>& selected){
    auto removed=selectedSubtrees(d,selected);std::vector<int> targets;
    for(int i=0;i<int(d.layers.size());++i)if(!removed.count(d.layers[i].id)&&removed.count(d.layers[i].maskSourceID))targets.push_back(i);
    return targets;
}
bool deleteSelectedLayers(Document& d,const std::set<std::string>& selected,bool bake){
    validate(d);auto removed=selectedSubtrees(d,selected);if(removed.empty())return false;
    // Bake every surviving direct dependent from the same, still intact snapshot.
    std::map<std::string,std::shared_ptr<Image>> baked;
    for(int i:clippingDependentsOfSelectionDeletion(d,selected))if(bake)baked[d.layers[i].id]=bakeClipping(d,i);
    Document next=d;std::vector<std::string> ordered;
    for(const auto& l:d.layers)if(selected.count(l.id))ordered.push_back(l.id);
    // Preserve upstream's active fallback while deleting in original document order.
    for(const auto& id:ordered){
        int index=layerIndex(next,id);if(index<0)continue;
        auto subtree=selectedSubtrees(next,{id});auto active=next.active>=0?next.layers[next.active].id:std::string{};
        next.layers.erase(std::remove_if(next.layers.begin(),next.layers.end(),[&](const Layer& l){return subtree.count(l.id)!=0;}),next.layers.end());
        next.active=subtree.count(active)?std::min(index,int(next.layers.size())-1):layerIndex(next,active);
    }
    for(auto& l:next.layers)if(removed.count(l.maskSourceID)){l.maskSourceID.clear();auto asset=baked.find(l.id);if(asset!=baked.end())l.image=asset->second;}
    validate(next);d=std::move(next);return true;
}
LayerSelection duplicateSelectedLayers(Document& d,const std::set<std::string>& selected,const std::wstring& suffix,std::map<std::string,std::string>* copiedIDs){
    validate(d);std::vector<std::string> roots;
    for(int i=0;i<int(d.layers.size());++i)if(selected.count(d.layers[i].id)){
        bool nested=false;for(const auto& id:selected)if(descendantOf(d,i,id)){nested=true;break;}
        if(!nested)roots.push_back(d.layers[i].id);
    }
    if(roots.empty())return {};
    Document next=d;auto active=d.active>=0?d.layers[d.active].id:std::string{};
    std::map<std::string,std::string> rootsToCopies,allCopies;
    for(const auto& root:roots){
        int index=layerIndex(next,root);auto included=selectedSubtrees(next,{root});
        std::vector<Layer> copies;std::map<std::string,std::string> mapping;
        for(const auto& l:next.layers)if(included.count(l.id)){copies.push_back(l);mapping[l.id]=newID();}
        for(auto& l:copies){auto original=l.id;l.id=mapping.at(original);if(mapping.count(l.parentID))l.parentID=mapping.at(l.parentID);if(mapping.count(l.maskSourceID))l.maskSourceID=mapping.at(l.maskSourceID);if(original==root)l.name+=suffix;}
        rootsToCopies[root]=mapping.at(root);allCopies.insert(mapping.begin(),mapping.end());
        next.layers.insert(next.layers.begin()+index+1,copies.begin(),copies.end());
    }
    if(roots.size()>1){
        std::vector<std::string> originals;
        for(const auto& row:layerEntries(next,true))if(rootsToCopies.count(next.layers[row.index].id))originals.push_back(next.layers[row.index].id);
        const auto top=originals.front();const auto parent=next.layers[layerIndex(next,top)].parentID;auto below=top;
        for(auto it=originals.rbegin();it!=originals.rend();++it){auto copy=rootsToCopies.at(*it);if(!placeLayer(next,layerIndex(next,copy),parent,below))throw std::runtime_error("Invalid layer hierarchy.");below=copy;}
    }
    LayerSelection result;
    for(const auto& entry:rootsToCopies)result.ids.insert(entry.second);
    result.primary=rootsToCopies.count(active)?rootsToCopies.at(active):rootsToCopies.at(roots.front());result.anchor=result.primary;
    next.active=layerIndex(next,result.primary);validate(next);
    d=std::move(next);if(copiedIDs)*copiedIDs=std::move(allCopies);return result;
}
