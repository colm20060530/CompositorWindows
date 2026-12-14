#pragma once
#include "gradient_ops.h"
namespace comp {
// MIT Compositor SelectionEdits.fillSelection and BrushStroke.paintCanvas.
// Reuse the bounded source-grid expansion and selection coverage used by the
// gradient tool; a solid gradient is constant at every document coordinate.
inline std::optional<Document> fillSelectionCanvas(const Document& document,bool mask,Pixel color,const std::atomic<bool>* cancel=nullptr){
    levelsCancelled(cancel);if(!canGradient(document,mask))return {};
    SelectionBox area{0,0,document.width,document.height};
    if(document.pixelSelection){auto b=document.pixelSelection->coverageBounds();area={std::max(0,b.left),std::max(0,b.top),std::min(document.width,b.right),std::min(document.height,b.bottom)};}
    if(area.empty())return {};
    auto raster=prepareGradient(document,mask,cancel,area);
    GradientSettings settings;settings.style=GradientStyle::ForegroundBackground;
    settings.foreground=settings.background={{color.r/255.,color.g/255.,color.b/255.}};
    auto result=gradientFrame(*raster,settings,{0,0},{1,0},cancel,false);
    if(result.image==raster->original.image&&result.mask==raster->original.mask)return {};
    Document next=document;next.layers[next.active]=std::move(result);validate(next);return next;
}
}
