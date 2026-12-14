#pragma once
#include "transform_handles.h"
#include <cwctype>
#include <cwchar>
namespace comp {
// MIT TransformInspector.swift / LayerTransform.swift / LayerAppearanceControls.swift.
enum class InspectorField {X,Y,Width,Height,Scale,Angle,Opacity};
inline std::optional<double> inspectorNumber(std::wstring text,bool percent=false){
    while(!text.empty()&&std::iswspace(text.front()))text.erase(text.begin());
    while(!text.empty()&&std::iswspace(text.back()))text.pop_back();
    if(percent&&!text.empty()&&text.back()==L'%'){text.pop_back();while(!text.empty()&&std::iswspace(text.back()))text.pop_back();}
    if(text.empty())return {};wchar_t* end=nullptr;auto value=std::wcstod(text.c_str(),&end);
    if(end!=text.c_str()+text.size()||!std::isfinite(value))return {};return value;
}
inline double inspectorValue(const Placement& p,InspectorField field,double pixelWidth){
    switch(field){case InspectorField::X:return p.x;case InspectorField::Y:return p.y;case InspectorField::Width:return p.width;case InspectorField::Height:return p.height;case InspectorField::Scale:return p.width/std::max(1.,pixelWidth)*100;case InspectorField::Angle:return p.rotation;default:return 0;}
}
inline std::optional<Placement> inspectorPlacement(Placement p,InspectorField field,double value,bool ratio,double pixelWidth,double pixelHeight,bool scrub=false){
    if(!std::isfinite(value)||!std::isfinite(pixelWidth)||!std::isfinite(pixelHeight)||pixelWidth<=0||pixelHeight<=0)return {};
    switch(field){
    case InspectorField::X:p.x=scrub?std::clamp(value,-30000.,30000.):value;break;
    case InspectorField::Y:p.y=scrub?std::clamp(value,-30000.,30000.):value;break;
    case InspectorField::Width:{if(scrub)value=std::clamp(value,1.,30000.);if(value<1)return {};if(ratio)p.height*=value/p.width;p.width=value;break;}
    case InspectorField::Height:{if(scrub)value=std::clamp(value,1.,30000.);if(value<1)return {};if(ratio)p.width*=value/p.height;p.height=value;break;}
    case InspectorField::Angle:p.rotation=std::fmod(scrub?std::clamp(value,-360.,360.):value,360.);break;
    case InspectorField::Scale:{if(scrub)value=std::clamp(value,.1,30000.);if(value<=0)return {};auto cx=p.x+p.width/2,cy=p.y+p.height/2;p.width=pixelWidth*value/100;p.height=pixelHeight*value/100;p.x=cx-p.width/2;p.y=cy-p.height/2;break;}
    default:return {};
    }
    if(!validHandlePlacement(p))return {};return p;
}
}
