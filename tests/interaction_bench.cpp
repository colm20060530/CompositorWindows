#include <core.h>
#include <chrono>
#include <iostream>
#include <iomanip>
#include <algorithm>
using namespace comp;
using Clock=std::chrono::steady_clock;
static double elapsed(Clock::time_point start){return std::chrono::duration<double,std::milli>(Clock::now()-start).count();}
static uint64_t checksum(const Image& image){uint64_t h=1469598103934665603ull;for(auto p:image.pixels)for(int c=0;c<4;++c){h^=(&p.b)[c];h*=1099511628211ull;}return h;}
static Layer makeLayer(int w,int h,bool transparent){Layer l;l.width=w;l.height=h;l.image=std::make_shared<Image>(w,h);if(!transparent)for(int y=0;y<h;++y)for(int x=0;x<w;++x)l.image->at(x,y)=solid(uint8_t(x%251),uint8_t(y%241),uint8_t((x+y)%239));return l;}
static Document document(int w,int h){Document d;d.width=w;d.height=h;d.active=1;d.layers={makeLayer(w,h,false),makeLayer(w,h,true)};return d;}
static void report(const char* tool,int w,int h,int round,std::vector<double> times,double first,uint64_t hash){
    std::sort(times.begin(),times.end());
#ifdef LEGACY_INTERACTION
    const char* version="0.1.1";
#else
    const char* version="0.6.0";
#endif
    std::cout<<version<<','<<tool<<','<<w<<','<<h<<','<<round<<','<<times.size()<<','<<std::fixed<<std::setprecision(4)<<times[times.size()/2]<<','<<times[(times.size()*95-1)/100]<<','<<first<<','<<hash<<'\n';
}
int main(){
    std::cout<<"version,operation,width,height,round,samples,p50_ms,p95_ms,first_ms,checksum\n";
    for(int w:{1920,3840}){int h=w*9/16;
        for(int round=1;round<=3;++round){
            auto d=document(w,h);auto output=composite(d);
            for(bool erase:{false,true}){
                Document before=d;std::vector<double> times;double first=0;
                for(int step=0;step<60;++step){
                    double x0=w*.2+step*12,y0=h*.4+std::sin(step*.12)*50;
                    double x1=w*.2+(step+1)*12,y1=h*.4+std::sin((step+1)*.12)*50;
                    auto start=Clock::now();
#ifdef LEGACY_INTERACTION
                    Document next=d;stroke(next.layers[1],x0,y0,x1,y1,18,solid(225,61,32),erase);d=std::move(next);output=composite(d);
#else
                    auto dirty=stroke(d.layers[1],x0,y0,x1,y1,18,solid(225,61,32),erase);compositeRegion(d,output,canvasRegion(d.layers[1],dirty,w,h));
#endif
                    auto ms=elapsed(start);if(!step)first=ms;times.push_back(ms);
                }
                report(erase?"eraser":"brush",w,h,round,times,first,checksum(output));
            }
            auto opacityDoc=document(w,h);fill(opacityDoc.layers[1],solid(198,42,105,190));std::vector<double> times;double first=0;
            for(int step=0;step<40;++step){opacityDoc.layers[1].opacity=(step*2+10)/100.;auto start=Clock::now();output=composite(opacityDoc);auto ms=elapsed(start);if(!step)first=ms;times.push_back(ms);}
            report("opacity_full_frame",w,h,round,times,first,checksum(output));
        }
    }
}
