#pragma once
#include "core.h"
#include "brush_tip.h"
#include "pixel_selection.h"
#include <map>
#include <set>
#include <functional>
namespace comp {
// Translated from EditorSession+Brush.swift, typeOpacityDigit (upstream MIT).
struct OpacityDigits {
    int pending=-1;double time=0;
    int type(int digit,double now){
        if(digit<0||digit>9||!std::isfinite(now))return -1;
        int percent=digit==0?100:digit*10;
        if(pending>=0&&now>=time&&now-time<.6){percent=std::max(1,pending*10+digit);pending=-1;}
        else {pending=digit;time=now;}return percent;
    }
};
// LayerAppearance.swift: selected IDs, including hidden layers and folders;
// assigning the same value is a no-op. Does not expand folder descendants.
inline bool setSelectedOpacity(Document& doc,const std::set<std::string>& ids,double value){
    if(!std::isfinite(value))return false;value=std::clamp(value,0.,1.);bool changed=false;
    for(auto& layer:doc.layers)if(ids.count(layer.id)&&layer.opacity!=value){layer.opacity=value;changed=true;}return changed;
}
// BrushStroke.swift: hard-tip coverage uses lighten/max and composites each
// preview against the stroke's original pixels with a uniform opacity cap.
// Windows capsule rasterization replaces CoreGraphics; touched tiles only.
struct StrokeCoverage {
    // CloneStamp.swift: a stroke samples its immutable source in document space.
    std::function<Pixel(double,double)> sample;
    Layer base;int baseOffsetX=0,baseOffsetY=0;uint8_t maskOutside=0;double opacity=1,hardness=1;bool started=false,fixedMaskGrid=false,clipsCanvas=false;SoftBrushTip tip;
    std::map<std::pair<int,int>,std::vector<uint8_t>> tiles;
    std::map<std::pair<int,int>,std::vector<float>> densityTiles;
    struct TailTile {int x=0,y=0,w=0,h=0;PixelRect dirty{};std::array<int,256> rowLeft{},rowRight{};bool hadHard=false,hadSoft=false;std::vector<uint8_t> hard,gray;std::vector<float> soft;std::vector<Pixel> image;};
    std::map<std::pair<int,int>,TailTile> tail;bool capturingTail=false,startedBeforeTail=false;
    std::shared_ptr<const PixelSelection> selection;int canvasWidth=0,canvasHeight=0;
    std::map<std::pair<int,int>,std::vector<float>> selectionTiles;
    StrokeCoverage(const Layer& original,double alpha,double h=1):base(original),maskOutside(original.mask?maskBackground(*original.mask):0),opacity(alpha),hardness(brushHardness(h)),tip(hardness){}
    Pixel basePixel(int x,int y)const{
        x-=baseOffsetX;y-=baseOffsetY;
        return base.image&&x>=0&&y>=0&&x<base.image->width&&y<base.image->height?base.image->at(x,y):Pixel{};
    }
    uint8_t baseMaskPixel(int x,int y)const{
        x-=baseOffsetX;y-=baseOffsetY;return base.mask&&x>=0&&y>=0&&x<base.mask->width&&y<base.mask->height?base.mask->at(x,y):maskOutside;
    }
    std::vector<PixelRect> dirtyBands;
    void markDirty(int left,int y,int right){if(right<=left||y<0)return;size_t band=size_t(y/16);if(dirtyBands.size()<=band)dirtyBands.resize(band+1);auto& r=dirtyBands[band];if(r.empty())r={left,y,right,y+1};else{r.left=std::min(r.left,left);r.right=std::max(r.right,right);r.top=std::min(r.top,y);r.bottom=std::max(r.bottom,y+1);}}
    void translateDirty(int dx,int dy){invalidateLookups();auto old=std::move(dirtyBands);dirtyBands.clear();for(auto r:old)if(!r.empty())for(int y=r.top;y<r.bottom;++y)markDirty(r.left+dx,y+dy,r.right+dx);}
    std::pair<int,int> hardKey{-1,-1},softKey{-1,-1},tailKey{-1,-1};std::vector<uint8_t>* hardTile=nullptr;std::vector<float>* softTile=nullptr;TailTile* tailTile=nullptr;
    const StrokeCoverage* lookupOwner=this;
    void invalidateLookups(){hardTile=nullptr;softTile=nullptr;tailTile=nullptr;lookupOwner=this;}
    void checkLookups(){if(lookupOwner!=this)invalidateLookups();}
    void beginTail(){tailTile=nullptr;tail.clear();capturingTail=true;startedBeforeTail=started;}
    void recordTail(Layer& layer,bool mask,int x,int y){
        checkLookups();markDirty(x,y,x+1);if(!capturingTail)return;auto key=std::make_pair(x/256,y/256);if(tailTile&&tailKey==key){auto& saved=*tailTile;int row=y-saved.y;saved.rowLeft[row]=std::min(saved.rowLeft[row],x-saved.x);saved.rowRight[row]=std::max(saved.rowRight[row],x-saved.x+1);auto& r=saved.dirty;r.left=std::min(r.left,x);r.top=std::min(r.top,y);r.right=std::max(r.right,x+1);r.bottom=std::max(r.bottom,y+1);return;}auto found=tail.find(key);
        if(found!=tail.end()){tailKey=key;tailTile=&found->second;auto& saved=found->second;int row=y-saved.y;saved.rowLeft[row]=std::min(saved.rowLeft[row],x-saved.x);saved.rowRight[row]=std::max(saved.rowRight[row],x-saved.x+1);auto& r=saved.dirty;r.left=std::min(r.left,x);r.top=std::min(r.top,y);r.right=std::max(r.right,x+1);r.bottom=std::max(r.bottom,y+1);return;}
        TailTile saved;saved.rowLeft.fill(256);saved.rowRight.fill(0);saved.rowLeft[y%256]=x%256;saved.rowRight[y%256]=x%256+1;saved.dirty={x,y,x+1,y+1};saved.x=key.first*256;saved.y=key.second*256;int w=mask?layer.mask->width:layer.image->width,h=mask?layer.mask->height:layer.image->height;
        saved.w=std::min(256,w-saved.x);saved.h=std::min(256,h-saved.y);auto hard=tiles.find(key);auto soft=densityTiles.find(key);
        if(hard!=tiles.end()){saved.hadHard=true;saved.hard=hard->second;}if(soft!=densityTiles.end()){saved.hadSoft=true;saved.soft=soft->second;}
        if(mask){saved.gray.resize(size_t(saved.w)*saved.h);for(int j=0;j<saved.h;++j)std::copy_n(&layer.mask->at(saved.x,saved.y+j),saved.w,saved.gray.data()+size_t(j)*saved.w);}
        else{saved.image.resize(size_t(saved.w)*saved.h);for(int j=0;j<saved.h;++j)std::copy_n(&layer.image->at(saved.x,saved.y+j),saved.w,saved.image.data()+size_t(j)*saved.w);}
        auto placed=tail.emplace(key,std::move(saved));tailKey=key;tailTile=&placed.first->second;
    }
    PixelRect restoreTail(Layer& layer,bool mask){
        invalidateLookups();PixelRect dirty{};bool first=true;capturingTail=false;started=startedBeforeTail;
        for(auto& item:tail){auto& key=item.first;auto& s=item.second;if(s.hadHard)tiles[key]=std::move(s.hard);else tiles.erase(key);if(s.hadSoft)densityTiles[key]=std::move(s.soft);else densityTiles.erase(key);
            for(int j=0;j<s.h;++j){if(mask)std::copy_n(s.gray.data()+size_t(j)*s.w,s.w,&layer.mask->at(s.x,s.y+j));else std::copy_n(s.image.data()+size_t(j)*s.w,s.w,&layer.image->at(s.x,s.y+j));}
            for(int j=0;j<s.h;++j)if(s.rowRight[j]>s.rowLeft[j])markDirty(s.x+s.rowLeft[j],s.y+j,s.x+s.rowRight[j]);
            PixelRect r=s.dirty;if(first){dirty=r;first=false;}else{dirty.left=std::min(dirty.left,r.left);dirty.top=std::min(dirty.top,r.top);dirty.right=std::max(dirty.right,r.right);dirty.bottom=std::max(dirty.bottom,r.bottom);}}
        if(!tail.empty()){if(mask)++layer.mask->contentVersion;else ++layer.image->contentVersion;}tail.clear();return dirty;
    }
    double clip(int x,int y,const Placement& placement,int width,int height){
        if(!selection&&!clipsCanvas)return 1;auto& tile=selectionTiles[{x/256,y/256}];if(tile.empty())tile.assign(256*256,-1);auto& c=tile[size_t(y%256)*256+x%256];
        if(c<0){auto p=sourceDocumentPoint(placement,x+.5,y+.5,width,height);c=clipsCanvas&&(p.first<0||p.second<0||p.first>=canvasWidth||p.second>=canvasHeight)?0:float(pixelSelectionCoverage(selection.get(),p.first,p.second,canvasWidth,canvasHeight));}return c;
    }
    double addDensity(int x,int y,double amount){
        checkLookups();if(amount<=0)return 0;auto key=std::make_pair(x/256,y/256);if(!softTile||softKey!=key){softKey=key;softTile=&densityTiles[key];}auto& tile=*softTile;if(tile.empty())tile.resize(256*256);
        auto& current=tile[size_t(y%256)*256+x%256];current=float(std::min(20.,current+amount));
        return std::lround(255*(1-std::exp(-current)))/255.*opacity;
    }
    double add(int x,int y,double coverage){
        checkLookups();if(coverage<=0)return 0;auto key=std::make_pair(x/256,y/256);if(!hardTile||hardKey!=key){hardKey=key;hardTile=&tiles[key];}auto& tile=*hardTile;if(tile.empty())tile.resize(256*256);
        auto& current=tile[size_t(y%256)*256+x%256];current=std::max(current,uint8_t(std::lround(coverage*255)));
        return current/255.*opacity;
    }
};
}
