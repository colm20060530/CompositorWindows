#include "../src/appearance_input.h"
#include <chrono>
#include <iostream>
#include <iomanip>
using namespace comp;
using Clock=std::chrono::steady_clock;
int main(){
    std::cout<<"path,tool,opacity,width,height,round,samples,p50_ms,p95_ms,first_ms,coverage_tiles\n";
    for(int width:{1920,3840})for(int round=1;round<=3;++round)for(int kind=0;kind<5;++kind){
        int height=width*9/16;Document doc;doc.width=width;doc.height=height;doc.active=1;
        for(int i=0;i<2;++i){Layer l;l.id=newID();l.width=width;l.height=height;l.image=std::make_shared<Image>(width,height);
            std::fill(l.image->pixels.begin(),l.image->pixels.end(),i==0?solid(70,110,150):kind==2?solid(220,80,40):Pixel{});doc.layers.push_back(l);}
        if(kind==3){addMask(doc.layers[1]);makeMaskEditable(doc.layers[1]);fill(doc.layers[1],solid(220,80,40));}
        Document before=doc;auto output=composite(doc);std::optional<StrokeCoverage> coverage;
        if(kind!=0)coverage.emplace(doc.layers[1],kind==1?1.:.5);
        std::vector<double> times;
        for(int step=0;step<60;++step){double x0=width*.2+step*12,y0=height*.4+std::sin(step*.12)*50,x1=x0+12,y1=height*.4+std::sin((step+1)*.12)*50;
            auto start=Clock::now();auto dirty=kind==3?strokeMask(doc.layers[1],x0,y0,x1,y1,18,0,&*coverage):stroke(doc.layers[1],x0,y0,x1,y1,18,solid(225,61,32),kind==2,coverage?&*coverage:nullptr);
            compositeRegion(doc,output,canvasRegion(doc.layers[1],dirty,width,height,kind==3));times.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());
        }
        auto first=times.front();std::sort(times.begin(),times.end());auto reference=composite(doc);
        for(size_t i=0;i<output.pixels.size();++i)if(output.pixels[i].b!=reference.pixels[i].b||output.pixels[i].g!=reference.pixels[i].g||output.pixels[i].r!=reference.pixels[i].r||output.pixels[i].a!=reference.pixels[i].a)return 1;
        std::cout<<(kind==0?"previous-coverage":"stroke-cap")<<','<<(kind==2?"eraser":kind==3?"mask":"brush")<<','<<(kind<2?1.:.5)<<','<<width<<','<<height<<','<<round<<",60,"<<std::fixed<<std::setprecision(4)<<times[30]<<','<<times[56]<<','<<first<<','<<(coverage?coverage->tiles.size():0)<<'\n';
    }
}
