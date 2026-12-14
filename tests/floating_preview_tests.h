#pragma once
#include "../src/floating_preview.h"
static void floatingPreviewTests(){
    auto same=[](const Image& a,const Image& b){return a.width==b.width&&a.height==b.height&&!std::memcmp(a.pixels.data(),b.pixels.data(),a.pixels.size()*4);};
    Document d;d.id=newID();d.width=180;d.height=130;d.active=0;d.layers={layer(80,60,solid(100,140,220,180))};d.layers[0].x=20;d.layers[0].y=20;d.pixelSelection=featherPixelSelection(marqueeSelection({40,35,60,55},MarqueeShape::Ellipse,true,180,130),2,180,130);
    for(int angle:{0,23,90})for(bool flip:{false,true}){
        auto doc=d;doc.layers[0].rotation=angle;doc.layers[0].flipX=flip;addMask(doc.layers[0],true);auto f=beginFloatingTransform(doc,L"Preview");FloatingTransformPreview raster;InteractiveLayerPreview scene;
        auto first=raster.render(f,f->placement);check(first.layers[0].image==doc.layers[0].image,"floating cached entry retains exact uncut source");
        for(int i=0;i<9;++i){auto p=f->placement;p.x+=i*7-8;p.y+=i*3;p.rotation=i*17;p.width*=1+i*.13;p.height*=1+i*.07;p.flipX=i%2!=0;p.flipY=i%3==1;p.sampling=LayerSampling(i%3);
            auto current=raster.render(f,p);auto expected=mergedFloatingTransform(*f,p);check(same(*current.layers[current.active].image,*expected.layers[expected.active].image)&&samePlacement(current.layers[current.active],expected.layers[expected.active]),"cached floating raster equals full-resolution merge across geometry sampling masks and source transforms");
            auto frame=scene.render(doc,current.layers[current.active],false,1,raster.changed);check(frame&&same(*frame,composite(expected)),"floating partial canvas repaint equals full composite with no stale fringe pixels");
        }
        check(raster.baseBuilds==1,"floating hole and mask reductions are prepared once across consecutive frames");
        auto p=f->placement;p.x+=8;auto frame=raster.render(f,p);auto retained=frame.layers[frame.active].image;auto copy=*retained;p.rotation=41;raster.render(f,p,true);check(same(copy,*retained),"published floating preview rasters stay immutable across subsequent worker frames");
    }
    auto f=beginFloatingTransform(d,L"Preview");FloatingTransformPreview raster;auto p=f->placement;p.x+=10;raster.render(f,p);p.x+=1;auto current=raster.render(f,p);check(raster.changed&&raster.sampledPixels<d.layers[0].image->pixels.size()/2,"small floating gesture resamples its local footprint and emits a bounded dirty rectangle");
    p.width*=1.37;p.rotation=31;auto low=raster.render(f,p,true);auto refined=raster.render(f,p,false);auto expected=mergedFloatingTransform(*f,p);check(same(*refined.layers[0].image,*expected.layers[0].image)&&samePlacement(low.layers[0],refined.layers[0]),"pointer release refines interpolation without moving final geometry");
    raster.render(f,f->placement);p.x+=1;raster.render(f,p);check(!raster.changed,"returning from exact original display forces repaint before partial updates resume");
    Document large;large.id=newID();large.width=2048;large.height=1536;large.active=0;large.layers={layer(2048,1536,solid(80,120,160))};
    for(int y=0;y<1536;++y)for(int x=0;x<2048;++x)large.layers[0].image->at(x,y)=solid(uint8_t(x%255),uint8_t(y%255),uint8_t((x+y)%255));
    large.pixelSelection=marqueeSelection({700,500,1100,800},MarqueeShape::Rectangle,false,2048,1536);auto big=beginFloatingTransform(large,L"Preview");
    auto pose=[&](int mode,int i){auto q=big->placement;q.x+=30+i*3;q.y+=12+i;if(mode==1){q.width+=20+i*4;q.height+=10+i*2;}if(mode==2)q.rotation=7+i*3;return q;};
    FloatingTransformPreview stable;auto a=stable.render(big,pose(0,0));auto b=stable.render(big,pose(0,1));check(stable.baseBuilds==1&&a.layers[0].image->width==2048&&b.layers[0].image->width==2048,"large floating source retains complete original resolution during gestures");
    bool unchanged=true;for(int y=0;y<100;++y)for(int x=0;x<100;++x)unchanged&=!std::memcmp(&a.layers[0].image->at(x,y),&b.layers[0].image->at(x,y),4);check(unchanged,"moving bounded preview cannot resample unrelated source pixels into a flicker");
    for(int mode=0;mode<3;++mode){
        InteractiveLayerPreview oldScene;auto first=mergedFloatingTransform(*big,pose(mode,0),false);oldScene.render(large,first.layers[0],false,.5);
        auto start=std::chrono::steady_clock::now();for(int i=1;i<=8;++i){auto frame=mergedFloatingTransform(*big,pose(mode,i),false);oldScene.render(large,frame.layers[0],false,.5);}double oldTime=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/8;
        FloatingTransformPreview optimized;InteractiveLayerPreview newScene;auto warm=optimized.render(big,pose(mode,0),true);newScene.render(large,warm.layers[0],false,.5,optimized.changed);
        start=std::chrono::steady_clock::now();for(int i=1;i<=8;++i){auto frame=optimized.render(big,pose(mode,i),true);newScene.render(large,frame.layers[0],false,.5,optimized.changed);}double newTime=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/8;
        check(optimized.baseBuilds==1,"large repeated floating gestures reuse source preparation");
        std::cout<<"BENCHMARK 2048x1536 / 400x300 selection / "<<(mode==0?"move":mode==1?"resize":"rotate")<<": previous "<<oldTime<<" ms/frame; optimized "<<newTime<<" ms/frame\n";
    }
}
