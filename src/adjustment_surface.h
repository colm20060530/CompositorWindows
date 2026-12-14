// MIT LiveMaskRenderer.swift adjust/drawComposite translated to CPU surfaces.
// Included inside comp after ClipPixelRenderer. Color-only scenes keep the old
// streaming compositor. Only visible spatial adjustments need intermediate frames.
static bool hasSpatialAdjustment(const Document& d){
    for(const auto& row:layerEntries(d))if(row.visible&&row.opacity>0){const auto& l=d.layers[row.index];if(l.adjustment&&spatialAdjustment(l.adjustment->kind))return true;}return false;
}
PixelRect adjustmentDirtyRegion(const Document& d,PixelRect region){
    // Complete document support avoids seams between adjacent partial paints,
    // including chained blurs and a blur inside an opaque clipping working surface.
    if(!region.empty()&&(hasSpatialAdjustment(d)||std::any_of(d.layers.begin(),d.layers.end(),[](const Layer& l){return l.effects&&l.effects->visible();})))return {0,0,d.width,d.height};return region;
}
template<class F>static void adjustmentRows(const ClipPixelRenderer& prepared,int height,F action){
    spatialblur::lines(height,0,nullptr,[&](int first,int last){auto renderer=prepared;action(renderer,first,last);});
}
static Pixel mixSurfaceAdjustment(const ClipPixelRenderer::Entry& e,Pixel original,Pixel changed,double weight){
    if(weight<=0)return original;
    if(e.layer->blend!=Blend::Normal){
        auto base=original,top=changed;
        auto opaque=[](Pixel& p){unsigned a=p.a;for(int c=0;c<3;++c)(&p.b)[c]=a?uint8_t(std::min(255u,(unsigned((&p.b)[c])*255+a/2)/a)):0;p.a=255;};
        opaque(base);opaque(top);changed=over(base,top,1,e.layer->blend);
        for(int c=0;c<3;++c)(&changed.b)[c]=uint8_t((unsigned((&changed.b)[c])*original.a+127)/255);changed.a=original.a;
    }
    if(weight==1)return changed;
    for(int c=0;c<4;++c)(&original.b)[c]=roundedByte((&original.b)[c]+((&changed.b)[c]-(&original.b)[c])*weight);return original;
}
static void adjustSurface(const ClipPixelRenderer& prepared,int index,Image& image,bool folders){
    const auto& entry=prepared.entries[index];if(entry.opacity==0||entry.adjustment->identity)return;
    if(!spatialAdjustment(entry.adjustment->kind)){
        adjustmentRows(prepared,image.height,[&](auto& renderer,int first,int last){for(int y=first;y<last;++y)for(int x=0;x<image.width;++x){renderer.point(x+.5,y+.5,true);image.at(x,y)=renderer.adjusted(index,image.at(x,y),folders);}});return;
    }
    const auto& settings=entry.adjustment->tone;
    auto changed=entry.adjustment->kind==AdjustmentKind::GaussianBlur?spatialblur::gaussian(image,settings.values[0]):spatialblur::motion(image,settings.values[1],settings.values[0]);
    adjustmentRows(prepared,image.height,[&](auto& renderer,int first,int last){const auto& e=renderer.entries[index];for(int y=first;y<last;++y)for(int x=0;x<image.width;++x){double weight=e.opacity*(e.mask?e.mask->coverage(x+.5+prepared.originX,y+.5+prepared.originY):1);if(folders)for(const auto& folder:e.folders)weight*=folder.coverage(x+.5+prepared.originX,y+.5+prepared.originY);image.at(x,y)=mixSurfaceAdjustment(e,image.at(x,y),changed->at(x,y),weight);}});
}
static void compositeAdjustmentSurface(const Document& d,Image& out,PixelRect region,int originX=0,int originY=0){
    ClipPixelRenderer prepared(d);prepared.originX=originX;prepared.originY=originY;Image result(out.width,out.height);
    for(int index:prepared.visible){
        if(prepared.stacked[index])continue;const auto& entry=prepared.entries[index];
        if(entry.adjustment){if(entry.source<0)adjustSurface(prepared,index,result,true);continue;}
        if(!prepared.stacks[index].empty()){
            Image group(out.width,out.height);std::vector<uint8_t> alpha(group.pixels.size());
            adjustmentRows(prepared,out.height,[&](auto& renderer,int first,int last){for(int y=first;y<last;++y)for(int x=0;x<out.width;++x){renderer.point(x+.5,y+.5,true);auto p=ClipPixelRenderer::attenuate(renderer.own(index),entry.opacity);alpha[size_t(y)*out.width+x]=p.a;unsigned a=p.a;for(int c=0;c<3;++c)(&p.b)[c]=a?uint8_t(std::min(255u,(unsigned((&p.b)[c])*255+a/2)/a)):0;p.a=255;group.at(x,y)=p;}});
            for(int child:prepared.stacks[index]){
                if(prepared.entries[child].adjustment)adjustSurface(prepared,child,group,false);
                else adjustmentRows(prepared,out.height,[&](auto& renderer,int first,int last){const auto& e=renderer.entries[child];for(int y=first;y<last;++y)for(int x=0;x<out.width;++x){renderer.point(x+.5,y+.5,true);group.at(x,y)=ClipPixelRenderer::blendOver(group.at(x,y),renderer.own(child),e.opacity,e.layer->blend);}});
            }
            layer_restore_alpha(reinterpret_cast<uint8_t*>(group.pixels.data()),size_t(out.width)*4,alpha.data(),out.width,out.width,out.height);
            adjustmentRows(prepared,out.height,[&](auto& renderer,int first,int last){const auto& e=renderer.entries[index];for(int y=first;y<last;++y)for(int x=0;x<out.width;++x){double mask=1;for(const auto& folder:e.folders)mask*=folder.coverage(x+.5+prepared.originX,y+.5+prepared.originY);result.at(x,y)=ClipPixelRenderer::blendOver(result.at(x,y),ClipPixelRenderer::attenuate(group.at(x,y),mask),1,e.layer->blend);}});
        }else{
            adjustmentRows(prepared,out.height,[&](auto& renderer,int first,int last){const auto& e=renderer.entries[index];for(int y=first;y<last;++y)for(int x=0;x<out.width;++x){renderer.point(x+.5,y+.5,true);auto p=e.source>=0?ClipPixelRenderer::attenuate(renderer.own(index),renderer.coverage(e.source)/255.):renderer.raw(index);double mask=1;if(e.source<0&&e.mask)mask*=e.mask->coverage(x+.5+prepared.originX,y+.5+prepared.originY);for(const auto& folder:e.folders)mask*=folder.coverage(x+.5+prepared.originX,y+.5+prepared.originY);result.at(x,y)=ClipPixelRenderer::blendOver(result.at(x,y),ClipPixelRenderer::attenuate(p,mask),e.opacity,e.layer->blend);}});
        }
    }
    for(int y=region.top;y<region.bottom;++y)std::copy_n(&result.at(region.left,y),region.right-region.left,&out.at(region.left,y));
}
