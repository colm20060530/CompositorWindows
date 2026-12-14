#pragma once
#include "pixel_selection.h"
namespace comp {
using OutlinePoint=std::pair<int,int>;
// Windows raster-boundary replacement for the upstream CGPath marching outline.
// Skip the interior of compressed full tiles; paths are cached in document space,
// so panning, zooming and moving the outline reuse them instead of rescanning.
inline std::vector<std::vector<OutlinePoint>> selectionOutlines(const SelectionMask& mask,int scale=1,const std::atomic<bool>* cancel=nullptr){
    std::map<OutlinePoint,std::vector<OutlinePoint>> edges;
    auto selected=[&](int x,int y){if(scale==4){int px=int(std::floor(x/4.)),py=int(std::floor(y/4.));return (mask.bits(px,py)&(1<<((y-py*4)*4+x-px*4)))!=0;}uint16_t b=mask.bits(x,y);int n=0;while(b){b&=uint16_t(b-1);++n;}return n>=8;};
    auto full=[&](int tx,int ty){auto i=mask.tiles.find({tx,ty});return i!=mask.tiles.end()&&!i->second.pixels&&i->second.constant==0xffff;};
    for(const auto& item:mask.tiles){int tx=item.first.first,ty=item.first.second;bool whole=!item.second.pixels&&item.second.constant==0xffff;
        selectionModifyCanceled(cancel);if(scale==4&&edges.size()>500000)throw std::runtime_error("Selection outline exceeds the modification budget.");
        if(whole&&full(tx-1,ty)&&full(tx+1,ty)&&full(tx,ty-1)&&full(tx,ty+1))continue;
        int side=64*scale;for(int yy=0;yy<side;++yy)for(int xx=0;xx<side;++xx){if(whole&&xx>0&&yy>0&&xx<side-1&&yy<side-1)continue;int x=tx*side+xx,y=ty*side+yy;if(!selected(x,y))continue;
            if(!selected(x,y-1))edges[{x,y}].push_back({x+1,y});
            if(!selected(x+1,y))edges[{x+1,y}].push_back({x+1,y+1});
            if(!selected(x,y+1))edges[{x+1,y+1}].push_back({x,y+1});
            if(!selected(x-1,y))edges[{x,y+1}].push_back({x,y});
        }
    }
    std::vector<std::vector<OutlinePoint>> result;
    while(!edges.empty()){auto first=edges.begin()->first,at=first;std::vector<OutlinePoint> path{first};int heading=-1;
        // WandPixels.c: at a shared corner, turn right before going straight
        // or left so diagonally touching islands retain separate closed loops.
        for(;;){auto i=edges.find(at);if(i==edges.end())break;size_t chosen=0;int best=5,nextHeading=0;
            for(size_t candidate=0;candidate<i->second.size();++candidate){auto q=i->second[candidate];int direction=q.first>at.first?0:q.second>at.second?1:q.first<at.first?2:3;int turn=heading<0?direction:(direction-heading+4)%4;int rank=heading<0?direction:turn==1?0:turn==0?1:turn==3?2:3;if(rank<best){best=rank;chosen=candidate;nextHeading=direction;}}
            auto next=i->second[chosen];i->second.erase(i->second.begin()+chosen);if(i->second.empty())edges.erase(i);heading=nextHeading;path.push_back(next);at=next;if(at==first)break;}
        if(path.size()>2){std::vector<OutlinePoint> simplified{path.front()};for(size_t i=1;i+1<path.size();++i){auto a=simplified.back(),b=path[i],c=path[i+1];if(int64_t(b.first-a.first)*(c.second-b.second)!=int64_t(b.second-a.second)*(c.first-b.first))simplified.push_back(b);}simplified.push_back(path.back());result.push_back(std::move(simplified));}
    }return result;
}
}
