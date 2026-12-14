#include <core.h>
#include <chrono>
#include <iostream>
#include <iomanip>
using namespace comp;
using Clock=std::chrono::steady_clock;
static uint64_t hash(const Image& image){uint64_t h=1469598103934665603ull;for(auto p:image.pixels)for(int c=0;c<4;++c){h^=(&p.b)[c];h*=1099511628211ull;}return h;}
int main(){
    std::cout<<"version,operation,variant,width,height,round,samples,p50_ms,p95_ms,checksum\n";
    for(int round=1;round<=3;++round)for(bool cached:{false,true}){
        Document d;d.width=1280;d.height=800;d.active=1;
        Layer base;base.id=newID();base.width=1280;base.height=800;base.image=std::make_shared<Image>(1280,800);
        for(int y=0;y<800;++y)for(int x=0;x<1280;++x)base.image->at(x,y)=solid(30,70,100,uint8_t(std::clamp(310.-std::hypot(x-640.,y-400.),0.,1.)*255));
        Layer top;top.id=newID();top.maskSourceID=base.id;top.width=1672;top.height=941;top.x=-188.75;top.y=-74.5;top.maskLinked=false;top.image=std::make_shared<Image>(1672,941);top.mask=std::make_shared<GrayImage>(1672,941);
        for(int y=0;y<941;++y)for(int x=0;x<1672;++x){top.image->at(x,y)=solid(uint8_t(x%251),uint8_t(y%241),uint8_t((x+y)%239));top.mask->at(x,y)=uint8_t(std::clamp(std::abs(std::hypot((x-800.)/1.5,y-450.)-250.)-12.,0.,1.)*255);}
        d.layers={base,top};CompositeCache cache;composite(d,cached?&cache:nullptr);std::vector<double> times;uint64_t checksum=0;
        for(int step=0;step<24;++step){auto placement=static_cast<Placement>(top);placement.x+=std::sin(step*.2)*160+.125;placement.y+=std::cos(step*.2)*90+.375;setMaskPlacement(d.layers[1],placement);auto start=Clock::now();auto result=composite(d,cached?&cache:nullptr);times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());checksum^=hash(result)+(uint64_t(step)<<32);}
        std::sort(times.begin(),times.end());std::cout<<"0.12.0,clipping_mask_drag,"<<(cached?"cached":"uncached")<<",1280,800,"<<round<<",24,"<<std::fixed<<std::setprecision(4)<<times[12]<<','<<times[22]<<','<<checksum<<'\n';
    }
}
