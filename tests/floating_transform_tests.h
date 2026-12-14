#pragma once
#include "../src/floating_transform.h"
#include "../src/layer_effects.h"
static void floatingTransformTests(const fs::path& root){
    Document d;d.id=newID();d.width=120;d.height=100;d.active=0;d.layers={layer(60,40,solid(40,90,180))};d.layers[0].x=10;d.layers[0].y=10;
    for(int y=0;y<40;++y)for(int x=0;x<60;++x)d.layers[0].image->at(x,y)=solid(uint8_t(x*4),uint8_t(y*6),25);
    d.pixelSelection=marqueeSelection({20,20,30,30},MarqueeShape::Rectangle,false,120,100);
    auto f=beginFloatingTransform(d,L"Floating Selection");check(f&&f->working.layers.size()==2&&f->working.active==1,"floating lift inserts document-coordinate temporary layer above source");
    check(f->lifted->width==10&&f->lifted->height==10&&f->placement.x==20&&f->placement.y==20,"floating selection raster uses exact document selection region");
    check(f->holed->at(15,15).a==0&&f->holed->at(0,0).a==255&&d.layers[0].image->at(15,15).a==255,"floating cut clones source and preserves the original immutable pixels");
    auto no=mergedFloatingTransform(*f,f->placement);check(no.layers[0].image==d.layers[0].image&&no.pixelSelection==d.pixelSelection,"floating no-op preserves exact raster and selection pointers");
    auto p=f->placement;p.x+=40;p.y+=20;auto moved=mergedFloatingTransform(*f,p);auto image=composite(moved);
    check(image.at(25,25).a==0&&image.at(65,45).r==d.layers[0].image->at(15,15).r,"floating integer move clears source once and draws original pixels at destination");
    check(moved.layers.size()==1&&moved.active==0&&moved.layers[0].id==d.layers[0].id,"floating merge restores source identity without a persistent temporary layer");
    check(moved.pixelSelection->contains(65,45)&&!moved.pixelSelection->contains(25,25),"floating selection translates with pixels");
    check(clipboardEqual(composite(mergedFloatingTransform(*f,p,false)),image),"full-size floating preview and final merge produce identical pixels");
    History history;history.push(d);auto state=moved;check(history.undo(state)&&state.layers[0].image==d.layers[0].image&&state.pixelSelection==d.pixelSelection&&!history.canUndo(),"one undo restores pixels and selection before the entire floating edit");
    check(history.redo(state)&&clipboardEqual(composite(state),image),"floating redo restores committed raster and placement");
    p=f->placement;p.width=20;p.height=20;p.x=75;p.y=60;p.sampling=LayerSampling::Nearest;
    auto scaled=mergedFloatingTransform(*f,p);image=composite(scaled);
    bool nearest=true;for(int y=0;y<20;++y)for(int x=0;x<20;++x){auto a=image.at(75+x,60+y),b=d.layers[0].image->at(10+x/2,10+y/2);nearest&=std::memcmp(&a,&b,4)==0;}
    check(nearest,"floating nearest-neighbor enlargement matches independent two-by-two pixel oracle");
    check(scaled.pixelSelection->contains(94.5,79.5)&&!scaled.pixelSelection->contains(95.5,80.5),"floating scaled selection matches transformed rectangle endpoints");
    p=f->placement;p.flipX=true;auto flipped=mergedFloatingTransform(*f,p);image=composite(flipped);
    bool mirrored=true;for(int y=0;y<10;++y)for(int x=0;x<10;++x){auto a=image.at(20+x,20+y),b=d.layers[0].image->at(19-x,10+y);mirrored&=std::memcmp(&a,&b,4)==0;}
    check(mirrored,"floating horizontal flip matches independent reflected-source oracle");
    p=f->placement;p.flipY=true;image=composite(mergedFloatingTransform(*f,p));check(image.at(22,22).g==d.layers[0].image->at(12,17).g,"floating vertical flip reflects selected source rows");
    p=f->placement;p.rotation=90;auto rotated=mergedFloatingTransform(*f,p);image=composite(rotated);check(image.at(22,22).r==d.layers[0].image->at(12,17).r&&image.at(22,22).g==d.layers[0].image->at(12,17).g,"floating right-angle rotation maps pixels around the selection center");
    for(int mode=0;mode<3;++mode){p=f->placement;p.x=70.25;p.y=50.75;p.width=15.5;p.height=12.25;p.rotation=27;p.sampling=LayerSampling(mode);auto out=mergedFloatingTransform(*f,p);bool premult=true;for(auto q:out.layers[0].image->pixels)premult&=q.b<=q.a&&q.g<=q.a&&q.r<=q.a;check(premult&&clipboardEqual(composite(out),composite(mergedFloatingTransform(*f,p,false))),"floating fractional rotated sampling remains premultiplied and agrees with preview");}
    auto masked=d;addMask(masked.layers[0],false);masked.layers[0].maskLinked=false;masked.layers[0].maskEnabled=false;masked.layers[0].opacity=.37;masked.layers[0].blend=Blend::Multiply;
    auto mf=beginFloatingTransform(masked,L"Float");p=mf->placement;p.x+=70;auto grown=mergedFloatingTransform(*mf,p);
    check(grown.layers[0].mask->width==grown.layers[0].image->width&&grown.layers[0].mask->at(grown.layers[0].mask->width-1,15)==255&&grown.layers[0].mask->at(0,0)==0,"floating extent growth pads a grid mask with white as upstream FloatingMerge");
    check(!grown.layers[0].maskEnabled&&!grown.layers[0].maskLinked&&grown.layers[0].opacity==.37&&grown.layers[0].blend==Blend::Multiply,"floating merge preserves disabled mask link flags opacity and blend metadata");
    masked.layers[0].maskPlacement=Placement{0,0,120,100};mf=beginFloatingTransform(masked,L"Float");p=mf->placement;p.x+=70;grown=mergedFloatingTransform(*mf,p);check(grown.layers[0].mask==masked.layers[0].mask&&sameTransform(*grown.layers[0].maskPlacement,*masked.layers[0].maskPlacement),"floating extent growth preserves independently placed mask asset and world pose");
    auto soft=d;soft.pixelSelection=featherPixelSelection(d.pixelSelection,3,120,100);auto sf=beginFloatingTransform(soft,L"Float");p=sf->placement;p.width*=1.5;p.height*=1.5;p.x+=25;p.rotation=23;auto softened=mergedFloatingTransform(*sf,p);
    check(softened.pixelSelection->feather==3&&softened.pixelSelection->softMask&&softened.layers[0].image!=soft.layers[0].image,"floating affine selection rebuilds feather at original document-pixel radius");
    check(mergedFloatingTransform(*sf,sf->placement).layers[0].image==soft.layers[0].image,"feathered no-op never loses alpha from splitting and recombining");
    auto offset=d;offset.pixelSelection=movedPixelSelection(d.pixelSelection,3,-2);auto of=beginFloatingTransform(offset,L"Float");p=of->placement;p.x+=10;p.flipX=true;auto os=floatingSelection(*of,p);check(os->contains(35,22)&&!os->contains(25,22),"floating mapping includes pre-existing selection offsets and reflection");
    for(int angle:{0,27,90})for(bool flip:{false,true}){
        auto t=d;t.layers[0].rotation=angle;t.layers[0].flipX=flip;t.layers[0].width=70;t.layers[0].height=50;auto tf=beginFloatingTransform(t,L"Float");p=tf->placement;p.x+=30;p.rotation=17;auto result=mergedFloatingTransform(*tf,p);validate(result);
        check(result.layers[0].rotation==angle&&result.layers[0].flipX==flip&&result.layers[0].sampling==t.layers[0].sampling,"floating resampling retains transformed original source pose and sampling");
    }
    auto styled=d;auto effects=std::make_shared<LayerEffects>();effects->items[int(EffectKind::Shadow)]=defaultEffect(EffectKind::Shadow);styled.layers[0].effects=effects;
    auto ef=beginFloatingTransform(styled,L"Float");p=ef->placement;p.x+=40;auto er=mergedFloatingTransform(*ef,p);
    check(er.layers[0].effects==effects&&clipboardEqual(composite(er),composite(mergedFloatingTransform(*ef,p,false))),"floating source styles survive merge and preview instead of being silently discarded");
    auto grouped=d;Layer group;group.id=newID();group.isGroup=true;group.name=L"Folder";group.width=120;group.height=100;grouped.layers[0].parentID=group.id;grouped.layers.insert(grouped.layers.begin(),group);grouped.active=1;
    auto gf=beginFloatingTransform(grouped,L"Float");p=gf->placement;p.x+=20;auto gr=mergedFloatingTransform(*gf,p);check(gr.layers.size()==2&&gr.layers[1].parentID==group.id&&gr.layers[0].id==group.id,"floating child merge retains original parent and folder structure");
    auto clipped=d;Layer base=layer(120,100,solid(255,255,255));clipped.layers[0].maskSourceID=base.id;clipped.layers.insert(clipped.layers.begin(),base);clipped.active=1;auto cf=beginFloatingTransform(clipped,L"Float");p=cf->placement;p.x+=20;check(mergedFloatingTransform(*cf,p).layers[1].maskSourceID==base.id,"floating merge retains original clipping relationship");
    auto proxy=mergedFloatingTransform(*f,p,false,nullptr,16);check(std::max(proxy.layers[0].image->width,proxy.layers[0].image->height)<=16&&samePlacement(proxy.layers[0],mergedFloatingTransform(*f,p).layers[0]),"bounded floating preview reduces raster only and preserves final document geometry");
    auto blocked=d;blocked.pixelSelection.reset();check(!beginFloatingTransform(blocked,L"Float"),"floating edit refuses missing selection");blocked=d;blocked.layers[0].visible=false;check(!beginFloatingTransform(blocked,L"Float"),"floating edit refuses hidden pixels");
    check(!canFloatSelection(d,true)&&!canFloatSelection(d,false,true),"floating pixels do not hijack mask or multiple-layer transforms");
    std::atomic<bool> cancel{true};rejects([&]{beginFloatingTransform(d,L"Float",&cancel);},"floating preparation obeys cancellation before allocating pixels");rejects([&]{mergedFloatingTransform(*f,p,true,&cancel);},"floating final merge obeys cancellation before changing original");
    p=f->placement;p.width=100000;rejects([&]{mergedFloatingTransform(*f,p);},"oversized floating extent is rejected before allocation");
    p=f->placement;p.x=80;auto result=mergedFloatingTransform(*f,p);auto path=root/L"floating-selection.comp";saveProject(result,path);auto reopened=loadProject(path);check(reopened.layers.size()==1&&reopened.layers[0].id==d.layers[0].id&&clipboardEqual(composite(result),composite(reopened)),"floating committed project saves and reopens without temporary layers or pixel loss");
}
