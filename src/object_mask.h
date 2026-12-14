#pragma once
#include "color_selection.h"
#include "image_ops.h"
#include "lasso_ops.h"

namespace comp {
// ObjectSelection.swift: the edge field changes a binary mask in whole-pixel
// steps. Neighbours outside the image are ignored, as in the upstream loops.
inline std::vector<uint8_t> offsetObjectMask(const std::vector<uint8_t>& input,
                                            int width, int height, int offset,
                                            const std::atomic<bool>* cancel=nullptr) {
    checkSize(width,height);
    if(input.size()!=size_t(width)*height)throw std::runtime_error("Invalid object mask.");
    offset=std::clamp(offset,-10,10);
    std::vector<uint8_t> mask(input.size());
    for(size_t i=0;i<input.size();++i)mask[i]=input[i]?255:0;
    std::vector<uint8_t> horizontal(input.size()),next(input.size());
    const bool shrink=offset>0;
    for(int step=0;step<std::abs(offset);++step){
        for(int y=0;y<height;++y){imageOperationCancelled(cancel);for(int x=0;x<width;++x){
            uint8_t v=mask[size_t(y)*width+x];
            if(x>0)v=shrink?std::min(v,mask[size_t(y)*width+x-1]):std::max(v,mask[size_t(y)*width+x-1]);
            if(x+1<width)v=shrink?std::min(v,mask[size_t(y)*width+x+1]):std::max(v,mask[size_t(y)*width+x+1]);
            horizontal[size_t(y)*width+x]=v;
        }}
        for(int y=0;y<height;++y){imageOperationCancelled(cancel);for(int x=0;x<width;++x){
            size_t i=size_t(y)*width+x;uint8_t v=horizontal[i];
            if(y>0)v=shrink?std::min(v,horizontal[i-width]):std::max(v,horizontal[i-width]);
            if(y+1<height)v=shrink?std::min(v,horizontal[i+width]):std::max(v,horizontal[i+width]);
            next[i]=v;
        }}
        mask.swap(next);
    }
    imageOperationCancelled(cancel);return mask;
}
// ObjectSelection.swift: stable leftmost start, RDP tolerance 1.6, then three
// closed Chaikin passes. Iterative subdivision avoids recursion on noisy masks.
inline std::vector<LassoPoint> smoothObjectContour(std::vector<LassoPoint> points,const std::atomic<bool>* cancel=nullptr){
    if(points.size()>1&&points.front().x==points.back().x&&points.front().y==points.back().y)points.pop_back();
    if(points.size()<3)return points;
    if(points.size()>=4){auto first=std::min_element(points.begin(),points.end(),[](LassoPoint a,LassoPoint b){return a.x==b.x?a.y<b.y:a.x<b.x;});std::rotate(points.begin(),first,points.end());auto open=points;open.push_back(open.front());std::vector<uint8_t> keep(open.size());keep.front()=keep.back()=1;std::vector<std::pair<size_t,size_t>> stack{{0,open.size()-1}};uint64_t work=0;
        while(!stack.empty()){imageOperationCancelled(cancel);auto segment=stack.back();stack.pop_back();size_t a=segment.first,b=segment.second;if(b<=a+1)continue;double dx=open[b].x-open[a].x,dy=open[b].y-open[a].y,length=std::hypot(dx,dy),greatest=0;size_t farthest=a+1;
            for(size_t i=a+1;i<b;++i){if(++work>8000000)throw std::runtime_error("Object outline exceeds the preview complexity budget.");double distance=length>0?std::abs(dy*open[i].x-dx*open[i].y+open[b].x*open[a].y-open[b].y*open[a].x)/length:std::hypot(open[i].x-open[a].x,open[i].y-open[a].y);if(distance>greatest){greatest=distance;farthest=i;}}
            if(greatest>1.6){keep[farthest]=1;stack.push_back({farthest,b});stack.push_back({a,farthest});}}
        std::vector<LassoPoint> simplified;for(size_t i=0;i+1<open.size();++i)if(keep[i])simplified.push_back(open[i]);if(simplified.size()>=3)points.swap(simplified);
    }
    for(int pass=0;pass<3;++pass){imageOperationCancelled(cancel);if(points.size()>8192)throw std::runtime_error("Object outline exceeds the preview complexity budget.");std::vector<LassoPoint> next;next.reserve(points.size()*2);for(size_t i=0;i<points.size();++i){auto a=points[i],b=points[(i+1)%points.size()];next.push_back({a.x*.75+b.x*.25,a.y*.75+b.y*.25});next.push_back({a.x*.25+b.x*.75,a.y*.25+b.y*.75});}points.swap(next);}return points;
}
// Retain exact binary pixels when smoothing is off; for the smooth path use
// the original tracing kernel and a winding-rule, 4x4 coverage rasterizer.
inline PixelSelectionPtr objectMaskSelection(const std::vector<uint8_t>& bytes,int width,int height,bool smooth,const std::atomic<bool>* cancel=nullptr){
    imageOperationCancelled(cancel);checkSize(width,height);if(bytes.size()!=size_t(width)*height)throw std::runtime_error("Invalid object mask.");if(!smooth)return binarySelection(bytes,width,height);
    int32_t *rawPoints=nullptr,*rawLoops=nullptr;size_t pointCount=0,loopCount=0;int status=wand_trace(bytes.data(),width,height,&rawPoints,&pointCount,&rawLoops,&loopCount);std::unique_ptr<int32_t,decltype(&std::free)> points(rawPoints,&std::free),loops(rawLoops,&std::free);imageOperationCancelled(cancel);
    if(status==-2)throw std::runtime_error("That selection is too detailed to outline. Try a different Tolerance, or turn on Contiguous.");if(status)throw std::runtime_error("There is not enough memory to make that selection.");if(!loopCount)return {};
    std::vector<std::vector<LassoPoint>> paths;size_t position=0,total=0;for(size_t i=0;i<loopCount;++i){imageOperationCancelled(cancel);int n=loops.get()[i];if(n<0||size_t(n)>pointCount-position)throw std::runtime_error("Invalid object outline.");std::vector<LassoPoint> path;path.reserve(size_t(n));for(int j=0;j<n;++j){size_t k=position+size_t(j);path.push_back({double(points.get()[2*k]),double(points.get()[2*k+1])});}position+=size_t(n);path=smoothObjectContour(std::move(path),cancel);total+=path.size();if(total>65536)throw std::runtime_error("Object outline exceeds the preview complexity budget.");paths.push_back(std::move(path));}if(position!=pointCount)throw std::runtime_error("Invalid object outline.");auto result=lassoContours(paths,true,width,height,cancel);return result->empty()?PixelSelectionPtr{}:result;
}
}
