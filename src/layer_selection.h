// LayerGroups.swift selectLayers/groupSelectedLayers and NativeLayerList.swift.
// MIT, Copyright (c) 2026 Wonder Assembly LLC. Included in namespace comp.
void normalizeSelection(const Document& d,LayerSelection& s){
    auto active=d.active>=0&&d.active<int(d.layers.size())?d.layers[d.active].id:std::string{};
    if(s.primary!=active){s.ids.clear();s.primary=active;s.anchor=active;if(!active.empty())s.ids.insert(active);}
    for(auto it=s.ids.begin();it!=s.ids.end();)if(layerIndex(d,*it)<0)it=s.ids.erase(it);else ++it;
    if(!active.empty())s.ids.insert(active);if(layerIndex(d,s.anchor)<0)s.anchor=active;
}
void selectLayerRow(Document& d,LayerSelection& s,const std::vector<LayerEntry>& rows,int row,bool control,bool shift,bool context){
    if(row<0||row>=int(rows.size()))return;normalizeSelection(d,s);auto id=d.layers[rows[row].index].id;
    if(context&&s.ids.count(id)){s.primary=id;d.active=rows[row].index;return;}
    if(shift&&!context){
        int anchor=row;for(int i=0;i<int(rows.size());++i)if(d.layers[rows[i].index].id==s.anchor){anchor=i;break;}
        if(!control)s.ids.clear();for(int i=std::min(row,anchor);i<=std::max(row,anchor);++i)s.ids.insert(d.layers[rows[i].index].id);
        s.primary=id;if(s.anchor.empty())s.anchor=id;
    }else if(control&&!context){
        if(!s.ids.erase(id)){s.ids.insert(id);s.primary=id;}
        else if(s.primary==id){s.primary.clear();for(const auto& e:rows)if(s.ids.count(d.layers[e.index].id)){s.primary=d.layers[e.index].id;break;}}
        s.anchor=id;
    }else{s.ids={id};s.primary=id;s.anchor=id;}
    d.active=layerIndex(d,s.primary);
}
void selectAllLayerRows(Document& d,LayerSelection& s,const std::vector<LayerEntry>& rows){
    normalizeSelection(d,s);s.ids.clear();for(const auto& e:rows)s.ids.insert(d.layers[e.index].id);
    if(!s.ids.count(s.primary))s.primary=rows.empty()?std::string{}:d.layers[rows.front().index].id;
    s.anchor=s.primary;d.active=layerIndex(d,s.primary);
}
bool groupSelectedLayers(Document& d,const std::set<std::string>& selected,const std::wstring& name){
    validate(d);std::set<std::string> valid;for(const auto& l:d.layers)if(selected.count(l.id))valid.insert(l.id);
    if(valid.empty())return false;
    auto ancestors=[&](const std::string& id){std::vector<std::string> result;auto p=d.layers[layerIndex(d,id)].parentID;while(!p.empty()){result.push_back(p);p=d.layers[layerIndex(d,p)].parentID;}result.push_back({});return result;};
    std::set<std::string> roots;for(const auto& id:valid){bool nested=false;for(const auto& p:ancestors(id))nested|=valid.count(p)!=0;if(!nested)roots.insert(id);}
    std::vector<std::string> ordered;for(const auto& e:layerEntries(d))if(roots.count(d.layers[e.index].id))ordered.push_back(d.layers[e.index].id);
    std::string parent;for(const auto& candidate:ancestors(ordered.front())){bool common=true;for(const auto& id:ordered){auto a=ancestors(id);common&=std::find(a.begin(),a.end(),candidate)!=a.end();}if(common){parent=candidate;break;}}
    std::set<std::string> branches;for(auto id:ordered){auto p=d.layers[layerIndex(d,id)].parentID;while(p!=parent&&!p.empty()){id=p;p=d.layers[layerIndex(d,id)].parentID;}branches.insert(id);}
    int highest=-1;for(int i=0;i<int(d.layers.size());++i)if(branches.count(d.layers[i].id))highest=i;
    int insertion=0;for(int i=0;i<=highest;++i)if(!roots.count(d.layers[i].id))++insertion;
    Layer group;group.id=newID();group.name=name;group.isGroup=true;group.parentID=parent;group.width=d.width;group.height=d.height;
    Document next=d;next.layers.clear();for(const auto& l:d.layers)if(!roots.count(l.id))next.layers.push_back(l);
    next.layers.insert(next.layers.begin()+insertion,group);
    for(const auto& id:ordered){auto child=d.layers[layerIndex(d,id)];child.parentID=group.id;next.layers.push_back(std::move(child));}
    next.active=layerIndex(next,group.id);validate(next);d=std::move(next);return true;
}
