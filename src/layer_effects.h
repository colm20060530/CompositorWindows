#pragma once
#include "core.h"
// Translated from Document/LayerEffects.swift, MIT, Wonder Assembly LLC (2026).
namespace comp {
enum class EffectKind {Stroke,Shadow,Overlay,InnerShadow,OuterGlow,InnerGlow};
inline const wchar_t* effectTitle(EffectKind k){static const wchar_t* names[]={L"Stroke",L"Drop Shadow",L"Color Overlay",L"Inner Shadow",L"Outer Glow",L"Inner Glow"};return names[int(k)];}
inline const char* effectKey(int i){static const char* names[]={"stroke","shadow","colorOverlay","innerShadow","outerGlow","innerGlow"};return names[i];}
struct LayerEffect {
    bool enabled=true,inside=false;double size=4,opacity=1,angle=90,distance=20,blur=20;std::array<double,3> color{0,0,0};
    bool operator==(const LayerEffect& b)const{return enabled==b.enabled&&inside==b.inside&&size==b.size&&opacity==b.opacity&&angle==b.angle&&distance==b.distance&&blur==b.blur&&color==b.color;}
};
inline LayerEffect defaultEffect(EffectKind k){LayerEffect e;if(k==EffectKind::Shadow)e.opacity=.5;if(k==EffectKind::InnerShadow){e.opacity=.5;e.distance=e.blur=10;}if(k==EffectKind::OuterGlow||k==EffectKind::InnerGlow){e.size=k==EffectKind::OuterGlow?20:10;e.opacity=.75;e.color={1,1,1};}return e;}
struct LayerEffects {
    std::array<std::optional<LayerEffect>,6> items;
    bool operator==(const LayerEffects& b)const{for(int i=0;i<6;++i){if(bool(items[i])!=bool(b.items[i]))return false;if(!items[i])continue;auto& a=*items[i];auto& v=*b.items[i];if(a.enabled!=v.enabled||a.opacity!=v.opacity||a.color!=v.color)return false;if((i==0||i>=4)&&a.size!=v.size)return false;if(i==0&&a.inside!=v.inside)return false;if((i==1||i==3)&&(a.angle!=v.angle||a.distance!=v.distance||a.blur!=v.blur))return false;}return true;}
    bool empty()const{return std::none_of(items.begin(),items.end(),[](const auto& v){return bool(v);});}
    bool visible()const{for(int i=0;i<6;++i)if(items[i]&&items[i]->enabled)return true;return false;}
    bool valid()const{auto range=[](double v,double lo,double hi){return std::isfinite(v)&&v>=lo&&v<=hi;};for(int i=0;i<6;++i)if(auto& e=items[i]){if(!range(e->opacity,0,1))return false;for(double v:e->color)if(!range(v,0,1))return false;if((i==0||i>=4)&&!range(e->size,0,500))return false;if((i==1||i==3)&&(!range(e->angle,-360,360)||!range(e->distance,0,5000)||!range(e->blur,0,500)))return false;}return true;}
    int margin()const{double m=0;for(int i=0;i<6;++i)if(auto& e=items[i])if(e->enabled){if(i==0&&!e->inside)m=std::max(m,e->size);if(i==1)m=std::max(m,e->distance+e->blur*3);if(i==4)m=std::max(m,e->size*3);}return int(std::ceil(m))+2;}
};
inline bool canStyleLayer(const Layer& l){return !l.isGroup&&!l.adjustment&&bool(l.image);}
// Canvas-only bounded preview; project/export retain original assets/settings.
Layer dragLayerEffects(const Layer& source,uint64_t revision);
Layer previewLayerEffects(const Layer& source,uint64_t revision,double zoom,int sideLimit=1024);
inline void validateEffects(const Layer& l){if(!l.effects)return;if(!canStyleLayer(l)||!l.effects->valid())throw std::runtime_error("Invalid layer effects or non-image target.");if(l.effects->visible()){int m=l.effects->margin();checkSize(l.image->width+2*m,l.image->height+2*m);}}
}
