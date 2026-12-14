#pragma once
#include "pixel_selection.h"
// Document/Selection.swift (Wonder Assembly LLC, MIT): LassoDraft and
// quarter-pixel sampling. Scan conversion replaces Apple's winding CGPath.
namespace comp {
enum class LassoKind {Freehand,Polygonal};
struct LassoPoint {double x=0,y=0;};
inline void validateLassoPoint(LassoPoint p){if(!std::isfinite(p.x)||!std::isfinite(p.y)||std::abs(p.x)>1000000||std::abs(p.y)>1000000)throw std::runtime_error("Invalid lasso point.");}
struct LassoDraft {
    std::vector<LassoPoint> points;std::optional<LassoPoint> cursor;
    PixelSelectionMode mode=PixelSelectionMode::Replace;LassoKind kind=LassoKind::Freehand;
    bool extend(LassoPoint p){validateLassoPoint(p);if(!points.empty()&&std::hypot(p.x-points.back().x,p.y-points.back().y)<.25)return false;
        if(points.size()>=65536)throw std::runtime_error("Lasso exceeds the preview complexity budget.");points.push_back(p);return true;}
    void removeLast(){if(!points.empty())points.pop_back();}
    bool usable()const{if(points.size()<3)return false;double xmin=points[0].x,xmax=xmin,ymin=points[0].y,ymax=ymin;for(auto p:points){xmin=std::min(xmin,p.x);xmax=std::max(xmax,p.x);ymin=std::min(ymin,p.y);ymax=std::max(ymax,p.y);}return xmax>xmin&&ymax>ymin;}
};
inline PixelSelectionPtr lassoContours(const std::vector<std::vector<LassoPoint>>& contours,bool antialiased,int width,int height,const std::atomic<bool>* cancel=nullptr){
    checkSize(width,height);size_t count=0;for(const auto& points:contours){count+=points.size();if(count>65536)throw std::runtime_error("Lasso exceeds the preview complexity budget.");for(auto p:points)validateLassoPoint(p);}
    auto mask=std::make_shared<SelectionMask>();auto result=std::make_shared<PixelSelection>();result->mask=mask;if(count<3)return result;
    struct Edge {double low,high,x,slope;int winding;};std::vector<Edge> edges;
    for(const auto& points:contours){if(points.size()<3)continue;for(size_t i=0;i<points.size();++i){auto a=points[i],b=points[(i+1)%points.size()];if(a.y==b.y)continue;int winding=a.y<b.y?1:-1;if(a.y>b.y)std::swap(a,b);edges.push_back({a.y,b.y,a.x,(b.x-a.x)/(b.y-a.y),winding});}}
    if(edges.empty())return result;std::sort(edges.begin(),edges.end(),[](const Edge& a,const Edge& b){return a.low<b.low;});
    double ymin=edges.front().low,ymax=ymin;for(auto e:edges)ymax=std::max(ymax,e.high);
    int samples=antialiased?4:1,begin=std::max(0,int(std::ceil(ymin*samples-.5))),end=std::min(height*samples,int(std::ceil(ymax*samples-.5)));
    std::vector<size_t> active;size_t next=0;uint64_t work=0;
    std::map<std::pair<int,int>,std::shared_ptr<std::array<uint16_t,4096>>> tiles;
    auto span=[&](double left,double right,int row){
        int first=std::clamp(int(std::ceil(left*samples-.5)),0,width*samples),last=std::clamp(int(std::ceil(right*samples-.5)),0,width*samples);if(first>=last)return;
        int y=row/samples,sy=row%samples,px=first/samples,stop=(last-1)/samples+1;
        while(px<stop){int tx=px/64,ty=y/64,limit=std::min(stop,(tx+1)*64);auto& tile=tiles[{tx,ty}];if(!tile){if(tiles.size()>(MaxPixels/4096+1024))throw std::runtime_error("Selection exceeds the preview memory budget.");tile=std::make_shared<std::array<uint16_t,4096>>();}
            auto at=tile->data()+size_t(y%64)*64;
            for(;px<limit;++px){int start=std::max(first-px*samples,0),finish=std::min(last-px*samples,samples);uint16_t bits=antialiased?uint16_t(((1<<(finish-start))-1)<<(sy*4+start)):uint16_t(0xffff);at[px%64]|=bits;}
        }
    };
    for(int row=begin;row<end;++row){if(cancel&&cancel->load())throw std::runtime_error("Operation canceled.");double y=(row+.5)/samples;active.erase(std::remove_if(active.begin(),active.end(),[&](size_t index){return edges[index].high<=y;}),active.end());
        while(next<edges.size()&&edges[next].low<=y){if(edges[next].high>y)active.push_back(next);++next;}
        work+=active.size();if(active.size()>4096||work>8000000)throw std::runtime_error("Lasso exceeds the preview complexity budget.");
        std::vector<std::pair<double,int>> crossing;crossing.reserve(active.size());for(auto index:active){auto e=edges[index];crossing.push_back({e.x+(y-e.low)*e.slope,e.winding});}std::sort(crossing.begin(),crossing.end());
        int winding=0;double previous=0;for(size_t i=0;i<crossing.size();){double x=crossing[i].first;if(winding)span(previous,x,row);do{winding+=crossing[i].second;++i;}while(i<crossing.size()&&crossing[i].first==x);previous=x;}
    }
    for(auto& entry:tiles){if(cancel&&cancel->load())throw std::runtime_error("Operation canceled.");storeSelectionTile(*mask,entry.first.first,entry.first.second,std::move(entry.second));}return result;
}
inline PixelSelectionPtr lassoSelection(const std::vector<LassoPoint>& points,bool antialiased,int width,int height){return lassoContours({points},antialiased,width,height);}
}
