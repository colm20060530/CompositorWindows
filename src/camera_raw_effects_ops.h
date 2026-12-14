// Included in namespace comp after tonalImage, so the basic grade and effects
// share one source image and the selection is blended exactly once at the end.
template<class Rows>inline void cameraRawParallelRows(int width,int height,int workers,Rows rows){
    cameraRawRows(width,height,workers,rows);
}
inline std::shared_ptr<Image> cameraRawEffectsImage(const Layer& source,const ToneSettings& settings,const PixelSelectionPtr& selection,int width,int height,const std::atomic<bool>* cancel,int workers,double unitsPerPixel,int rawVisualize,bool rawSharpenMask,CameraRawPreviewCache* cache){
    auto base=settings;base.rawGeometry=CameraRawGeometry{};base.rawOptics=CameraRawOptics{};base.rawEffects=CameraRawEffects{};base.rawDetail=CameraRawDetail{};base.rawDetail.enabled=false;base.range=0;
    if(rawSharpenMask){base.rawCalibration=CameraRawCalibration{};base.rawCurve=CameraRawCurve{};base.rawMixer=CameraRawMixer{};base.rawGrading=CameraRawGrading{};rawVisualize=-1;}
    auto detailKey=base;if(!rawSharpenMask)detailKey.rawEffects=settings.rawEffects;
    auto prepared=cache?cache->find(cache->detail,source,detailKey,unitsPerPixel,rawVisualize):nullptr;
    auto canceled=+[](void* context)->int{return context&&static_cast<const std::atomic<bool>*>(context)->load()?1:0;};
    bool ok=true;
    if(prepared){++cache->detailHits;}else {
    auto color=cache?cache->find(cache->color,source,base,unitsPerPixel,rawVisualize):nullptr;
    if(color){++cache->colorHits;}else {
        auto graded=tonalImage(source,base,{},width,height,cancel,workers,unitsPerPixel,0,rawVisualize);
        color=graded==source.image?std::make_shared<Image>(*graded):std::move(graded);
        cameraRawParallelRows(color->width,color->height,workers,[&](int first,int last){for(int y=first;y<last;++y){levelsCancelled(cancel);for(int x=0;x<color->width;++x)std::swap(color->at(x,y).r,color->at(x,y).b);}});
        levelsCancelled(cancel);if(cache){cache->put(cache->color,source,base,unitsPerPixel,rawVisualize,color);++cache->colorBuilds;}
    }
    auto out=std::make_shared<Image>(*color);
    auto& fx=settings.rawEffects;const auto& v=fx.values;
    if(!rawSharpenMask&&!fx.identity())ok=rawfastbasic::camera_raw_effects_checked(reinterpret_cast<uint8_t*>(out->pixels.data()),size_t(out->width),size_t(out->height),size_t(out->width)*4,v[0],v[1],v[2],v[3],fx.glowStyle,v[4],v[5],v[6],v[7],v[8],v[9],v[10],v[11],fx.vignetteStyle,1/unitsPerPixel,canceled,const_cast<std::atomic<bool>*>(cancel))!=0;
    levelsCancelled(cancel);if(!ok)throw std::runtime_error("Could not allocate Camera Raw effects workspace. Original pixels were retained.");
    if(!rawSharpenMask&&fx.enabled&&v[12]>0)cameraRawParallelRows(out->width,out->height,workers,[&](int first,int last){for(int y=first;y<last;++y){levelsCancelled(cancel);auto row=&out->at(0,y);
        adjust_grain(reinterpret_cast<uint8_t*>(row),size_t(out->width),1,size_t(out->width)*4,v[12],.5+v[13]/100*19.5,v[14],settings.seed,0,y*unitsPerPixel,unitsPerPixel);
    }});
    levelsCancelled(cancel);prepared=std::move(out);if(cache){cache->put(cache->detail,source,detailKey,unitsPerPixel,rawVisualize,prepared);++cache->detailBuilds;}
    }
    if(!rawSharpenMask&&!settings.rawOptics.identity()){
        auto opticsKey=detailKey;opticsKey.rawOptics=settings.rawOptics;
        auto optical=cache?cache->find(cache->optics,source,opticsKey,unitsPerPixel,rawVisualize):nullptr;
        if(optical){++cache->opticsHits;}else{
            auto working=std::make_shared<Image>(*prepared);auto o=settings.rawOptics.normalized();auto& v=o.values;
            auto k=o.distortionK();if(k!=0){auto copy=std::make_shared<Image>(*working);cameraRawParallelRows(working->width,working->height,workers,[&](int first,int last){for(int y=first;y<last;++y){levelsCancelled(cancel);lens_distort_rows(reinterpret_cast<const uint8_t*>(copy->pixels.data()),reinterpret_cast<uint8_t*>(working->pixels.data()),working->width,working->height,size_t(working->width)*4,k,size_t(y),size_t(y+1));}});}
            if(o.chromatic){auto copy=std::make_shared<Image>(*working);cameraRawParallelRows(working->width,working->height,workers,[&](int first,int last){for(int y=first;y<last;++y){levelsCancelled(cancel);camera_raw_optics_chromatic_rows(reinterpret_cast<const uint8_t*>(copy->pixels.data()),reinterpret_cast<uint8_t*>(working->pixels.data()),working->width,working->height,size_t(working->width)*4,size_t(y),size_t(y+1));}});}
            double vignette=v[9]+(o.profile?v[1]/100*35:0);
            cameraRawParallelRows(working->width,working->height,workers,[&](int first,int last){for(int y=first;y<last;++y){levelsCancelled(cancel);camera_raw_optics_color_rows(reinterpret_cast<uint8_t*>(working->pixels.data()),working->width,working->height,size_t(working->width)*4,v[3],v[4],v[5],v[6],v[7],v[8],vignette,v[10],size_t(y),size_t(y+1));}});
            levelsCancelled(cancel);optical=std::move(working);if(cache){cache->put(cache->optics,source,opticsKey,unitsPerPixel,rawVisualize,optical);++cache->opticsBuilds;}
        }prepared=std::move(optical);
    }
    // Neither detail, Alt mask nor feather blending may modify a cached stage.
    auto out=cache?std::make_shared<Image>(*prepared):std::move(prepared);
    const auto activeDetail=settings.rawDetail.enabled?settings.rawDetail:CameraRawDetail{};const auto& d=activeDetail.values;auto rgba=reinterpret_cast<uint8_t*>(out->pixels.data());
    if(rawSharpenMask)ok=adjust_camera_raw_sharpen_mask_overlay_checked(rgba,size_t(out->width),size_t(out->height),size_t(out->width)*4,d[1],d[2],d[3],1/unitsPerPixel,canceled,const_cast<std::atomic<bool>*>(cancel))!=0;
    else if(!settings.rawDetail.identity())ok=adjust_camera_raw_detail_checked(rgba,size_t(out->width),size_t(out->height),size_t(out->width)*4,d[0],d[1],d[2],d[3],d[4],d[5],d[6],d[7],d[8],d[9],1/unitsPerPixel,canceled,const_cast<std::atomic<bool>*>(cancel))!=0;
    levelsCancelled(cancel);if(!ok)throw std::runtime_error("Could not allocate Camera Raw detail workspace. Original pixels were retained.");
    cameraRawParallelRows(out->width,out->height,workers,[&](int first,int last){for(int y=first;y<last;++y){levelsCancelled(cancel);auto row=&out->at(0,y);
        for(int x=0;x<out->width;++x){auto& p=row[x];std::swap(p.r,p.b);if(selection){auto original=source.image->at(x,y);double coverage=levelsCoverage(source,selection,width,height,x,y)/255.;for(int c=0;c<4;++c)(&p.b)[c]=uint8_t(std::lround((&original.b)[c]+((&p.b)[c]-(&original.b)[c])*coverage));}}
    }});
    return out;
}
