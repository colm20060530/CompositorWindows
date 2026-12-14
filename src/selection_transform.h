// EditorSession.swift groupTransformMembers/Box, LayerTransform.following,
// and LayerFlip.swift. MIT, Wonder Assembly LLC. Included inside namespace comp.
std::vector<int> selectionTransformMembers(const Document& d,const std::set<std::string>& selected){
    std::vector<int> result;
    for(const auto& e:layerEntries(d)){
        const auto& l=d.layers[e.index];if(!e.visible||l.isGroup||!l.image)continue;
        std::string current=l.id;
        for(int depth=0;depth<64&&!current.empty();++depth){
            if(selected.count(current)){result.push_back(e.index);break;}
            int index=layerIndex(d,current);if(index<0)break;current=d.layers[index].parentID;
        }
    }return result;
}
std::optional<Layer> selectionTransformBox(const Document& d,const std::set<std::string>& selected){
    auto members=selectionTransformMembers(d,selected);if(members.empty())return {};
    double minX=1e30,minY=1e30,maxX=-1e30,maxY=-1e30;
    for(int i:members)for(double u:{0.,1.})for(double v:{0.,1.}){auto p=pointAt(d.layers[i],u,v);minX=std::min(minX,p.x);maxX=std::max(maxX,p.x);minY=std::min(minY,p.y);maxY=std::max(maxY,p.y);}
    Layer box;box.x=minX;box.y=minY;box.width=std::max(1.,maxX-minX);box.height=std::max(1.,maxY-minY);return box;
}
void transformSelection(Document& d,const std::set<std::string>& selected,const Layer& oldBox,const Layer& newBox){
    auto validBox=[](const Layer& b){return std::isfinite(b.x)&&std::isfinite(b.y)&&std::isfinite(b.width)&&std::isfinite(b.height)&&std::isfinite(b.rotation)&&b.width>=.01&&b.height>=.01&&b.width<=1000000&&b.height<=1000000&&std::abs(b.x)<=1000000&&std::abs(b.y)<=1000000&&std::abs(b.rotation)<=360000;};
    if(!validBox(oldBox)||!validBox(newBox))throw std::runtime_error("Invalid layer transform or opacity.");
    Document next=d;for(int i:selectionTransformMembers(d,selected)){auto moved=followingTransform(d.layers[i],oldBox,newBox);setLayerPlacement(next.layers[i],moved);}validate(next);d=std::move(next);
}
void flipSelection(Document& d,const std::set<std::string>& selected,bool horizontal){
    auto box=selectionTransformBox(d,selected);if(!box)return;
    double axis=horizontal?box->x+box->width/2:box->y+box->height/2;Document next=d;
    for(int i:selectionTransformMembers(d,selected)){auto l=d.layers[i];if(horizontal){l.flipX=!l.flipX;l.x=2*axis-l.x-l.width;}else{l.flipY=!l.flipY;l.y=2*axis-l.y-l.height;}l.rotation=-l.rotation;setLayerPlacement(next.layers[i],l);}validate(next);d=std::move(next);
}
