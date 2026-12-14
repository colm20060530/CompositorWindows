// Translation of Document/LayerMerge.swift and Filters.swift PixelFilter.trimmed.
// MIT, Copyright (c) 2026 Wonder Assembly LLC. Included in namespace comp.
struct LayerMergePlan {
    std::set<std::string> removed;
    int anchor=0;
    std::wstring name;
    std::string parent;
};
static std::optional<LayerMergePlan> layerMergePlan(const Document& d,const std::set<std::string>& selected){
    if(d.active<0||d.active>=int(d.layers.size()))return {};
    const auto& active=d.layers[d.active];LayerMergePlan plan;
    plan.anchor=d.active;plan.parent=active.parentID;
    std::set<std::string> valid;for(const auto& l:d.layers)if(selected.count(l.id))valid.insert(l.id);
    if(valid.size()>1){
        plan.removed=valid;bool hasPixels=false;
        for(int i=0;i<int(d.layers.size());++i){
            for(const auto& id:valid)if(descendantOf(d,i,id)){plan.removed.insert(d.layers[i].id);break;}
            if(valid.count(d.layers[i].id)){plan.anchor=i;plan.name=d.layers[i].name;plan.parent=d.layers[i].parentID;}
        }
        for(const auto& l:d.layers)if(plan.removed.count(l.id)&&!l.isGroup)hasPixels=true;
        // Upstream rejects an invalid resulting hierarchy. Disable the same
        // ancestor/child placement up front rather than producing a dangling parent.
        if(!hasPixels||plan.removed.count(plan.parent))return {};
    }else if(active.isGroup){
        bool hasPixels=false;plan.name=active.name;plan.removed.insert(active.id);
        for(int i=0;i<int(d.layers.size());++i)if(descendantOf(d,i,active.id)){
            plan.removed.insert(d.layers[i].id);hasPixels|=!d.layers[i].isGroup;
        }
        if(!hasPixels)return {};
    }else{
        int below=d.active-1;while(below>=0&&d.layers[below].parentID!=active.parentID)--below;
        if(below<0||d.layers[below].isGroup)return {};
        plan.name=d.layers[below].name;plan.removed={d.layers[below].id,active.id};
    }
    return plan;
}
bool canMergeLayers(const Document& d,const std::set<std::string>& selected){return layerMergePlan(d,selected).has_value();}
bool mergeLayers(Document& d,const std::set<std::string>& selected){
    auto plan=layerMergePlan(d,selected);if(!plan)return false;validate(d);
    Document subset=d;subset.layers.clear();subset.active=-1;
    for(auto l:d.layers)if(plan->removed.count(l.id)){
        if(!plan->removed.count(l.parentID))l.parentID.clear();
        if(!plan->removed.count(l.maskSourceID))l.maskSourceID.clear();
        subset.layers.push_back(std::move(l));
    }
    auto raster=composite(subset);
    int left=d.width,top=d.height,right=0,bottom=0;
    for(int y=0;y<d.height;++y)for(int x=0;x<d.width;++x)if(raster.at(x,y).a){
        left=std::min(left,x);top=std::min(top,y);right=std::max(right,x+1);bottom=std::max(bottom,y+1);
    }
    // PixelFilter.trimmed retains the full canvas when it has no alpha content.
    if(right<=left||bottom<=top){left=top=0;right=d.width;bottom=d.height;}
    Layer merged;merged.id=newID();merged.name=plan->name;merged.parentID=plan->parent;
    merged.x=left;merged.y=top;merged.width=right-left;merged.height=bottom-top;
    merged.image=std::make_shared<Image>(right-left,bottom-top);
    for(int y=top;y<bottom;++y)std::copy(raster.pixels.begin()+size_t(y)*d.width+left,
        raster.pixels.begin()+size_t(y)*d.width+right,merged.image->pixels.begin()+size_t(y-top)*(right-left));
    Document next=d;next.layers.clear();int insertion=0;
    for(int i=0;i<int(d.layers.size());++i)if(!plan->removed.count(d.layers[i].id)){
        auto l=d.layers[i];if(plan->removed.count(l.maskSourceID))l.maskSourceID=merged.id;
        if(i<plan->anchor)++insertion;next.layers.push_back(std::move(l));
    }
    next.layers.insert(next.layers.begin()+insertion,std::move(merged));next.active=insertion;
    validate(next);d=std::move(next);return true;
}
