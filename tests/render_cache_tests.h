// Compare cached frames against the uncached export path, including invalidation.
static void renderCacheTests(){
    Document d;d.width=73;d.height=59;d.active=1;
    d.layers.push_back(layer(73,59,solid(40,70,95)));
    auto l=layer(41,37,{});l.x=4.375;l.y=3.125;l.width=62.5;l.height=47.75;l.rotation=13.25;l.maskLinked=false;
    l.mask=std::make_shared<GrayImage>(41,37);
    for(int y=0;y<37;++y)for(int x=0;x<41;++x){l.image->at(x,y)=solid(uint8_t(x*6),uint8_t(y*6),uint8_t(x*y),uint8_t((x*17+y*13)%256));l.mask->at(x,y)=uint8_t((x*23+y*29)%256);}
    d.layers.push_back(l);CompositeCache cache;
    auto equal=[&]{auto a=composite(d,&cache),b=composite(d);return memcmp(a.pixels.data(),b.pixels.data(),a.pixels.size()*4)==0;};
    check(equal()&&cache.raster,"source cache cold frame equals uncached export");
    auto raster=cache.raster.get();bool all=true;
    for(int i=0;i<120;++i){auto p=static_cast<Placement>(l);p.x+=i*.375-20;p.y+=std::sin(i*.3)*9;p.rotation=i*3.125;p.flipX=i%2!=0;p.flipY=i%3==0;setMaskPlacement(d.layers[1],p);d.layers[1].blend=Blend(i%BlendCount);d.layers[1].opacity=(i%11)/10.;all&=equal();}
    check(all&&cache.raster.get()==raster,"120 mask transforms and all blends reuse source cache with exact pixels");
    d.layers[1].opacity=1;d.layers[1].maskEnabled=false;check(equal(),"cached source supports disabling mask");
    d.layers[1].maskEnabled=true;d.layers[1].mask=std::make_shared<GrayImage>(3,7,uint8_t(128));check(equal(),"mask buffer replacement never reuses stale coverage");
    d.layers[1].image=std::make_shared<Image>(*l.image);d.layers[1].image->at(12,12)=solid(255,0,0);check(equal()&&cache.source==d.layers[1].image,"source replacement invalidates cache");
    d.layers[1].image->at(13,13)=solid(0,255,0);++d.revision;check(equal()&&cache.revision==d.revision,"revision invalidates cache after in-place pixel edit");
    bool transforms=true;for(int i=0;i<16;++i){auto& a=d.layers[1];a.x+=.13;a.y-=.17;a.width+=.23;a.rotation+=11;a.flipX=i%2!=0;a.flipY=i%3==0;a.sampling=i%4==0?LayerSampling::Nearest:LayerSampling::Smooth;transforms&=equal();}check(transforms,"source geometry flips and nearest changes invalidate cache");
    d.width=81;d.height=61;check(equal()&&cache.width==81&&cache.height==61,"canvas resize invalidates cache");
    d.active=0;check(equal()&&!cache.raster,"aligned active layer releases previous cache");
    d.active=1;check(equal(),"switching active layer rebuilds exact cache");
    Image partial(d.width,d.height);for(auto& p:partial.pixels)p=solid(1,2,3);auto before=partial;
    compositeRegion(d,partial,{5,6,20,21},&cache);compositeRegion(d,before,{5,6,20,21});check(memcmp(partial.pixels.data(),before.pixels.data(),partial.pixels.size()*4)==0,"partial repaint bypasses complete-frame cache");
    Document empty;empty.width=1;empty.height=1;composite(empty,&cache);check(!cache.raster&&!cache.source,"closing document releases cached assets");
}
