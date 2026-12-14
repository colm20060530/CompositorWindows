#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <numeric>
#include <optional>
#include <string>
#include <vector>
namespace comp {
// Translated CommandPalette.swift search tiers, stable ranking and model (MIT,
// Wonder Assembly LLC). Windows Unicode classification replaces Swift Character.
inline bool paletteClass(wchar_t c,WORD flag){WORD kind=0;GetStringTypeW(CT_CTYPE1,&c,1,&kind);return (kind&flag)!=0;}
inline std::wstring paletteLower(std::wstring s){if(!s.empty())CharLowerBuffW(s.data(),DWORD(s.size()));return s;}
inline bool paletteWordsStart(const std::vector<std::wstring>& words,const std::wstring& title){
    size_t from=0;for(const auto& word:words){size_t found=from;for(;;){found=title.find(word,found);if(found==std::wstring::npos)return false;if(found==0||!paletteClass(title[found-1],C1_ALPHA))break;++found;}from=found+word.size();}return true;
}
inline std::optional<int> paletteScore(const std::wstring& query,const std::wstring& text){
    const auto lower=paletteLower(query),letters=paletteLower(text);std::wstring wanted;for(auto c:lower)if(!paletteClass(c,C1_SPACE))wanted+=c;if(wanted.empty())return 0;
    int total=0;size_t from=0,previous=std::wstring::npos-1;
    for(auto c:wanted){auto found=letters.find(c,from);if(found==std::wstring::npos)return {};bool start=found==0||!paletteClass(letters[found-1],C1_ALPHA|C1_DIGIT);total+=1+(start?8:0)+(found==previous+1?5:0);previous=found;from=found+1;}
    size_t first=0,last=lower.size();while(first<last&&paletteClass(lower[first],C1_SPACE))++first;while(last>first&&paletteClass(lower[last-1],C1_SPACE))--last;auto phrase=lower.substr(first,last-first);
    std::vector<std::wstring> words;size_t i=0;while(i<phrase.size()){auto end=phrase.find(L' ',i);if(end==std::wstring::npos)end=phrase.size();if(end>i)words.push_back(phrase.substr(i,end-i));i=end+1;}
    std::wstring compact;for(auto c:letters)if(c!=L' ')compact+=c;
    int tier=paletteWordsStart({phrase},letters)?5:words.size()>1&&paletteWordsStart(words,letters)?4:letters.find(phrase)!=std::wstring::npos?3:compact.find(wanted)!=std::wstring::npos?2:1;
    return tier*1000000+(tier==1?total*100:0)-int(letters.size()/4);
}
inline std::wstring paletteCaption(const std::wstring& raw){
    std::wstring out;for(size_t i=0;i<raw.size()&&raw[i]!=L'\t';++i){if(raw[i]==L'('&&i+3<raw.size()&&raw[i+1]==L'&'&&paletteClass(raw[i+2],C1_ALPHA|C1_DIGIT)&&raw[i+3]==L')'){i+=3;continue;}if(raw[i]==L'&'){if(i+1<raw.size()&&raw[i+1]==L'&')++i;else if(i+1>=raw.size()||raw[i+1]!=L' ')continue;}out+=raw[i];}return out;
}
struct PaletteEntry {std::wstring title,alias,shortcut;int command=0,mode=-1;bool enabled=true,checked=false;};
struct PaletteModel {
    std::vector<PaletteEntry> entries;std::wstring query;std::vector<size_t> results;int selection=0;
    void rank(){
        struct Match{size_t index;int score;};std::vector<Match> matched;
        for(size_t i=0;i<entries.size();++i){auto score=paletteScore(query,entries[i].title);if(!entries[i].alias.empty())if(auto alias=paletteScore(query,entries[i].alias);alias&&(!score||*alias>*score))score=alias;if(score)matched.push_back({i,*score});}
        std::stable_sort(matched.begin(),matched.end(),[&](auto a,auto b){if(entries[a.index].enabled!=entries[b.index].enabled)return entries[a.index].enabled;if(query.empty()||a.score==b.score)return a.index<b.index;return a.score>b.score;});
        results.clear();for(auto m:matched)results.push_back(m.index);if(selection>=int(results.size()))selection=0;
    }
    void search(const std::wstring& next){if(next!=query){query=next;selection=0;}rank();}
    void move(int step){if(results.empty()){selection=0;return;}int n=int(results.size());selection=((selection+step)%n+n)%n;}
    const PaletteEntry* selected()const{return selection>=0&&selection<int(results.size())?&entries[results[selection]]:nullptr;}
};
// EditorCanvas.drawPixelGrid: document boundaries, at 800%+, visible area only.
struct PixelGridLines{double left=0,top=0,right=0,bottom=0;int firstX=0,lastX=-1,firstY=0,lastY=-1;};
inline PixelGridLines pixelGridLines(int width,int height,double zoom,double ox,double oy,double left,double top,double right,double bottom,bool enabled){
    PixelGridLines r;if(!enabled||width<1||height<1||!std::isfinite(zoom)||zoom<8||!std::isfinite(ox)||!std::isfinite(oy)||!std::isfinite(left)||!std::isfinite(top)||!std::isfinite(right)||!std::isfinite(bottom))return r;
    r.left=std::max(left,ox);r.top=std::max(top,oy);r.right=std::min(right,ox+width*zoom);r.bottom=std::min(bottom,oy+height*zoom);if(r.left>=r.right||r.top>=r.bottom)return r;
    r.firstX=std::clamp(int(std::ceil((r.left-ox)/zoom)),0,width);r.lastX=std::clamp(int(std::floor((r.right-ox)/zoom)),0,width);
    r.firstY=std::clamp(int(std::ceil((r.top-oy)/zoom)),0,height);r.lastY=std::clamp(int(std::floor((r.bottom-oy)/zoom)),0,height);return r;
}
}
