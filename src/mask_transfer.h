#pragma once
#include "layer_groups.h"
namespace comp {
// LayerMask.swift canCopyMask/copyMask (Wonder Assembly LLC, MIT).
// Keep the immutable gray asset and its document placement; never stretch a
// copied mask over the receiving layer's differently sized pixel grid.
inline bool canCopyLayerMask(const Document& d,const std::string& source,const std::string& target){
    int from=layerIndex(d,source),to=layerIndex(d,target);
    return from>=0&&to>=0&&from!=to&&d.layers[from].mask&&!d.layers[to].isGroup;
}
inline bool copyLayerMask(Document& d,const std::string& source,const std::string& target){
    if(!canCopyLayerMask(d,source,target))return false;
    const auto& from=d.layers[layerIndex(d,source)];auto& to=d.layers[layerIndex(d,target)];
    to.mask=from.mask;to.maskEnabled=from.maskEnabled;to.maskLinked=from.maskLinked;
    to.maskPlacement=static_cast<Placement>(maskTransform(from));
    d.active=layerIndex(d,target);return true;
}
}
