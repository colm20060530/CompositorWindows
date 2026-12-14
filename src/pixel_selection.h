#pragma once
#include "core.h"
#include <map>
#include <array>
#include <atomic>
// Selection.swift / SelectionEdits.swift (Wonder Assembly LLC, MIT): document
// coordinates, New/Add/Subtract, nil versus explicit empty, clipped edits.
// Windows replacement for CGPath/CGContext: 4x4 subpixel bits per document pixel.
// Boolean operations combine bits before coverage averaging; solid 64px tiles
// use one constant and immutable partial tiles share storage through history.
namespace comp {
enum class MarqueeShape {Rectangle,Ellipse};
enum class PixelSelectionMode {Replace,Add,Subtract};
struct SelectionBox {int left=0,top=0,right=0,bottom=0;bool empty()const{return right<=left||bottom<=top;}};
inline SelectionBox marqueeBox(double ax,double ay,double px,double py,bool square=false){
    int x=int(std::round(ax)),y=int(std::round(ay)),dx=int(std::round(px))-x,dy=int(std::round(py))-y;
    if(square){int side=std::max(std::abs(dx),std::abs(dy));dx=dx<0?-side:side;dy=dy<0?-side:side;}
    return {std::min(x,x+dx),std::min(y,y+dy),std::max(x,x+dx),std::max(y,y+dy)};
}
struct SelectionTile {uint16_t constant=0;std::shared_ptr<const std::array<uint16_t,4096>> pixels;uint16_t at(int x,int y)const{return pixels?(*pixels)[size_t(y)*64+x]:constant;}};
struct SelectionMask {
    std::map<std::pair<int,int>,SelectionTile> tiles;SelectionBox bounds;
    static int tileCoord(int p){return p>=0?p/64:-int((uint64_t(-int64_t(p))+63)/64);}
    uint16_t bits(int x,int y)const {int tx=tileCoord(x),ty=tileCoord(y);auto i=tiles.find({tx,ty});return i==tiles.end()?0:i->second.at(x-tx*64,y-ty*64);}
};
struct PixelSelection {
    std::shared_ptr<const SelectionMask> mask;int offsetX=0,offsetY=0;
    double feather=0;int featherWidth=0,featherHeight=0;
    // Independent immutable scalar coverage; geometry bits remain untouched.
    std::shared_ptr<const SelectionMask> softMask;
    SelectionBox coverageBounds()const{auto b=mask?mask->bounds:SelectionBox{};int r=int(std::ceil(feather*2));return {b.left+offsetX-r,b.top+offsetY-r,b.right+offsetX+r,b.bottom+offsetY+r};}
    bool empty()const{return !mask||mask->tiles.empty();}
    uint16_t bits(int x,int y)const{return mask?mask->bits(x-offsetX,y-offsetY):0;}
    bool contains(double x,double y)const{
        int px=int(std::floor(x)),py=int(std::floor(y)),sx=std::clamp(int((x-px)*4),0,3),sy=std::clamp(int((y-py)*4),0,3);
        return (bits(px,py)&uint16_t(1<<(sy*4+sx)))!=0;
    }
    double coverage(double x,double y)const{
        if(feather>0&&softMask)return softMask->bits(int(std::floor(x))-offsetX,int(std::floor(y))-offsetY)/65535.;
        uint16_t v=bits(int(std::floor(x)),int(std::floor(y)));int count=0;while(v){v&=uint16_t(v-1);++count;}return count/16.;
    }
};
using PixelSelectionPtr=std::shared_ptr<const PixelSelection>;
inline PixelSelectionPtr rebuildFeather(PixelSelectionPtr,int,int,const std::atomic<bool>* cancel=nullptr);
inline void storeSelectionTile(SelectionMask& mask,int tx,int ty,std::shared_ptr<std::array<uint16_t,4096>> values){
    bool same=std::all_of(values->begin()+1,values->end(),[&](uint16_t v){return v==(*values)[0];});
    if(same&&(*values)[0]==0)return;SelectionTile tile;if(same)tile.constant=(*values)[0];else tile.pixels=std::move(values);
    if(!mask.tiles.count({tx,ty})&&mask.tiles.size()>=(MaxPixels/4096+1024))throw std::runtime_error("Selection exceeds the preview memory budget.");
    mask.tiles[{tx,ty}]=std::move(tile);const auto& stored=mask.tiles.at({tx,ty});
    for(int y=0;y<64;++y)for(int x=0;x<64;++x)if(stored.at(x,y)){int xx=tx*64+x,yy=ty*64+y;
        if(mask.bounds.empty())mask.bounds={xx,yy,xx+1,yy+1};else{mask.bounds.left=std::min(mask.bounds.left,xx);mask.bounds.top=std::min(mask.bounds.top,yy);mask.bounds.right=std::max(mask.bounds.right,xx+1);mask.bounds.bottom=std::max(mask.bounds.bottom,yy+1);}}
}
inline PixelSelectionPtr marqueeSelection(SelectionBox box,MarqueeShape shape,bool antialiased,int width,int height){
    checkSize(width,height);auto mask=std::make_shared<SelectionMask>();
    int left=std::max(0,box.left),top=std::max(0,box.top),right=std::min(width,box.right),bottom=std::min(height,box.bottom);
    if(!box.empty()&&left<right&&top<bottom){
        double cx=(box.left+box.right)/2.,cy=(box.top+box.bottom)/2.,rx=(box.right-box.left)/2.,ry=(box.bottom-box.top)/2.;
        auto inside=[&](double x,double y){double dx=(x-cx)/rx,dy=(y-cy)/ry;return dx*dx+dy*dy<=1.;};
        for(int ty=top/64;ty<=(bottom-1)/64;++ty)for(int tx=left/64;tx<=(right-1)/64;++tx){
            auto tile=std::make_shared<std::array<uint16_t,4096>>();
            for(int y=std::max(top,ty*64);y<std::min(bottom,(ty+1)*64);++y)for(int x=std::max(left,tx*64);x<std::min(right,(tx+1)*64);++x){
                uint16_t bits=0xffff;if(shape==MarqueeShape::Ellipse){
                    if(!antialiased)bits=inside(x+.5,y+.5)?0xffff:0;
                    else if(!inside(x,y)||!inside(x+1,y)||!inside(x,y+1)||!inside(x+1,y+1)){
                        bits=0;if(inside(std::clamp(cx,double(x),double(x+1)),std::clamp(cy,double(y),double(y+1))))
                            for(int sy=0;sy<4;++sy)for(int sx=0;sx<4;++sx)if(inside(x+(sx+.5)/4,y+(sy+.5)/4))bits|=uint16_t(1<<(sy*4+sx));
                    }
                }(*tile)[size_t(y-ty*64)*64+x-tx*64]=bits;
            }storeSelectionTile(*mask,tx,ty,std::move(tile));
        }
    }
    auto result=std::make_shared<PixelSelection>();result->mask=std::move(mask);return result;
}
inline std::shared_ptr<const SelectionMask> normalizedSelection(const PixelSelection& selection){
    if(selection.offsetX==0&&selection.offsetY==0)return selection.mask;
    auto mask=std::make_shared<SelectionMask>();if(selection.empty())return mask;
    if(selection.offsetX%64==0&&selection.offsetY%64==0){for(const auto& item:selection.mask->tiles)mask->tiles[{item.first.first+selection.offsetX/64,item.first.second+selection.offsetY/64}]=item.second;
        auto b=selection.mask->bounds;mask->bounds={b.left+selection.offsetX,b.top+selection.offsetY,b.right+selection.offsetX,b.bottom+selection.offsetY};return mask;}
    std::map<std::pair<int,int>,std::shared_ptr<std::array<uint16_t,4096>>> shifted;
    for(const auto& item:selection.mask->tiles)for(int y=0;y<64;++y)for(int x=0;x<64;++x){auto bits=item.second.at(x,y);if(!bits)continue;
        int xx=item.first.first*64+x+selection.offsetX,yy=item.first.second*64+y+selection.offsetY,tx=SelectionMask::tileCoord(xx),ty=SelectionMask::tileCoord(yy);
        auto& tile=shifted[{tx,ty}];if(!tile){if(shifted.size()>(MaxPixels/4096+1024))throw std::runtime_error("Selection exceeds the preview memory budget.");tile=std::make_shared<std::array<uint16_t,4096>>();}(*tile)[size_t(yy-ty*64)*64+xx-tx*64]=bits;}
    for(auto& item:shifted)storeSelectionTile(*mask,item.first.first,item.first.second,std::move(item.second));
    return mask;
}
inline PixelSelectionPtr combinePixelSelection(PixelSelectionPtr original,PixelSelectionPtr shape,PixelSelectionMode mode){
    if(mode==PixelSelectionMode::Replace||!original){if(mode==PixelSelectionMode::Subtract)return original;return shape;}
    auto a=normalizedSelection(*original),b=normalizedSelection(*shape);auto mask=std::make_shared<SelectionMask>(*a);
    for(const auto& entry:b->tiles){auto key=entry.first;auto old=a->tiles.find(key);
        if(old==a->tiles.end()){if(mode==PixelSelectionMode::Add){if(mask->tiles.size()>=(MaxPixels/4096+1024))throw std::runtime_error("Selection exceeds the preview memory budget.");mask->tiles[key]=entry.second;}continue;}
        auto values=std::make_shared<std::array<uint16_t,4096>>();for(int y=0;y<64;++y)for(int x=0;x<64;++x){auto av=old->second.at(x,y),bv=entry.second.at(x,y);(*values)[size_t(y)*64+x]=mode==PixelSelectionMode::Add?uint16_t(av|bv):uint16_t(av&~bv);}
        mask->tiles.erase(key);storeSelectionTile(*mask,key.first,key.second,std::move(values));
    }
    // Bounds may conservatively retain removed edges; bit queries remain exact.
    if(mode==PixelSelectionMode::Add&&!b->bounds.empty()){auto bb=b->bounds;if(mask->bounds.empty())mask->bounds=bb;else{mask->bounds.left=std::min(mask->bounds.left,bb.left);mask->bounds.top=std::min(mask->bounds.top,bb.top);mask->bounds.right=std::max(mask->bounds.right,bb.right);mask->bounds.bottom=std::max(mask->bounds.bottom,bb.bottom);}}
    auto result=std::make_shared<PixelSelection>();result->mask=mask;return result;
}
inline PixelSelectionPtr inversePixelSelection(PixelSelectionPtr original,int width,int height){
    if(!original)return {};auto all=marqueeSelection({0,0,width,height},MarqueeShape::Rectangle,false,width,height);
    auto result=combinePixelSelection(all,original,PixelSelectionMode::Subtract);if(result->empty())return {};if(original->feather>0){auto copy=std::make_shared<PixelSelection>(*result);copy->feather=original->feather;return rebuildFeather(copy,width,height);}return result;
}
inline PixelSelectionPtr movedPixelSelection(PixelSelectionPtr original,int dx,int dy,bool preview=false){
    if(!original)return {};auto result=std::make_shared<PixelSelection>(*original);result->offsetX+=dx;result->offsetY+=dy;
    if(std::abs(int64_t(result->offsetX))>1000000||std::abs(int64_t(result->offsetY))>1000000)throw std::runtime_error("Invalid selection offset.");if(result->feather>0&&!preview)return rebuildFeather(result,result->featherWidth,result->featherHeight);return result;
}
inline bool samePixelSelection(PixelSelectionPtr a,PixelSelectionPtr b){
    if(a==b)return true;if(!a||!b)return false;if(a->feather!=b->feather||a->offsetX!=b->offsetX||a->offsetY!=b->offsetY||a->mask->tiles.size()!=b->mask->tiles.size())return false;
    for(const auto& item:a->mask->tiles){auto i=b->mask->tiles.find(item.first);if(i==b->mask->tiles.end())return false;auto& x=item.second;auto& y=i->second;
        if(x.pixels==y.pixels&&x.constant==y.constant)continue;for(int yy=0;yy<64;++yy)for(int xx=0;xx<64;++xx)if(x.at(xx,yy)!=y.at(xx,yy))return false;}return true;
}
inline double pixelSelectionCoverage(const PixelSelection* selection,double x,double y,int canvasWidth,int canvasHeight){
    if(!selection)return 1;if(x<0||y<0||x>=canvasWidth||y>=canvasHeight)return 0;return selection->coverage(x,y);
}
inline std::pair<double,double> sourceDocumentPoint(const Placement& p,double x,double y,int width,int height){
    double u=x/width,v=y/height;if(p.flipX)u=1-u;if(p.flipY)v=1-v;double dx=(u-.5)*p.width,dy=(v-.5)*p.height,a=p.rotation*3.14159265358979323846/180;
    return {p.x+p.width/2+dx*std::cos(a)-dy*std::sin(a),p.y+p.height/2+dx*std::sin(a)+dy*std::cos(a)};
}
}
#include "selection_feather.h"
