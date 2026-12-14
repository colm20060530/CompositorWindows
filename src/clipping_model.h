// Translation of LiveLayerMask.swift / LiveMaskGraph, MIT Wonder Assembly LLC.
// Included by layer_groups.cpp in namespace comp.
void validateClipping(const Document& d){
    for(const auto& layer:d.layers){std::set<std::string> path;auto current=layer.id;
        while(!current.empty()){int i=layerIndex(d,current);if(i<0||path.size()>=256||!path.insert(current).second)throw std::runtime_error("Invalid clipping mask graph.");
            const auto& l=d.layers[i];if(!l.maskSourceID.empty()){int source=layerIndex(d,l.maskSourceID);if(l.isGroup||source<0||d.layers[source].isGroup||d.layers[source].adjustment)throw std::runtime_error("Invalid clipping mask graph.");}current=l.maskSourceID;}}
}
bool canLinkClipping(const Document& d,int source,int target){
    if(source<0||target<0||source>=int(d.layers.size())||target>=int(d.layers.size())||source==target||d.layers[source].isGroup||d.layers[source].adjustment||d.layers[target].isGroup)return false;
    Document next=d;next.layers[target].maskSourceID=d.layers[source].id;try{validateClipping(next);return true;}catch(...){return false;}
}
static std::vector<int> clippingSiblings(const Document& d,int target){std::vector<int> result;for(int i=0;i<int(d.layers.size());++i)if(d.layers[i].parentID==d.layers[target].parentID)result.push_back(i);return result;}
bool canToggleClipping(const Document& d,int target){
    if(target<0||target>=int(d.layers.size())||d.layers[target].isGroup)return false;
    if(!d.layers[target].maskSourceID.empty())return true;
    auto siblings=clippingSiblings(d,target);auto it=std::find(siblings.begin(),siblings.end(),target);if(it==siblings.begin())return false;
    const auto& below=d.layers[*(it-1)];return !below.isGroup&&canLinkClipping(d,layerIndex(d,below.maskSourceID.empty()?below.id:below.maskSourceID),target);
}
bool toggleClipping(Document& d,int target){
    if(!canToggleClipping(d,target))return false;auto siblings=clippingSiblings(d,target);auto it=std::find(siblings.begin(),siblings.end(),target);auto source=d.layers[target].maskSourceID;
    if(source.empty()){const auto& below=d.layers[*(it-1)];d.layers[target].maskSourceID=below.maskSourceID.empty()?below.id:below.maskSourceID;}
    else for(;it!=siblings.end();++it){auto& l=d.layers[*it];if(*it!=target&&l.maskSourceID!=source)break;l.maskSourceID.clear();}return true;
}
void adoptClipping(Document& d,const std::string& id){
    int index=layerIndex(d,id);if(index<0||d.layers[index].isGroup)return;auto siblings=clippingSiblings(d,index);auto it=std::find(siblings.begin(),siblings.end(),index);if(it==siblings.begin()||it+1==siblings.end())return;
    auto source=d.layers[*(it+1)].maskSourceID;const auto& below=d.layers[*(it-1)];if(!source.empty()&&source!=id&&(below.id==source||below.maskSourceID==source))d.layers[index].maskSourceID=source;
}
void releaseDetachedClipping(Document& d){
    std::unordered_map<std::string,std::string> bases;std::vector<int> released;
    for(int i=0;i<int(d.layers.size());++i){const auto& l=d.layers[i];auto& base=bases[l.parentID];if(!l.maskSourceID.empty()){if(l.maskSourceID!=base){released.push_back(i);base=l.id;}}else base=l.isGroup?std::string{}:l.id;}
    for(int i:released)d.layers[i].maskSourceID.clear();
}
std::vector<int> clippingDependentsOfDeletion(const Document& d,int root){
    std::vector<int> result;if(root<0||root>=int(d.layers.size()))return result;std::set<std::string> removed;
    for(int i=0;i<int(d.layers.size());++i)if(i==root||descendantOf(d,i,d.layers[root].id))removed.insert(d.layers[i].id);
    for(int i=0;i<int(d.layers.size());++i)if(!removed.count(d.layers[i].id)&&removed.count(d.layers[i].maskSourceID))result.push_back(i);return result;
}
