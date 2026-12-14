#pragma once
#include "core.h"
#include <d2d1.h>
#include <d2d1helper.h>
#include <wrl/client.h>

namespace comp {
// Follows TiledLayerRenderer.swift's overlapping-piece principle for the
// final Windows canvas upload. The CPU compositor remains full resolution.
class CanvasBitmap {
    using Bitmap=Microsoft::WRL::ComPtr<ID2D1Bitmap>;
    struct Tile {
        PixelRect interior,upload,dirty;
        Bitmap bitmap;
    };
    static constexpr int tileSide=1024;
    static constexpr uint64_t singleBitmapPixels=32000000;
    int width_=0,height_=0;
    bool tiled_=false;
    std::vector<Tile> tiles_;

    static PixelRect intersection(PixelRect a,PixelRect b){
        return {std::max(a.left,b.left),std::max(a.top,b.top),
            std::min(a.right,b.right),std::min(a.bottom,b.bottom)};
    }
    static bool intersects(D2D1_RECT_F a,D2D1_RECT_F b){
        return a.left<b.right&&b.left<a.right&&a.top<b.bottom&&b.top<a.bottom;
    }
    void initialize(const Image& image,int textureSide){
        width_=image.width;
        height_=image.height;
        tiled_=width_>textureSide||height_>textureSide||uint64_t(width_)*height_>singleBitmapPixels;
        const int step=tiled_?std::max(1,std::min(tileSide,textureSide-2)):std::max(width_,height_);
        for(int y=0;y<height_;y+=step){
            for(int x=0;x<width_;x+=step){
                PixelRect interior{x,y,std::min(x+step,width_),std::min(y+step,height_)};
                // One neighbour for Direct2D's final bilinear sampling. The
                // clip below draws just the interior so alpha is blended once.
                PixelRect upload=tiled_?PixelRect{std::max(0,x-1),std::max(0,y-1),
                    std::min(width_,interior.right+1),std::min(height_,interior.bottom+1)}:interior;
                tiles_.push_back({interior,upload,{},{}});
            }
        }
    }
public:
    void Reset(){
        tiles_.clear();
        width_=height_=0;
        tiled_=false;
    }
    ID2D1Bitmap* Get()const{return tiles_.empty()?nullptr:tiles_.front().bitmap.Get();}
    explicit operator bool()const{return !tiles_.empty();}
    size_t residentTiles()const{
        return size_t(std::count_if(tiles_.begin(),tiles_.end(),[](const Tile& tile){return bool(tile.bitmap);}));
    }
    void update(const Image& image,PixelRect region){
        if(image.width!=width_||image.height!=height_){Reset();return;}
        for(auto& tile:tiles_){
            if(!tile.bitmap)continue;
            const auto changed=intersection(tile.upload,region);
            if(changed.empty())continue;
            if(tile.dirty.empty())tile.dirty=changed;
            else tile.dirty={std::min(tile.dirty.left,changed.left),std::min(tile.dirty.top,changed.top),
                std::max(tile.dirty.right,changed.right),std::max(tile.dirty.bottom,changed.bottom)};
        }
    }
    bool draw(ID2D1RenderTarget* target,const Image& image,D2D1_RECT_F bounds,D2D1_RECT_F viewport,
        D2D1_RECT_F dirty,D2D1_BITMAP_INTERPOLATION_MODE interpolation){
        if(image.width<1||image.height<1)return false;
        bool complete=true;
        if(image.width!=width_||image.height!=height_){
            Reset();
            initialize(image,int(target->GetMaximumBitmapSize()));
        }
        const float scaleX=(bounds.right-bounds.left)/width_;
        const float scaleY=(bounds.bottom-bounds.top)/height_;
        auto mapped=[&](PixelRect rect){
            return D2D1::RectF(bounds.left+rect.left*scaleX,bounds.top+rect.top*scaleY,
                bounds.left+rect.right*scaleX,bounds.top+rect.bottom*scaleY);
        };
        for(auto& tile:tiles_){
            const auto clip=tiled_?mapped(tile.interior):bounds;
            if(tiled_&&!intersects(clip,viewport)){tile.bitmap.Reset();continue;}
            if(!intersects(clip,dirty))continue;
            if(tile.bitmap&&!tile.dirty.empty()){
                const auto a=tile.dirty;
                auto region=D2D1::RectU(a.left-tile.upload.left,a.top-tile.upload.top,
                    a.right-tile.upload.left,a.bottom-tile.upload.top);
                if(FAILED(tile.bitmap->CopyFromMemory(&region,&image.at(a.left,a.top),width_*4)))tile.bitmap.Reset();
            }
            tile.dirty={};
            if(!tile.bitmap){
                const auto a=tile.upload;
                const auto properties=D2D1::BitmapProperties(
                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED));
                if(FAILED(target->CreateBitmap(D2D1::SizeU(a.right-a.left,a.bottom-a.top),
                    &image.at(a.left,a.top),width_*4,properties,&tile.bitmap))){
                    complete=false;
                    continue;
                }
            }
            if(tiled_)target->PushAxisAlignedClip(clip,D2D1_ANTIALIAS_MODE_ALIASED);
            target->DrawBitmap(tile.bitmap.Get(),tiled_?mapped(tile.upload):bounds,1,interpolation);
            if(tiled_)target->PopAxisAlignedClip();
        }
        return complete;
    }
};
}
