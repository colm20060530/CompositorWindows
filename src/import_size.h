#pragma once
#include "core.h"
namespace comp {
// Windows UX extension. Upstream EditorSession.insert uses original dimensions.
// Keep the decoded pixels intact: fitting changes only the layer transform.
enum class ImportSize {FitCanvas,Original};
inline bool validImportSize(ImportSize mode){return mode==ImportSize::FitCanvas||mode==ImportSize::Original;}
inline Placement importedPlacement(int imageWidth,int imageHeight,int canvasWidth,int canvasHeight,ImportSize mode){
    checkSize(imageWidth,imageHeight);checkSize(canvasWidth,canvasHeight);
    if(!validImportSize(mode))throw std::runtime_error("Invalid import size mode.");
    double scale=mode==ImportSize::FitCanvas?std::min({1.,double(canvasWidth)/imageWidth,double(canvasHeight)/imageHeight}):1.;
    Placement p;p.width=imageWidth*scale;p.height=imageHeight*scale;p.x=(canvasWidth-p.width)/2;p.y=(canvasHeight-p.height)/2;
    return p;
}
inline Layer importedImageLayer(std::shared_ptr<Image> image,const std::wstring& name,int canvasWidth,int canvasHeight,ImportSize mode,std::optional<std::pair<double,double>> point={}){
    if(!image)throw std::runtime_error("Invalid imported image.");
    checkSize(image->width,image->height);
    if(image->pixels.size()!=size_t(image->width)*image->height)throw std::runtime_error("Invalid imported image.");
    Layer layer;static_cast<Placement&>(layer)=importedPlacement(image->width,image->height,canvasWidth,canvasHeight,mode);
    if(point){if(!std::isfinite(point->first)||!std::isfinite(point->second))throw std::runtime_error("Invalid import position.");layer.x=std::floor(point->first-layer.width/2);layer.y=std::floor(point->second-layer.height/2);}
    layer.id=newID();layer.name=name;layer.image=std::move(image);return layer;
}
}
