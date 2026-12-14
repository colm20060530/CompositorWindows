#pragma once
#include "transform_snap.h"
namespace comp {
// MIT Compositor Document/Guides.swift: preview until release, guide UUIDs and
// positions survive undo/save. Rulers use CanvasRulers.majorStep's nice steps.
struct GuideEdit {
    Document before;CanvasGuide guide;bool isNew=false;
    GuideEdit(const Document& d,CanvasGuide g,bool creating):before(d),guide(std::move(g)),isNew(creating){validate(d);validateGuides({guide});if(isNew&&d.guides.size()>=1000)throw std::runtime_error("A document can contain at most 1000 guides.");}
    std::vector<CanvasGuide> preview()const{auto guides=before.guides;auto found=std::find_if(guides.begin(),guides.end(),[&](const CanvasGuide& g){return g.id==guide.id;});if(found!=guides.end())*found=guide;else if(isNew)guides.push_back(guide);return guides;}
    std::optional<Document> finished(bool erase)const{
        auto d=before;auto found=std::find_if(d.guides.begin(),d.guides.end(),[&](const CanvasGuide& g){return g.id==guide.id;});
        if(erase){if(isNew||found==d.guides.end())return {};d.guides.erase(found);}
        else if(isNew)d.guides.push_back(guide);
        else {if(found==d.guides.end()||*found==guide)return {};*found=guide;}
        validate(d);return d;
    }
};
inline std::optional<size_t> hitCanvasGuide(const std::vector<CanvasGuide>& guides,TransformPoint point,double tolerance){
    std::optional<size_t> best;double distance=tolerance;
    if(!std::isfinite(point.x)||!std::isfinite(point.y)||!std::isfinite(tolerance)||tolerance<0)return {};
    for(size_t i=0;i<guides.size();++i){auto& g=guides[i];double delta=std::abs((g.axis==GuideAxis::Vertical?point.x:point.y)-g.position);if(delta<=tolerance&&(!best||delta<distance)){best=i;distance=delta;}}
    return best;
}
inline double snappedGuidePosition(const Document& d,double position,GuideAxis axis,const std::string& excluding,const SnapPreferences& preference,bool visible,double tolerance,bool showsGrid=false,LayoutGrid grid={}){
    if(!preference.enabled)return position;std::vector<double> targets;
    if(preference.grid&&showsGrid)targets=grid.lines(axis==GuideAxis::Vertical?d.width:d.height);
    if(preference.guides&&visible)for(const auto& g:d.guides)if(g.axis==axis&&g.id!=excluding)targets.push_back(g.position);
    double length=axis==GuideAxis::Vertical?d.width:d.height;if(preference.bounds)targets.insert(targets.end(),{0,length/2,length});
    if(preference.layers){auto layerPreference=preference;layerPreference.bounds=layerPreference.guides=layerPreference.grid=false;auto layerTargets=transformSnapTargets(d,{},layerPreference);auto& values=axis==GuideAxis::Vertical?layerTargets.xs:layerTargets.ys;targets.insert(targets.end(),values.begin(),values.end());}
    auto shift=transformSnapShift({position,position,position},targets,tolerance);return position+shift.first;
}
inline double rulerMajorStep(double pointsPerPixel){
    double target=70/std::max(pointsPerPixel,.0001);for(double value:{1.,2.,5.,10.,20.,25.,50.,100.,200.,250.,500.,1000.,2000.,2500.,5000.,10000.,20000.,25000.})if(value>=target)return value;return 50000;
}
}
