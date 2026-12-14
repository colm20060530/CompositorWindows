#include "layer_groups.h"
#include <unordered_map>
#include <functional>
#include <map>
namespace comp {
int layerIndex(const Document& d,const std::string& id){if(id.empty())return -1;for(int i=0;i<int(d.layers.size());++i)if(d.layers[i].id==id)return i;return -1;}
void validateHierarchy(const Document& d){
    std::unordered_map<std::string,int> byID;
    for(int i=0;i<int(d.layers.size());++i){const auto& l=d.layers[i];if(l.id.empty()||!byID.emplace(l.id,i).second||(l.isGroup&&(l.image||l.blend!=Blend::Normal)))throw std::runtime_error("Invalid layer hierarchy.");}
    for(const auto& l:d.layers){std::set<std::string> seen{l.id};auto parent=l.parentID;int depth=0;
        while(!parent.empty()){auto it=byID.find(parent);if(++depth>64||!seen.insert(parent).second||it==byID.end()||!d.layers[it->second].isGroup)throw std::runtime_error("Invalid layer hierarchy.");parent=d.layers[it->second].parentID;}
        if(l.isGroup&&depth>=64)throw std::runtime_error("Invalid layer hierarchy.");
    }
}
std::vector<LayerEntry> layerEntries(const Document& d,bool topFirst,const std::set<std::string>& collapsed){
    validateHierarchy(d);std::unordered_map<std::string,std::vector<int>> children;
    for(int i=0;i<int(d.layers.size());++i)children[d.layers[i].parentID].push_back(i);
    std::vector<LayerEntry> result;
    std::function<void(const std::string&,int,bool,double)> visit=[&](const std::string& parent,int depth,bool visible,double opacity){
        auto found=children.find(parent);if(found==children.end())return;
        const auto& siblings=found->second;
        for(size_t j=0;j<siblings.size();++j){int i=siblings[topFirst?siblings.size()-1-j:j];const auto& l=d.layers[i];bool shown=visible&&l.visible;double effective=opacity*l.opacity;
            result.push_back({i,depth,shown,effective});if(l.isGroup&&!collapsed.count(l.id))visit(l.id,depth+1,shown,effective);
        }
    };visit({},0,true,1);return result;
}
bool descendantOf(const Document& d,int index,const std::string& ancestor){
    if(index<0||index>=int(d.layers.size())||ancestor.empty())return false;
    auto parent=d.layers[index].parentID;for(int depth=0;!parent.empty()&&depth<64;++depth){if(parent==ancestor)return true;int p=layerIndex(d,parent);if(p<0)return false;parent=d.layers[p].parentID;}return false;
}
#include "clipping_model.h"
#include "layer_merge.h"
#include "layer_selection.h"
void insertLayer(Document& d,Layer layer){
    int position=int(d.layers.size());if(d.active>=0&&d.active<int(d.layers.size())){const auto& active=d.layers[d.active];layer.parentID=active.isGroup?active.id:active.parentID;position=d.active+1;}
    d.layers.insert(d.layers.begin()+position,std::move(layer));d.active=position;
}
void addGroup(Document& d,const std::wstring& name,bool wrapActive){
    Layer group;group.id=newID();group.name=name;group.isGroup=true;group.width=d.width;group.height=d.height;
    if(wrapActive&&d.active>=0&&d.active<int(d.layers.size())){
        int index=d.active;group.parentID=d.layers[index].parentID;d.layers[index].parentID=group.id;
        d.layers.insert(d.layers.begin()+index,std::move(group));d.active=index;
    }else insertLayer(d,std::move(group));releaseDetachedClipping(d);validate(d);
}
void ungroup(Document& d){
    if(d.active<0||!d.layers[d.active].isGroup)return;Layer group=d.layers[d.active];std::vector<Layer> children,next;
    for(auto l:d.layers)if(l.parentID==group.id){l.parentID=group.parentID;children.push_back(std::move(l));}
    int spot=-1;for(const auto& l:d.layers){if(l.id==group.id){spot=int(next.size());next.insert(next.end(),children.begin(),children.end());}else if(l.parentID!=group.id)next.push_back(l);}
    d.layers=std::move(next);d.active=children.empty()?std::min(spot,int(d.layers.size())-1):layerIndex(d,children.front().id);releaseDetachedClipping(d);validate(d);
}
bool placeLayer(Document& d,int index,const std::string& parent,const std::string& above,bool atBottom){
    if(index<0||index>=int(d.layers.size()))return false;
    auto moving=d.layers[index];int p=layerIndex(d,parent);
    if(!parent.empty()&&(p<0||!d.layers[p].isGroup||parent==moving.id||descendantOf(d,p,moving.id)))return false;
    if(above==moving.id)return false;
    if(!above.empty()){int a=layerIndex(d,above);if(a<0||d.layers[a].parentID!=parent)return false;}
    Document next=d;next.layers.erase(next.layers.begin()+index);moving.parentID=parent;
    int insertion=above.empty()?(atBottom?0:int(next.layers.size())):layerIndex(next,above)+1;
    next.layers.insert(next.layers.begin()+insertion,std::move(moving));next.active=insertion;
    adoptClipping(next,next.layers[insertion].id);releaseDetachedClipping(next);validate(next);d=std::move(next);return true;
}
bool moveSibling(Document& d,int step){
    if(d.active<0)return false;std::vector<int> siblings;int selected=-1;
    for(int i=0;i<int(d.layers.size());++i)if(d.layers[i].parentID==d.layers[d.active].parentID){if(i==d.active)selected=int(siblings.size());siblings.push_back(i);}
    int target=selected+step;if(target<0||target>=int(siblings.size()))return false;
    int other=siblings[target];std::swap(d.layers[d.active],d.layers[other]);d.active=other;adoptClipping(d,d.layers[other].id);releaseDetachedClipping(d);return true;
}
void deleteSubtree(Document& d,bool bake){
    if(d.active<0)return;auto dependents=clippingDependentsOfDeletion(d,d.active);std::map<int,std::shared_ptr<Image>> baked;if(bake)for(int i:dependents)baked[i]=bakeClipping(d,i);
    for(int i:dependents){d.layers[i].maskSourceID.clear();if(baked.count(i))d.layers[i].image=baked[i];}
    auto id=d.layers[d.active].id;std::vector<Layer> next;
    for(int i=0;i<int(d.layers.size());++i)if(d.layers[i].id!=id&&!descendantOf(d,i,id))next.push_back(d.layers[i]);
    d.layers=std::move(next);d.active=std::min(d.active,int(d.layers.size())-1);validate(d);
}
void duplicateSubtree(Document& d,const std::wstring& suffix){
    if(d.active<0)return;const auto root=d.layers[d.active];std::unordered_map<std::string,std::string> ids;std::vector<Layer> copies;
    for(const auto& e:layerEntries(d)){const auto& l=d.layers[e.index];if(l.id==root.id||descendantOf(d,e.index,root.id)){ids[l.id]=newID();copies.push_back(l);}}
    for(auto& l:copies){l.id=ids.at(l.id);if(ids.count(l.parentID))l.parentID=ids.at(l.parentID);if(ids.count(l.maskSourceID))l.maskSourceID=ids.at(l.maskSourceID);}
    copies.front().name+=suffix;int insertion=d.active+1;d.layers.insert(d.layers.begin()+insertion,copies.begin(),copies.end());d.active=insertion;validate(d);
}
#include "layer_batch.h"
#include "layer_drop.h"
// EditorSession.swift groupTransformMembers / groupTransformBox: only visible
// pixel descendants participate; folder records and hidden children stay put.
std::vector<int> groupTransformMembers(const Document& d,int group){
    std::vector<int> result;if(group<0||group>=int(d.layers.size())||!d.layers[group].isGroup)return result;
    for(auto e:layerEntries(d))if(e.visible&&d.layers[e.index].image&&!d.layers[e.index].isGroup&&descendantOf(d,e.index,d.layers[group].id))result.push_back(e.index);return result;
}
struct Point {double x,y;};
static Point pointAt(const Layer& l,double u,double v){
    if(l.flipX)u=1-u;if(l.flipY)v=1-v;double x=(u-.5)*l.width,y=(v-.5)*l.height,a=l.rotation*3.141592653589793/180;
    return {l.x+l.width/2+x*std::cos(a)-y*std::sin(a),l.y+l.height/2+x*std::sin(a)+y*std::cos(a)};
}
std::optional<Layer> groupTransformBox(const Document& d,int group){
    auto members=groupTransformMembers(d,group);if(members.empty())return {};
    double minX=1e30,minY=1e30,maxX=-1e30,maxY=-1e30;
    for(int i:members)for(double u:{0.,1.})for(double v:{0.,1.}){auto p=pointAt(d.layers[i],u,v);minX=std::min(minX,p.x);maxX=std::max(maxX,p.x);minY=std::min(minY,p.y);maxY=std::max(maxY,p.y);}
    Layer box;box.x=minX;box.y=minY;box.width=std::max(1.,maxX-minX);box.height=std::max(1.,maxY-minY);return box;
}
// Direct translation of LayerTransform.following / placing, expressed with
// three affine basis points instead of CoreGraphics.CGAffineTransform.
Layer followingTransform(const Layer& l,const Layer& oldBox,const Layer& newBox){
    Layer result=l;
    if(oldBox.width==newBox.width&&oldBox.height==newBox.height&&oldBox.rotation==newBox.rotation&&oldBox.flipX==newBox.flipX&&oldBox.flipY==newBox.flipY){result.x+=newBox.x-oldBox.x;result.y+=newBox.y-oldBox.y;return result;}
    auto map=[&](Point p){double a=oldBox.rotation*3.141592653589793/180,dx=p.x-oldBox.x-oldBox.width/2,dy=p.y-oldBox.y-oldBox.height/2;
        double u=(std::cos(a)*dx+std::sin(a)*dy)/oldBox.width+.5,v=(-std::sin(a)*dx+std::cos(a)*dy)/oldBox.height+.5;
        if(oldBox.flipX)u=1-u;if(oldBox.flipY)v=1-v;return pointAt(newBox,u,v);};
    auto origin=map(pointAt(l,0,0)),right=map(pointAt(l,1,0)),bottom=map(pointAt(l,0,1)),middle=map(pointAt(l,.5,.5));
    double a=right.x-origin.x,b=right.y-origin.y,c=bottom.x-origin.x,d=bottom.y-origin.y,sign=l.flipX?-1.:1.;
    double angle=std::atan2(b*sign,a*sign),along=-c*std::sin(angle)+d*std::cos(angle),degrees=angle*180/3.141592653589793;
    result.width=std::hypot(a,b);result.height=std::abs(along);result.rotation=degrees+std::round((l.rotation-degrees)/360)*360;
    result.flipY=along<0;result.x=middle.x-result.width/2;result.y=middle.y-result.height/2;return result;
}
void transformGroup(Document& d,const Layer& oldBox,const Layer& newBox){
    if(!std::isfinite(newBox.x)||!std::isfinite(newBox.y)||!std::isfinite(newBox.width)||!std::isfinite(newBox.height)||!std::isfinite(newBox.rotation)||newBox.width<.01||newBox.height<.01||newBox.width>1000000||newBox.height>1000000||std::abs(newBox.x)>1000000||std::abs(newBox.y)>1000000||std::abs(newBox.rotation)>360000)throw std::runtime_error("Invalid layer transform or opacity.");
    for(int i:groupTransformMembers(d,d.active)){auto moved=followingTransform(d.layers[i],oldBox,newBox);setLayerPlacement(d.layers[i],moved);}validate(d);
}
void flipGroup(Document& d,bool horizontal){
    auto box=groupTransformBox(d,d.active);if(!box)return;double axis=horizontal?box->x+box->width/2:box->y+box->height/2;
    // LayerFlip.swift mirrored(horizontally:across:).
    for(int i:groupTransformMembers(d,d.active)){auto l=d.layers[i];if(horizontal){l.flipX=!l.flipX;l.x=2*axis-l.x-l.width;}else{l.flipY=!l.flipY;l.y=2*axis-l.y-l.height;}l.rotation=-l.rotation;setLayerPlacement(d.layers[i],l);}validate(d);
}
#include "selection_transform.h"
}
