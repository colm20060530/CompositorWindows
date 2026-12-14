#pragma once
#include "curves_ops.h"
#include "hue_ops.h"
#include "tonal_ops.h"
namespace comp {
// MIT Compositor LayerAdjustment.swift / AdjustmentEditing.swift. Metadata is
// immutable once attached, so ordinary document snapshots remain valid history.
enum class AdjustmentKind {Levels,Curves,Hue,Exposure,Invert,BlackWhite,ColorBalance,GradientMap,Grain,AddNoise,GaussianBlur,MotionBlur};
inline ToneKind adjustmentTone(AdjustmentKind k){switch(k){case AdjustmentKind::Exposure:return ToneKind::Exposure;case AdjustmentKind::BlackWhite:return ToneKind::BlackWhite;case AdjustmentKind::ColorBalance:return ToneKind::ColorBalance;case AdjustmentKind::GradientMap:return ToneKind::GradientMap;case AdjustmentKind::Grain:return ToneKind::Grain;case AdjustmentKind::AddNoise:return ToneKind::AddNoise;case AdjustmentKind::GaussianBlur:return ToneKind::GaussianBlur;case AdjustmentKind::MotionBlur:return ToneKind::MotionBlur;default:return ToneKind::None;}}
inline ToneSettings adjustmentDefaults(AdjustmentKind k){ToneSettings s(adjustmentTone(k));if(k==AdjustmentKind::GaussianBlur)s.values[0]=10;return s;}
inline bool spatialAdjustment(AdjustmentKind k){return k==AdjustmentKind::GaussianBlur||k==AdjustmentKind::MotionBlur;}
inline const char* adjustmentName(AdjustmentKind k){switch(k){case AdjustmentKind::Levels:return "Levels";case AdjustmentKind::Curves:return "Curves";case AdjustmentKind::Hue:return "Hue/Saturation";case AdjustmentKind::Exposure:return "Exposure";case AdjustmentKind::Invert:return "Invert";case AdjustmentKind::BlackWhite:return "Black & White";case AdjustmentKind::ColorBalance:return "Color Balance";case AdjustmentKind::GradientMap:return "Gradient Map";case AdjustmentKind::Grain:return "Grain";case AdjustmentKind::AddNoise:return "Add Noise";case AdjustmentKind::GaussianBlur:return "Gaussian Blur";case AdjustmentKind::MotionBlur:return "Motion Blur";default:return "Unsupported";}}
struct LayerAdjustment {
    AdjustmentKind kind=AdjustmentKind::Levels;
    LevelsSettings levels;CurvesSettings curves;HueSettings hue;ToneSettings tone;
    explicit LayerAdjustment(AdjustmentKind k=AdjustmentKind::Levels):kind(k),tone(adjustmentDefaults(k)){}
    bool editable()const{return kind!=AdjustmentKind::Invert;}
    bool valid()const{
        if(int(kind)<0||int(kind)>11||!curves.valid()||!hue.valid()||int(levels.channel)<0||int(levels.channel)>3||tone.kind!=adjustmentTone(kind)||tone.kind!=ToneKind::None&&!tone.valid())return false;
        for(auto r:levels.ranges)if(!(r==r.normalized()))return false;return true;
    }
    bool operator==(const LayerAdjustment& a)const{return kind==a.kind&&levels.channel==a.levels.channel&&levels.ranges==a.levels.ranges&&curves.channel==a.curves.channel&&curves.channels==a.curves.channels&&hue==a.hue&&tone==a.tone;}
    bool identity()const{return kind==AdjustmentKind::Levels?levels.identity():kind==AdjustmentKind::Curves?curves.identity():kind==AdjustmentKind::Hue?hue.identity():kind==AdjustmentKind::Invert?false:tone.identity();}
};
inline const wchar_t* adjustmentTitle(AdjustmentKind k){switch(k){case AdjustmentKind::Levels:return L"Levels";case AdjustmentKind::Curves:return L"Curves";case AdjustmentKind::Hue:return L"Hue/Saturation";default:return k==AdjustmentKind::Invert?L"Invert Adjustment":toneTitle(adjustmentTone(k));}}
inline Layer adjustmentLayer(const Document& d,AdjustmentKind kind){
    Layer l;l.id=newID();l.name=adjustmentTitle(kind);l.width=d.width;l.height=d.height;
    l.adjustment=std::make_shared<LayerAdjustment>(kind);return l;
}
inline Document adjustmentInput(Document d,int index){
    if(index<0||index>=int(d.layers.size())||!d.layers[index].adjustment)throw std::runtime_error("Select an adjustment layer.");
    bool underneath=true;for(auto row:layerEntries(d)){if(row.index==index)underneath=false;if(!underneath&&!d.layers[row.index].isGroup)d.layers[row.index].visible=false;}
    d.pixelSelection.reset();return d;
}
// Original C lookup kernels, prepared once per render, not once per pixel.
struct AdjustmentKernel {
    bool identity=true;AdjustmentKind kind;ToneSettings tone;std::array<float,768> table{};std::shared_ptr<const std::vector<float>> cube;std::array<float,9> weights{};std::array<uint8_t,768> gradient{};
    explicit AdjustmentKernel(const LayerAdjustment& a):identity(a.identity()),kind(a.kind),tone(a.tone){
        if(!a.valid())throw std::runtime_error("Invalid adjustment settings.");if(identity)return;
        if(a.kind==AdjustmentKind::Hue)cube=hueCube(a.hue);
        else if(a.kind==AdjustmentKind::Exposure)table=exposureTable(tone);
        else if(a.kind==AdjustmentKind::Levels||a.kind==AdjustmentKind::Curves)for(int c=0;c<3;++c)for(int x=0;x<256;++x)table[c*256+x]=float(a.kind==AdjustmentKind::Curves?a.curves.apply(x,3-c)/255.:a.levels.apply(x/255.,LevelsChannel(3-c)));
        else {for(int i=0;i<9;++i)weights[i]=float(tone.values[i]/100.);if(kind==AdjustmentKind::GradientMap)gradient=gradientTable(tone);}
    }
    Pixel apply(Pixel p,double originX=0,double originY=0)const{
        if(identity||!p.a)return p;
        if(spatialAdjustment(kind))throw std::runtime_error("Spatial adjustment requires a composite surface.");
        if(kind==AdjustmentKind::Invert){p.b=uint8_t(p.a-p.b);p.g=uint8_t(p.a-p.g);p.r=uint8_t(p.a-p.r);return p;}
        auto bytes=reinterpret_cast<uint8_t*>(&p);
        if(cube)cube_apply(bytes,1,cube->data(),33);
        else if(kind==AdjustmentKind::Levels||kind==AdjustmentKind::Curves||kind==AdjustmentKind::Exposure)levels_apply(bytes,1,table.data());
        else {std::swap(p.r,p.b);if(kind==AdjustmentKind::Grain)adjust_grain(bytes,1,1,4,tone.values[0],tone.values[1],tone.values[2],tone.seed,originX,originY,1);else if(kind==AdjustmentKind::AddNoise)noise_add_at(bytes,1,1,4,float(tone.values[0]),tone.gaussian?1:0,tone.option?1:0,tone.seed,int64_t(std::floor(originX)),int64_t(std::floor(originY)));else if(kind==AdjustmentKind::BlackWhite)adjust_black_white(bytes,1,1,4,weights.data(),tone.option?1:0,tone.values[6],tone.values[7]/100.);else if(kind==AdjustmentKind::ColorBalance)adjust_color_balance(bytes,1,1,4,weights.data(),weights.data()+3,weights.data()+6,tone.option?1:0);else adjust_gradient_map(bytes,1,1,4,gradient.data());std::swap(p.r,p.b);}return p;
    }
};
}
