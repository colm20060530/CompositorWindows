#pragma once
#include "core.h"
#include "layer_groups.h"
#include <cwctype>
namespace comp {
// TypeTool.swift, LayerTextStyle and UTF-16 runs (Wonder Assembly LLC, MIT).
enum class TextAlign {Left,Center,Right};
struct TextColorRun {size_t location=0,length=0;std::array<double,3> color{};bool operator==(const TextColorRun& r)const{return location==r.location&&length==r.length&&color==r.color;}};
struct TextFontRun {size_t location=0,length=0;std::wstring font;bool operator==(const TextFontRun& r)const{return location==r.location&&length==r.length&&font==r.font;}};
struct TextStyle {
    std::wstring content=L"Text",font=L"Segoe UI";double size=72,tracking=0,leading=0;std::array<double,3> color{0,0,0};TextAlign alignment=TextAlign::Left;
    std::optional<std::pair<double,double>> box;std::vector<TextColorRun> colors;std::vector<TextFontRun> fonts;
    double lineHeight()const{return leading>0?leading:size*1.2;}
    bool operator==(const TextStyle& r)const{return content==r.content&&font==r.font&&size==r.size&&tracking==r.tracking&&leading==r.leading&&color==r.color&&alignment==r.alignment&&box==r.box&&colors==r.colors&&fonts==r.fonts;}
    bool operator!=(const TextStyle& r)const{return !(*this==r);}
};
inline bool textUnicode(const std::wstring& s){for(size_t i=0;i<s.size();++i){unsigned c=s[i];if(c==0)return false;if(c>=0xd800&&c<=0xdbff){if(++i==s.size()||s[i]<0xdc00||s[i]>0xdfff)return false;}else if(c>=0xdc00&&c<=0xdfff)return false;}return true;}
inline bool textFontValid(const std::wstring& s){return !s.empty()&&s.size()<=200&&textUnicode(s)&&s.find_first_of(L"\r\n")==std::wstring::npos;}
inline bool textColorValid(const std::array<double,3>& c){for(double v:c)if(!std::isfinite(v)||v<0||v>1)return false;return true;}
inline bool textStyleValid(const TextStyle& s){
    if(s.content.size()>100000||!textUnicode(s.content)||!textFontValid(s.font)||!std::isfinite(s.size)||s.size<1||s.size>2000||!textColorValid(s.color)||!std::isfinite(s.tracking)||s.tracking< -100||s.tracking>1000||!std::isfinite(s.leading)||s.leading<0||s.leading>5000||int(s.alignment)<0||int(s.alignment)>2)return false;
    if(s.box){auto [w,h]=*s.box;if(!std::isfinite(w)||!std::isfinite(h)||w<16||h<16||w>MaxSide||h>MaxSide||w*h>MaxPixels)return false;}
    size_t end=0;for(const auto& r:s.colors){if(r.location<end||r.location>s.content.size()||!r.length||r.length>s.content.size()-r.location||!textColorValid(r.color))return false;end=r.location+r.length;}
    end=0;for(const auto& r:s.fonts){if(r.location<end||r.location>s.content.size()||!r.length||r.length>s.content.size()-r.location||!textFontValid(r.font))return false;end=r.location+r.length;}return true;
}
inline std::array<double,3> textColorAt(const TextStyle& s,size_t i){for(const auto& r:s.colors)if(i>=r.location&&i-r.location<r.length)return r.color;return s.color;}
inline std::wstring textFontAt(const TextStyle& s,size_t i){for(const auto& r:s.fonts)if(i>=r.location&&i-r.location<r.length)return r.font;return s.font;}
inline std::optional<std::wstring> textUniformFont(const TextStyle& s,size_t a,size_t b){a=std::min(a,s.content.size());b=std::clamp(b,a,s.content.size());if(a==b)return {};auto f=textFontAt(s,a);for(size_t i=a+1;i<b;++i)if(textFontAt(s,i)!=f)return {};return f;}
inline void textSetUnitColors(TextStyle& s,const std::vector<std::array<double,3>>& colors){s.colors.clear();for(size_t i=0;i<colors.size();++i)if(colors[i]!=s.color){if(!s.colors.empty()&&s.colors.back().location+s.colors.back().length==i&&s.colors.back().color==colors[i])++s.colors.back().length;else s.colors.push_back({i,1,colors[i]});}}
inline void textSetUnitFonts(TextStyle& s,const std::vector<std::wstring>& fonts){s.fonts.clear();if(!fonts.empty()&&std::all_of(fonts.begin(),fonts.end(),[&](const auto& f){return f==fonts.front();})){s.font=fonts.front();return;}for(size_t i=0;i<fonts.size();++i)if(fonts[i]!=s.font){if(!s.fonts.empty()&&s.fonts.back().location+s.fonts.back().length==i&&s.fonts.back().font==fonts[i])++s.fonts.back().length;else s.fonts.push_back({i,1,fonts[i]});}}
inline void textSetColor(TextStyle& s,std::array<double,3> color,size_t a,size_t b){a=std::min(a,s.content.size());b=std::clamp(b,a,s.content.size());if(a==b||(a==0&&b==s.content.size())){s.color=color;s.colors.clear();return;}std::vector<std::array<double,3>> units;units.reserve(s.content.size());for(size_t i=0;i<s.content.size();++i)units.push_back(i>=a&&i<b?color:textColorAt(s,i));textSetUnitColors(s,units);}
inline void textSetFont(TextStyle& s,const std::wstring& font,size_t a,size_t b){if(!textFontValid(font))return;a=std::min(a,s.content.size());b=std::clamp(b,a,s.content.size());if(a==b||(a==0&&b==s.content.size())){s.font=font;s.fonts.clear();return;}std::vector<std::wstring> units;units.reserve(s.content.size());for(size_t i=0;i<s.content.size();++i)units.push_back(i>=a&&i<b?font:textFontAt(s,i));textSetUnitFonts(s,units);}
inline void textReplace(TextStyle& s,size_t a,size_t b,const std::wstring& replacement){
    a=std::min(a,s.content.size());b=std::clamp(b,a,s.content.size());if(s.content.size()-(b-a)+replacement.size()>100000)throw std::runtime_error("Text exceeds the 100,000 character limit.");
    if(!s.colors.empty()){std::vector<std::array<double,3>> units;for(size_t i=0;i<s.content.size();++i)units.push_back(textColorAt(s,i));auto inherited=units.empty()?s.color:units[a?a-1:0];units.erase(units.begin()+a,units.begin()+b);units.insert(units.begin()+a,replacement.size(),inherited);textSetUnitColors(s,units);}
    if(!s.fonts.empty()){std::vector<std::wstring> units;for(size_t i=0;i<s.content.size();++i)units.push_back(textFontAt(s,i));auto inherited=units.empty()?s.font:units[a?a-1:0];units.erase(units.begin()+a,units.begin()+b);units.insert(units.begin()+a,replacement.size(),inherited);textSetUnitFonts(s,units);}
    s.content.replace(a,b-a,replacement);
}
inline void textChanged(TextStyle& s,const std::wstring& content){size_t a=0,b=s.content.size(),e=content.size();while(a<b&&a<e&&s.content[a]==content[a])++a;while(b>a&&e>a&&s.content[b-1]==content[e-1]){--b;--e;}textReplace(s,a,b,content.substr(a,e-a));}
struct TextLayer {TextStyle style;std::shared_ptr<Image> image;};
inline bool liveText(const Layer& l){return l.text&&l.image&&l.text->image==l.image&&!l.isGroup;}
inline std::wstring textLayerName(const std::wstring& content){std::wstring out;bool gap=false;size_t count=0;for(size_t i=0;i<content.size();++i){wchar_t c=content[i];if(iswspace(c)){gap=!out.empty();continue;}if(gap){if(count++==40)break;out+=L' ';gap=false;}if(count++==40)break;out+=c;if(c>=0xd800&&c<=0xdbff&&i+1<content.size())out+=content[++i];}return out.empty()?L"Text":out;}
inline std::pair<double,double> textPoint(const Placement& p,double x,double y){double a=p.rotation*3.141592653589793/180,dx=(x-.5)*p.width*(p.flipX?-1:1),dy=(y-.5)*p.height*(p.flipY?-1:1);return {p.x+p.width/2+dx*std::cos(a)-dy*std::sin(a),p.y+p.height/2+dx*std::sin(a)+dy*std::cos(a)};}
struct TextDraft {std::string documentID,layerID;std::string previewID=newID();TextStyle style;Placement placement;int sourceWidth=0,sourceHeight=0;bool resized=false;};
inline Layer textDraftLayer(const Document& doc,const TextDraft& draft,std::shared_ptr<Image> image){
    if(doc.id!=draft.documentID||!textStyleValid(draft.style)||!image)throw std::runtime_error("The text draft is no longer valid.");
    int i=layerIndex(doc,draft.layerID);if(!draft.layerID.empty()&&(i<0||!liveText(doc.layers[i])))throw std::runtime_error("The text draft is no longer valid.");
    Layer l=i<0?Layer{}:doc.layers[i];if(i<0){l.id=draft.previewID;l.name=textLayerName(draft.style.content);}Placement p=draft.placement;
    if(i<0&&!draft.resized){p.width=image->width;p.height=image->height;}
    else if(i>=0&&(!draft.resized||!draft.style.box)){auto anchor=textPoint(p,0,0);p.width=double(image->width)*p.width/std::max(1,draft.sourceWidth);p.height=double(image->height)*p.height/std::max(1,draft.sourceHeight);auto after=textPoint(p,0,0);p.x+=anchor.first-after.first;p.y+=anchor.second-after.second;}
    validatePlacement(p);if(l.mask&&!l.maskPlacement)l.maskPlacement=static_cast<const Placement&>(l);static_cast<Placement&>(l)=p;l.image=std::move(image);l.text=std::make_shared<TextLayer>(TextLayer{draft.style,l.image});l.shape.reset();return l;
}
inline Document applyTextDraft(const Document& doc,const TextDraft& draft,std::shared_ptr<Image> image){auto next=doc;auto l=textDraftLayer(doc,draft,std::move(image));if(draft.layerID.empty())insertLayer(next,std::move(l));else next.layers[layerIndex(next,draft.layerID)]=std::move(l);validate(next);return next;}
}
