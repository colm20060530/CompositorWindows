#pragma once
#include "layer_groups.h"
#include "layer_effects.h"
// LayerEffects.swift and NativeLayerList.swift, MIT, Wonder Assembly LLC (2026).
// Native list items are separate, short rows: Win32 rejects item heights >255.
namespace comp {
struct EffectSelection {std::string layerID;EffectKind kind=EffectKind::Stroke;};
struct EffectListItem {int layerRow=0;std::optional<EffectKind> effect;std::string layerID;};
inline bool hasEffect(const Layer& l,EffectKind k){int i=int(k);return i>=0&&i<6&&l.effects&&l.effects->items[i].has_value();}
inline bool validEffectSelection(const Document& d,const std::optional<EffectSelection>& s){return s&&d.active>=0&&d.active<int(d.layers.size())&&d.layers[d.active].id==s->layerID&&hasEffect(d.layers[d.active],s->kind);}
inline std::vector<EffectListItem> effectListItems(const Document& d,const std::vector<LayerEntry>& rows){std::vector<EffectListItem> out;for(int r=0;r<int(rows.size());++r){const auto& l=d.layers[rows[r].index];out.push_back({r,{},l.id});for(int k=0;k<6;++k)if(hasEffect(l,EffectKind(k)))out.push_back({r,EffectKind(k),l.id});}return out;}
inline int effectListBodyIndex(const std::vector<EffectListItem>& items,int row){for(int i=0;i<int(items.size());++i)if(items[i].layerRow==row&&!items[i].effect)return i;return -1;}
inline bool canCopyEffect(const Document& d,const std::string& source,const std::string& target,EffectKind k){int a=layerIndex(d,source),b=layerIndex(d,target);return a>=0&&b>=0&&a!=b&&hasEffect(d.layers[a],k)&&canStyleLayer(d.layers[b]);}
inline bool setSingleEffect(Document& d,const std::string& id,EffectKind k,std::optional<LayerEffect> value){int i=layerIndex(d,id),n=int(k);if(i<0||n<0||n>=6||!canStyleLayer(d.layers[i]))return false;auto effects=d.layers[i].effects?*d.layers[i].effects:LayerEffects{};auto before=effects;effects.items[n]=value;if(effects==before)return false;Layer candidate=d.layers[i];candidate.effects=effects.empty()?nullptr:std::make_shared<LayerEffects>(effects);validateEffects(candidate);d.layers[i].effects=candidate.effects;return true;}
inline bool copySingleEffect(Document& d,const std::string& source,const std::string& target,EffectKind k){if(!canCopyEffect(d,source,target,k))return false;return setSingleEffect(d,target,k,d.layers[layerIndex(d,source)].effects->items[int(k)]);}
inline bool toggleSingleEffect(Document& d,const std::string& id,EffectKind k){int i=layerIndex(d,id);if(i<0||!hasEffect(d.layers[i],k))return false;auto item=*d.layers[i].effects->items[int(k)];item.enabled=!item.enabled;return setSingleEffect(d,id,k,item);}
}
