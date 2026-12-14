#pragma once
#include "core.h"
#include "layer_groups.h"
#include "floating_transform.h"
#include "floating_distort.h"
#include <array>
namespace comp {
// MIT Compositor Document/LayerTransform.swift (TransformDrag) and
// Rendering/TransformOverlay.swift. No raster resampling during layer edits.
inline constexpr std::array<TransformPoint,8> TransformHandles{{{0,0},{.5,0},{1,0},{1,.5},{1,1},{.5,1},{0,1},{0,.5}}};
inline TransformPoint transformPoint(const Placement& p,TransformPoint unit){
    double a=p.rotation*3.141592653589793/180,c=std::cos(a),s=std::sin(a),x=(unit.x-.5)*p.width,y=(unit.y-.5)*p.height;
    return {p.x+p.width/2+x*c-y*s,p.y+p.height/2+x*s+y*c};
}
inline bool validHandlePlacement(const Placement& p){
    return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.width)&&std::isfinite(p.height)&&std::isfinite(p.rotation)&&
        std::abs(p.x)<=1000000&&std::abs(p.y)<=1000000&&p.width>=1&&p.height>=1&&p.width<=300000&&p.height<=300000&&std::abs(p.rotation)<=360000;
}
enum class TransformMode {Move,Resize,Rotate};
struct TransformDrag {
    Placement original;TransformPoint start;TransformMode mode=TransformMode::Move;int handle=0;
    Placement updated(TransformPoint point,bool lockRatio,bool shift,bool alt=false)const{
        if(!std::isfinite(point.x)||!std::isfinite(point.y))return original;
        if(point.x==start.x&&point.y==start.y)return original;
        auto result=original;double a=original.rotation*3.141592653589793/180,c=std::cos(a),s=std::sin(a);
        if(mode==TransformMode::Move){double dx=point.x-start.x,dy=point.y-start.y;if(shift){if(std::abs(dx)>=std::abs(dy))dy=0;else dx=0;}result.x+=dx;result.y+=dy;}
        else if(mode==TransformMode::Rotate){auto center=transformPoint(original,{.5,.5});result.rotation+=(std::atan2(point.y-center.y,point.x-center.x)-std::atan2(start.y-center.y,start.x-center.x))*180/3.141592653589793;if(shift)result.rotation=std::round(result.rotation/15)*15;}
        else {
            if(handle<0||handle>=8)return original;
            auto unit=TransformHandles[handle];TransformPoint anchorUnit=alt?TransformPoint{.5,.5}:TransformPoint{1-unit.x,1-unit.y};
            auto anchor=transformPoint(original,anchorUnit),initial=transformPoint(original,unit);
            double dx=initial.x+point.x-start.x-anchor.x,dy=initial.y+point.y-start.y-anchor.y,span=alt?2:1;
            double localX=(dx*c+dy*s)*span,localY=(-dx*s+dy*c)*span,sx=unit.x*2-1,sy=unit.y*2-1;
            double rawWidth=sx==0?original.width:localX*sx,rawHeight=sy==0?original.height:localY*sy;
            bool mirrorX=rawWidth<0,mirrorY=rawHeight<0;double width=std::max(1.,std::abs(rawWidth)),height=std::max(1.,std::abs(rawHeight));
            if(lockRatio!=shift){double factor;
                if(sx==0)factor=height/original.height;else if(sy==0)factor=width/original.width;
                else factor=std::max(1/std::min(original.width,original.height),(localX*sx*original.width+localY*sy*original.height)/(original.width*original.width+original.height*original.height));
                width=original.width*factor;height=original.height*factor;
            }
            result.width=width;result.height=height;if(mirrorX)result.flipX=!result.flipX;if(mirrorY)result.flipY=!result.flipY;
            double ox=(.5-anchorUnit.x)*width*(mirrorX?-1:1),oy=(.5-anchorUnit.y)*height*(mirrorY?-1:1);
            result.x=anchor.x+ox*c-oy*s-width/2;result.y=anchor.y+ox*s+oy*c-height/2;
        }
        return validHandlePlacement(result)?result:original;
    }
};
inline Placement roundedHandlePlacement(Placement p){p.x=std::round(p.x);p.y=std::round(p.y);p.width=std::max(1.,std::round(p.width));p.height=std::max(1.,std::round(p.height));p.rotation=std::round(p.rotation);return p;}
struct TransformGeometry {
    std::array<TransformPoint,8> handles;TransformPoint rotation;bool showsRotation=true;
    TransformGeometry(const Placement& p,double zoom,double ox,double oy,double dpi=1){
        for(size_t i=0;i<handles.size();++i){auto q=transformPoint(p,TransformHandles[i]);handles[i]={ox+q.x*zoom,oy+q.y*zoom};}
        double a=p.rotation*3.141592653589793/180;rotation={handles[1].x+std::sin(a)*28*dpi,handles[1].y-std::cos(a)*28*dpi};
    }
    TransformGeometry(const DistortQuad& q,double zoom,double ox,double oy):showsRotation(false){
        for(int i=0;i<4;++i){auto a=q[i],b=q[(i+1)%4];handles[size_t(i*2)]={ox+a.x*zoom,oy+a.y*zoom};handles[size_t(i*2+1)]={ox+(a.x+b.x)*.5*zoom,oy+(a.y+b.y)*.5*zoom};}rotation=handles[1];
    }
    std::optional<std::pair<TransformMode,int>> hit(TransformPoint point,double radius=10)const{
        auto closeToPoint=[&](TransformPoint q){return std::hypot(point.x-q.x,point.y-q.y)<=radius;};
        if(showsRotation&&closeToPoint(rotation))return std::pair<TransformMode,int>{TransformMode::Rotate,0};
        for(int i=0;i<8;++i)if(closeToPoint(handles[i]))return std::pair<TransformMode,int>{TransformMode::Resize,i};
        for(int i=0;i<8;i+=2){auto a=handles[i],b=handles[(i+2)%8];double dx=b.x-a.x,dy=b.y-a.y,length=dx*dx+dy*dy;if(!length)continue;double t=((point.x-a.x)*dx+(point.y-a.y)*dy)/length;
            if(t>=0&&t<=1&&std::hypot(point.x-a.x-t*dx,point.y-a.y-t*dy)<=radius)return std::pair<TransformMode,int>{TransformMode::Resize,i+1};}
        return {};
    }
};
enum class HandleTargetKind {Layer,Mask,Group};
struct HandleTarget {HandleTargetKind kind=HandleTargetKind::Layer;Placement placement;std::vector<int> members;};
// EditorSession.groupTransformMembers/Box; linked masks transform the layer,
// independently selected masks transform their placement alone.
inline std::optional<HandleTarget> handleTarget(const Document& d,bool mask=false,const std::set<std::string>& selected={}){
    if(d.active<0||d.active>=int(d.layers.size()))return {};const auto& l=d.layers[d.active];
    std::set<std::string> roots;
    if(selected.empty())roots.insert(l.id);else for(const auto& id:selected)if(layerIndex(d,id)>=0)roots.insert(id);
    if(roots.empty())return {};
    if(roots.size()>1||l.isGroup){
        auto box=selectionTransformBox(d,roots);if(!box)return {};
        return HandleTarget{HandleTargetKind::Group,*box,selectionTransformMembers(d,roots)};
    }
    if(!roots.count(l.id)||l.isGroup||!l.image||mask&&!l.mask)return {};
    bool visible=false;for(const auto& e:layerEntries(d))if(e.index==d.active){visible=e.visible;break;}if(!visible)return {};
    bool independent=mask&&!l.maskLinked;
    return HandleTarget{independent?HandleTargetKind::Mask:HandleTargetKind::Layer,independent?static_cast<Placement>(maskTransform(l)):static_cast<Placement>(l),{d.active}};
}
inline bool canHandleTransform(const Document& d,bool mask=false,const std::set<std::string>& selected={}){return handleTarget(d,mask,selected).has_value();}
struct LayerHandleEdit {
    std::shared_ptr<const FloatingTransform> floating;
    Document before;Placement original,draft;bool persistent=false,fromFields=false;uint64_t token=0;
    HandleTargetKind kind=HandleTargetKind::Layer;std::vector<int> members;
    std::optional<TransformDrag> drag;TransformPoint pointer;bool changedByPointer=false,pendingDuplicate=false;
    std::optional<DistortQuad> corners,dragCorners;
    std::optional<Document> duplicateBefore;std::optional<LayerSelection> duplicateSelection;std::map<std::string,std::string> duplicateIDs;
    explicit LayerHandleEdit(const Document& d,bool keep,uint64_t id,bool mask=false,const std::set<std::string>& selected={}):before(d),persistent(keep),token(id){
        auto target=handleTarget(d,mask,selected);if(!target)throw std::runtime_error("No visible transform target.");
        kind=target->kind;members=std::move(target->members);original=draft=target->placement;
    }
    Document preview()const{
        auto next=before;if(corners){validateCorners();return next;}if(sameTransform(original,draft))return next;
        if(floating)floatingpixels::extent(*floating,draft);
        if(kind==HandleTargetKind::Mask)setMaskPlacement(next.layers[next.active],draft);
        else if(kind==HandleTargetKind::Layer)setLayerPlacement(next.layers[next.active],draft);
        else {
            Layer oldBox,newBox;static_cast<Placement&>(oldBox)=original;static_cast<Placement&>(newBox)=draft;
            // Freeze membership and original poses for the entire transaction.
            // Every preview follows the initial box, never the previous frame.
            for(int index:members){auto moved=followingTransform(before.layers[index],oldBox,newBox);setLayerPlacement(next.layers[index],moved);}
        }
        validate(next);return next;
    }
    bool distorted()const{return corners&&(!sameTransform(original,draft)||!(*corners==distort::corners(original)));}
    void beginDistort(){if(kind!=HandleTargetKind::Mask)for(int i:members)if(!before.layers[i].image||before.layers[i].adjustment||before.layers[i].isGroup)throw std::runtime_error("Unsupported distortion target.");if(!corners){corners=distort::corners(draft);persistent=true;fromFields=false;}}
    std::pair<Placement,DistortQuad> distortTarget(int index)const{
        if(!corners)throw std::runtime_error("No distortion draft.");if(kind!=HandleTargetKind::Group)return {draft,*corners};auto transform=distort::following(before.layers[index],original,draft);return {transform,distort::carried(transform,draft,*corners)};
    }
    void validateCorners()const{
        if(!corners)return;if(!distort::usable(*corners))throw std::runtime_error("Invalid distortion target.");
        if(floating){validateFloatingDistort(*floating,*corners);return;}
        uint64_t total=0;for(size_t i=0;i<before.layers.size();++i){const auto& l=before.layers[i];bool target=std::find(members.begin(),members.end(),int(i))!=members.end();if(!target){if(l.image)total+=l.image->pixels.size();if(l.mask)total+=l.mask->pixels.size();continue;}
            auto t=distortTarget(int(i));auto b=distort::bounds(t.second);uint64_t size=uint64_t(b.right-b.left)*(b.bottom-b.top);
            if(kind==HandleTargetKind::Mask){total+=l.image->pixels.size();total+=l.mask->pixels.size()==1?1:size;}
            else{total+=size;if(l.mask){if(l.mask->pixels.size()==1)++total;else if(l.maskLinked&&!l.maskPlacement)total+=size;else if(l.maskLinked){auto p=distort::following(*l.maskPlacement,l,t.first);auto mq=distort::carried(p,t.first,t.second);if(distort::convex(mq)){auto mb=distort::bounds(mq);total+=uint64_t(mb.right-mb.left)*(mb.bottom-mb.top);}else total+=l.mask->pixels.size();}else total+=l.mask->pixels.size();}}
        }if(total>MaxSourcePixels)throw std::runtime_error("Distortion exceeds the source image budget.");
    }
    Document raster(int limit=0,const std::atomic<bool>* cancel=nullptr)const{
        imageOperationCancelled(cancel);validateCorners();if(!distorted())return floating?floating->original:before;if(floating)return mergedFloatingDistort(*floating,draft,*corners,cancel);auto next=before;
        for(int index:members){imageOperationCancelled(cancel);const auto& source=before.layers[index];auto target=distortTarget(index);
            if(kind==HandleTargetKind::Mask){auto mask=distort::warpMask(source.mask,draft,target.second,maskBackground(*source.mask),limit,cancel);next.layers[index].mask=std::move(mask.image);setMaskPlacement(next.layers[index],mask.placement);}
            else next.layers[index]=distort::layer(source,target.first,target.second,limit,cancel);
        }validate(next);return next;
    }
};
// EditorSession.beginDuplicateTransform / SelectionClipboard. Copy selected
// roots once, including hidden descendants; transform only visible members.
inline LayerHandleEdit duplicateHandleEdit(const Document& d,uint64_t token,const std::set<std::string>& selected,const std::wstring& suffix){
    if(!canHandleTransform(d,false,selected))throw std::runtime_error("No visible transform target.");
    auto copy=d;std::map<std::string,std::string> ids;auto roots=selected;if(roots.empty())roots.insert(d.layers[d.active].id);
    auto copied=duplicateSelectedLayers(copy,roots,suffix,&ids);LayerHandleEdit edit(copy,false,token,false,copied.ids);
    edit.duplicateBefore=d;edit.duplicateSelection=std::move(copied);edit.duplicateIDs=std::move(ids);return edit;
}
}
