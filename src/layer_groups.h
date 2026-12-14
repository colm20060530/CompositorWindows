#pragma once
#include "core.h"
#include <set>
#include <map>
#include <optional>
namespace comp {
// Ported from Compositor Document/LayerGroups.swift, MIT, Wonder Assembly LLC.
struct LayerEntry {int index=0,depth=0;bool visible=true;double opacity=1;};
void validateHierarchy(const Document& d);
void validateClipping(const Document& d);
bool canLinkClipping(const Document& d,int source,int target);
bool canToggleClipping(const Document& d,int target);
bool toggleClipping(Document& d,int target);
void adoptClipping(Document& d,const std::string& id);
void releaseDetachedClipping(Document& d);
std::vector<int> clippingDependentsOfDeletion(const Document& d,int root);
std::vector<LayerEntry> layerEntries(const Document& d,bool topFirst=false,const std::set<std::string>& collapsed={});
int layerIndex(const Document& d,const std::string& id);
bool descendantOf(const Document& d,int index,const std::string& ancestor);
void insertLayer(Document& d,Layer layer);
void addGroup(Document& d,const std::wstring& name,bool wrapActive=false);
void ungroup(Document& d);
bool placeLayer(Document& d,int index,const std::string& parent,const std::string& above={},bool atBottom=false);
bool moveSibling(Document& d,int step);
void deleteSubtree(Document& d,bool bake=false);
void duplicateSubtree(Document& d,const std::wstring& suffix);
// LayerMerge.swift: single selection merges down; a folder merges its subtree.
bool canMergeLayers(const Document& d,const std::set<std::string>& selected={});
bool mergeLayers(Document& d,const std::set<std::string>& selected={});
struct LayerSelection {std::set<std::string> ids;std::string primary,anchor;};
void normalizeSelection(const Document& d,LayerSelection& selection);
void selectLayerRow(Document& d,LayerSelection& selection,const std::vector<LayerEntry>& rows,int row,bool control=false,bool shift=false,bool context=false);
void selectAllLayerRows(Document& d,LayerSelection& selection,const std::vector<LayerEntry>& rows);
bool groupSelectedLayers(Document& d,const std::set<std::string>& selected,const std::wstring& name);
// SelectionClipboard.swift / LiveLayerMask.swift: whole selected roots, one edit.
std::vector<int> clippingDependentsOfSelectionDeletion(const Document& d,const std::set<std::string>& selected);
bool deleteSelectedLayers(Document& d,const std::set<std::string>& selected,bool bake=false);
LayerSelection duplicateSelectedLayers(Document& d,const std::set<std::string>& selected,const std::wstring& suffix,std::map<std::string,std::string>* copiedIDs=nullptr);
struct LayerDropTarget {std::string parent,above;bool atBottom=false,intoFolder=false;};
std::optional<LayerDropTarget> layerDropTarget(const Document& d,const std::vector<LayerEntry>& rows,int row,bool intoFolder);
std::vector<std::string> draggedLayerRoots(const Document& d,const std::set<std::string>& selected);
bool canDropLayers(const Document& d,const std::set<std::string>& selected,const LayerDropTarget& target,bool copying=false);
LayerSelection dropLayers(Document& d,const std::set<std::string>& selected,const LayerDropTarget& target,bool copying=false,const std::wstring& suffix=L" copy",std::map<std::string,std::string>* copiedIDs=nullptr);
std::vector<int> groupTransformMembers(const Document& d,int group);
std::optional<Layer> groupTransformBox(const Document& d,int group);
Layer followingTransform(const Layer& layer,const Layer& oldBox,const Layer& newBox);
void transformGroup(Document& d,const Layer& oldBox,const Layer& newBox);
void flipGroup(Document& d,bool horizontal);
std::vector<int> selectionTransformMembers(const Document&,const std::set<std::string>&);
std::optional<Layer> selectionTransformBox(const Document&,const std::set<std::string>&);
void transformSelection(Document&,const std::set<std::string>&,const Layer&,const Layer&);
void flipSelection(Document&,const std::set<std::string>&,bool horizontal);
}
