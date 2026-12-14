#pragma once
#include "core.h"
#include <algorithm>
namespace comp {
// EditorSession.renameLayer (Compositor 1.4.6, MIT). Foundation's Unicode
// whitespace/newline trim is explicit here so it is independent of C locale.
inline bool layerNameWhitespace(wchar_t c){return (c>=9&&c<=13)||c==32||c==0x85||c==0xa0||c==0x1680||(c>=0x2000&&c<=0x200a)||c==0x2028||c==0x2029||c==0x202f||c==0x205f||c==0x3000;}
inline std::wstring trimmedLayerName(const std::wstring& value){size_t first=0,last=value.size();while(first<last&&layerNameWhitespace(value[first]))++first;while(last>first&&layerNameWhitespace(value[last-1]))--last;return value.substr(first,last-first);}
inline bool renameLayerName(Document& d,const std::string& id,const std::wstring& value){
    auto name=trimmedLayerName(value);auto layer=std::find_if(d.layers.begin(),d.layers.end(),[&](const Layer& l){return l.id==id;});if(layer==d.layers.end()||name.empty()||name.find(wchar_t{})!=std::wstring::npos||layer->name==name)return false;
    layer->name=std::move(name);return true;
}
}
