#pragma once
#include "pixel_move.h"
#include "camera_raw_rows.h"
namespace comp {
// Worker-owned incremental preview. Never expose its mutable raster/output to
// the UI. The ordinary commit path remains the reference for cropping/growth.
class PixelMovePreview {
    std::shared_ptr<const PixelMove> move_;
    std::shared_ptr<Image> raster_;
    std::unique_ptr<Image> output_;
    PixelRect previous_{};
    bool fixedBounds_=false;
    static bool fullAlphaBounds(const Image& image){
        bool left=false,right=false,top=false,bottom=false;
        for(int y=0;y<image.height;++y){left|=image.at(0,y).a!=0;right|=image.at(image.width-1,y).a!=0;}
        for(int x=0;x<image.width;++x){top|=image.at(x,0).a!=0;bottom|=image.at(x,image.height-1).a!=0;}
        return left&&right&&top&&bottom;
    }
public:
    struct Frame {std::shared_ptr<Image> image;PixelRect dirty;bool incremental=false;};
    void reset(){move_.reset();raster_.reset();output_.reset();previous_={};fixedBounds_=false;}
    Frame render(std::shared_ptr<const PixelMove> move,int dx,int dy){
        if(std::abs(double(dx))>1000000||std::abs(double(dy))>1000000)throw std::runtime_error("Invalid pixel move offset.");
        const auto& d=move->before;const auto& l=d.layers[d.active];
        const auto& base=move->duplicate?*l.image:*move->holed;
        if(move_!=move){reset();move_=move;fixedBounds_=fullAlphaBounds(base);}
        resizepixels::Map map(l);
        double sx=pixelmove::snap((map.c*dx+map.s*dy)/l.width*l.image->width*(l.flipX?-1:1));
        double sy=pixelmove::snap((-map.s*dx+map.c*dy)/l.height*l.image->height*(l.flipY?-1:1));
        double tx=move->lift.left+sx,ty=move->lift.top+sy;
        PixelRect full{0,0,d.width,d.height};
        // Source expansion/cropping changes sampling and mask grids. Use the
        // complete path there, then start a fresh incremental frame on reentry.
        if(!fixedBounds_||(!dx&&!dy)||std::max(std::abs(tx),std::abs(ty))>100000000){
            raster_.reset();output_.reset();previous_={};return {std::make_shared<Image>(composite(movedPixels(*move,dx,dy))),full,false};
        }
        PixelRect target{int(std::floor(tx)),int(std::floor(ty)),int(std::ceil(tx+move->lifted->width)),int(std::ceil(ty+move->lifted->height))};
        target=pixelmove::intersection(target,move->extent);
        if(!target.empty()&&(target.left<0||target.top<0||target.right>base.width||target.bottom>base.height)){
            raster_.reset();output_.reset();previous_={};return {std::make_shared<Image>(composite(movedPixels(*move,dx,dy))),full,false};
        }
        bool incremental=bool(raster_&&output_);
        if(!raster_)raster_=std::make_shared<Image>(base);
        if(!previous_.empty())for(int y=previous_.top;y<previous_.bottom;++y)std::copy_n(&base.at(previous_.left,y),previous_.right-previous_.left,&raster_->at(previous_.left,y));
        bool whole=sx==std::round(sx)&&sy==std::round(sy);
        cameraRawRows(std::max(0,target.right-target.left),std::max(0,target.bottom-target.top),0,[&](int first,int last){for(int y=target.top+first;y<target.top+last;++y)for(int x=target.left;x<target.right;++x){
            auto s=pixelmove::sample(*move->lifted,x+.5-tx,y+.5-ty,whole);auto& p=raster_->at(x,y);
            for(int k=0;k<4;++k)(&p.b)[k]=uint8_t(std::min(255,int((&s.b)[k])+(int((&p.b)[k])*(255-s.a)+127)/255));
        }});
        ++raster_->contentVersion;
        auto next=d;next.layers[next.active].image=raster_;
        PixelRect dirty=full;
        if(!output_)output_=std::make_unique<Image>(composite(next));
        else {
            auto oldRegion=adjustmentDirtyRegion(next,canvasRegion(l,previous_,d.width,d.height)),newRegion=adjustmentDirtyRegion(next,canvasRegion(l,target,d.width,d.height));
            // Separate rectangles keep long pointer jumps from repainting the
            // entire space between destinations. Recompose all layers in each.
            compositeRegion(next,*output_,oldRegion);
            if(oldRegion.left!=newRegion.left||oldRegion.top!=newRegion.top||oldRegion.right!=newRegion.right||oldRegion.bottom!=newRegion.bottom)compositeRegion(next,*output_,newRegion);
            dirty=pixelmove::unite(oldRegion,newRegion);
        }
        previous_=target;
        // Immutable frame snapshot: a slow UI can retain any prior result while
        // the worker updates its next frame, without races or overwritten pixels.
        return {std::make_shared<Image>(*output_),dirty,incremental};
    }
};
}
