#include <core.h>
#include <chrono>
#include <iostream>
#include <iomanip>
using namespace comp;
using Clock=std::chrono::steady_clock;
static uint64_t hash(const Image& im){uint64_t h=1469598103934665603ull;for(auto p:im.pixels)for(int c=0;c<4;++c){h^=(&p.b)[c];h*=1099511628211ull;}return h;}
int main(){
#if defined(BASELINE_CACHE)
    const char* version="0.6.1";
#elif defined(BASELINE)
    const char* version="0.6.0";
#else
    const char* version="0.12.0";
#endif
    std::cout<<"version,operation,width,height,round,samples,p50_ms,p95_ms,checksum\n";
    for(int w:{1280,1920})for(int round=1;round<=3;++round){
        Document d;d.width=w;d.height=w==1280?800:1080;d.active=0;
        Layer l;l.id=newID();l.width=1672;l.height=941;l.x=-188.75;l.y=-74.5;l.maskLinked=false;
        l.image=std::make_shared<Image>(1672,941);l.mask=std::make_shared<GrayImage>(1672,941);
        for(int y=0;y<941;++y)for(int x=0;x<1672;++x){l.image->at(x,y)=solid(uint8_t(x%251),uint8_t(y%241),uint8_t((x+y)%239),uint8_t(160+(x+y)%96));double radius=std::hypot((x-800.)/1.5,y-450.);l.mask->at(x,y)=uint8_t(std::clamp(std::abs(radius-250.)-12.,0.,1.)*255);}
        if(w==1920){l.width=1920.25;l.height=1080.5;l.x=-.125;l.y=-.25;}
        d.layers.push_back(l);std::vector<double> times;uint64_t checksum=0;
#if !defined(BASELINE) || defined(BASELINE_CACHE)
        CompositeCache cache;
        auto render=[&]{return composite(d,&cache);};
#else
        auto render=[&]{return composite(d);};
#endif
        render();
        for(int step=0;step<36;++step){auto p=static_cast<Placement>(l);p.x+=std::sin(step*.2)*160+.125;p.y+=std::cos(step*.2)*90+.375;setMaskPlacement(d.layers[0],p);
            auto start=Clock::now();auto result=render();times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());checksum^=hash(result)+(uint64_t(step)<<32);}
        std::sort(times.begin(),times.end());std::cout<<version<<",mask_drag,"<<w<<','<<d.height<<','<<round<<",36,"<<std::fixed<<std::setprecision(4)<<times[18]<<','<<times[34]<<','<<checksum<<'\n';
    }
}
