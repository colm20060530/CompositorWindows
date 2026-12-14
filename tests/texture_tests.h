#pragma once
#include "../src/tonal_ops.h"
static void textureTests(const fs::path& root){
    auto equal=[](const Image& a,const Image& b){return a.width==b.width&&a.height==b.height&&!std::memcmp(a.pixels.data(),b.pixels.data(),a.pixels.size()*4);};
    ToneSettings grain(ToneKind::Grain),noise(ToneKind::AddNoise);
    check(grain.valid()&&grain.values[0]==25&&grain.values[1]==1.5&&grain.values[2]==50&&!grain.identity(),"grain defaults and source ranges");
    check(noise.valid()&&noise.values[0]==10&&!noise.option&&!noise.gaussian,"noise starts at ten percent uniform color as upstream");
    auto gray=layer(512,512,solid(128,128,128));grain.seed=noise.seed=0x13579bdf;
    auto film=tonalImage(gray,grain,{},512,512),speckle=tonalImage(gray,noise,{},512,512);
    check(equal(*film,*tonalImage(gray,grain,{},512,512))&&equal(*speckle,*tonalImage(gray,noise,{},512,512)),"both textures repeat same seeded pattern");
    auto other=grain;other.seed++;auto otherNoise=noise;otherNoise.seed++;
    check(!equal(*film,*tonalImage(gray,other,{},512,512))&&!equal(*speckle,*tonalImage(gray,otherNoise,{},512,512)),"separate seeds give distinct grain and noise");
    bool neutral=true,color=false,uniformBounds=true;double sum=0,square=0;
    for(size_t i=0;i<film->pixels.size();++i){auto f=film->pixels[i],n=speckle->pixels[i];neutral&=f.r==f.g&&f.g==f.b;color|=n.r!=n.g||n.g!=n.b;uniformBounds&=n.r>=115&&n.r<=141;double d=n.r-128.;sum+=d;square+=d*d;}
    double mean=sum/speckle->pixels.size(),sd=std::sqrt(square/speckle->pixels.size()-mean*mean);
    check(neutral&&color,"grain is neutral brightness texture and color noise has independent RGB channels");
    check(uniformBounds&&std::abs(mean)<.1&&sd>7&&sd<8,"uniform noise independently has expected half-range and distribution");
    noise.option=true;auto mono=tonalImage(gray,noise,{},512,512);bool monoOK=true;for(auto p:mono->pixels)monoOK&=p.r==p.g&&p.g==p.b;check(monoOK&&!equal(*mono,*speckle),"monochromatic noise shares delta across gray channels");
    noise.gaussian=true;auto gaussian=tonalImage(gray,noise,{},512,512);bool tails=false;sum=square=0;for(auto p:gaussian->pixels){double d=p.r-128.;sum+=d;square+=d*d;tails|=std::abs(d)>13;}mean=sum/gaussian->pixels.size();sd=std::sqrt(square/gaussian->pixels.size()-mean*mean);
    check(tails&&std::abs(mean)<.1&&sd>8&&sd<9,"Gaussian noise has independently checked Box Muller mean spread and tails");
    auto smooth=grain;smooth.values[1]=12;smooth.values[2]=0;auto coarse=tonalImage(gray,smooth,{},512,512);auto rough=smooth;rough.values[2]=100;check(!equal(*coarse,*tonalImage(gray,rough,{},512,512)),"roughness changes original broad fine grain mixture");
    auto neighbour=[](const Image& im){double d=0;for(int y=0;y<im.height;++y)for(int x=1;x<im.width;++x)d+=std::abs(int(im.at(x,y).r)-im.at(x-1,y).r);return d/(im.height*(im.width-1));};
    check(neighbour(*coarse)<neighbour(*film)*.5,"larger source grain size produces visibly smoother neighbouring variation");
    grain.values[0]=0;check(tonalImage(gray,grain,{},512,512)==gray.image,"grain amount zero is exact identity using original asset");grain.values[0]=100;
    for(auto kind:{ToneKind::Grain,ToneKind::AddNoise}){
        ToneSettings s(kind);s.seed=4321;s.values[0]=kind==ToneKind::Grain?75:60;
        auto original=layer(512,512,{});for(int y=0;y<512;++y)for(int x=0;x<512;++x)original.image->at(x,y)=solid(uint8_t(x%239),uint8_t(y%241),uint8_t((x+y)%233),uint8_t((x+y)%256));
        auto untouched=*original.image;auto whole=tonalImage(original,s,{},512,512,nullptr,1),parallel=tonalImage(original,s,{},512,512,nullptr,8);
        check(equal(*whole,*parallel)&&equal(*original.image,untouched),"spatial texture row bands are deterministic seamless and source immutable");
        auto rgba=untouched;for(auto& p:rgba.pixels)std::swap(p.r,p.b);
        if(kind==ToneKind::Grain)adjust_grain(reinterpret_cast<uint8_t*>(rgba.pixels.data()),512,512,2048,s.values[0],s.values[1],s.values[2],s.seed,0,0,1);
        else noise_add(reinterpret_cast<uint8_t*>(rgba.pixels.data()),512,512,2048,float(s.values[0]),0,0,s.seed);
        for(auto& p:rgba.pixels)std::swap(p.r,p.b);
        check(equal(*whole,rgba),"Windows swapped RGBA row adapter equals whole original upstream C call including row origins");
        bool alpha=true;for(size_t i=0;i<whole->pixels.size();++i){auto p=whole->pixels[i];alpha&=p.a==untouched.pixels[i].a&&p.r<=p.a&&p.g<=p.a&&p.b<=p.a;if(!p.a)alpha&=p.r==0&&p.g==0&&p.b==0;}
        check(alpha,"both textures keep all alpha values premultiplied bounds and transparent pixels");
        original.x=40;original.y=30;original.width=180;original.height=220;original.rotation=19;original.flipX=true;
        auto selection=featherPixelSelection(marqueeSelection({60,50,160,200},MarqueeShape::Ellipse,true,320,300),6,320,300);
        auto clipped=tonalImage(original,s,selection,320,300,nullptr,8);bool coverage=true,soft=false,changed=false;
        for(int y=0;y<512;++y)for(int x=0;x<512;++x){auto a=untouched.at(x,y),b=whole->at(x,y),c=clipped->at(x,y);double w=levelsCoverage(original,selection,320,300,x,y)/255.;for(int k=0;k<4;++k)coverage&=(&c.b)[k]==uint8_t(std::lround((&a.b)[k]+((&b.b)[k]-(&a.b)[k])*w));soft|=w>0&&w<1;changed|=std::memcmp(&a,&c,4)!=0;}
        check(coverage&&soft&&changed,"rotated flipped source feather selection blends exact original and texture pixels");
        auto empty=marqueeSelection({0,0,0,0},MarqueeShape::Rectangle,false,320,300);check(tonalImage(original,s,empty,320,300)==original.image,"explicit empty selection is no-op for both textures");
        std::atomic<bool> stop{true};rejects([&]{tonalImage(original,s,{},320,300,&stop);},"texture cancellation interrupts before replacement");
        auto invalid=s;invalid.values[0]=kind==ToneKind::Grain?101:401;check(!invalid.valid(),"texture amount rejects past original upper range");invalid=s;invalid.values[0]=kind==ToneKind::Grain?-1:0;check(!invalid.valid(),"texture amount rejects below original minimum");invalid=s;invalid.values[0]=std::numeric_limits<double>::quiet_NaN();rejects([&]{tonalImage(original,invalid,{},320,300);},"invalid nonfinite texture cannot process");
        Document d;d.id=newID();d.width=320;d.height=300;d.layers={original};d.active=0;d.layers[0].mask=std::make_shared<GrayImage>(2,2,uint8_t(150));d.layers[0].opacity=.7;d.layers[0].blend=Blend::Screen;d.pixelSelection=selection;
        auto applied=revisedTonal(d,original.image,s);check(applied&&applied->layers[0].mask==d.layers[0].mask&&applied->layers[0].id==original.id&&samePlacement(applied->layers[0],original)&&applied->layers[0].opacity==.7&&applied->pixelSelection==selection,"texture confirmation changes only image and retains all geometry mask blend and selection metadata");
        check(!revisedTonal(*applied,original.image,s),"repeating same seeded original-source confirmation adds no effect");
        auto file=root/(std::to_wstring(int(kind))+L"-texture.comp");saveProject(*applied,file);check(equal(*loadProject(file).layers[0].image,*applied->layers[0].image),"grain noise rendered pixels survive project save reopen");
    }
    for(int i:{1,2}){auto invalid=grain;invalid.values[size_t(i)]=i==1?.4:101;check(!invalid.valid(),"grain size roughness reject source limits");}
    auto preview=levelsPreviewSource(gray,nullptr,256);auto scaled=tonalImage(preview,smooth,{},512,512,nullptr,8,2);auto raw=*preview.image;for(auto& p:raw.pixels)std::swap(p.r,p.b);adjust_grain(reinterpret_cast<uint8_t*>(raw.pixels.data()),256,256,1024,smooth.values[0],smooth.values[1],smooth.values[2],smooth.seed,0,0,2);for(auto& p:raw.pixels)std::swap(p.r,p.b);
    check(equal(*scaled,raw),"downscaled grain preview uses source units and each row origin rather than repeating first row");
    rejects([&]{tonalImage(preview,smooth,{},512,512,nullptr,1,0);},"grain rejects zero units per preview pixel");
    check(shortcutDefinition(Grain)&&shortcutDefinition(AddNoise)&&shortcutDefinitions().size()==178&&shortcutProblem({}).empty(),"both source texture actions customizable with no invented default keys");
    auto benchLayer=layer(1920,1080,solid(128,128,128));
    for(auto kind:{ToneKind::Grain,ToneKind::AddNoise})for(int workers:{1,8}){ToneSettings settings(kind);settings.seed=42;settings.gaussian=kind==ToneKind::AddNoise;std::array<double,3> timings{};for(auto& ms:timings){auto start=std::chrono::steady_clock::now();auto rendered=tonalImage(benchLayer,settings,{},1920,1080,nullptr,workers);ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();if(rendered->width!=1920)throw std::runtime_error("Texture benchmark incomplete.");}std::sort(timings.begin(),timings.end());std::cout<<"BENCHMARK texture "<<int(kind)<<" 1920x1080 / workers="<<workers<<" / three-run median="<<timings[1]<<" ms\n";}
}
