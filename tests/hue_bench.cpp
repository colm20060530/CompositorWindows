#include "../src/hue_ops.h"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <algorithm>
using namespace comp;
static uint64_t hash(const Image& image){uint64_t h=1469598103934665603ull;for(auto p:image.pixels)for(int c=0;c<4;++c){h^=(&p.b)[c];h*=1099511628211ull;}return h;}
int main(){try{std::cout<<"operation,width,height,samples,p50_ms,p95_ms,checksum\n";for(auto size:{std::pair<int,int>{1946,1200},{3840,2160}}){Layer layer;layer.width=size.first;layer.height=size.second;layer.image=std::make_shared<Image>(size.first,size.second);for(int y=0;y<size.second;++y)for(int x=0;x<size.first;++x)layer.image->at(x,y)=solid(uint8_t(x%251),uint8_t(y%241),uint8_t((x+y)%239),uint8_t(64+(x+y)%192));for(int mode=0;mode<2;++mode){std::vector<double> times;uint64_t checksum=0;for(int i=0;i<7;++i){HueSettings s;s.adjustments[0]={double(20+i),double(10+i),double(i)};hueCube(s);auto start=std::chrono::steady_clock::now();std::shared_ptr<Image> image;
image=hueImage(layer,s,{},size.first,size.second,nullptr,mode?0:1);
 times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());checksum^=hash(*image);}std::sort(times.begin(),times.end());std::cout<<(mode?"parallel":"serial")<<','<<size.first<<','<<size.second<<",7,"<<std::fixed<<std::setprecision(3)<<times[3]<<','<<times[6]<<','<<checksum<<'\n';}}}catch(const std::exception& e){std::cerr<<e.what();return 1;}}
