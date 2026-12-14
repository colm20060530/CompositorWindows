#include "../src/camera_raw_scope.h"
static void cameraRawScopeTests(){
    Image image(5,1);image.at(0,0)=solid(255,0,0);image.at(1,0)=solid(0,255,0);image.at(2,0)=solid(0,0,255);image.at(3,0)=solid(128,128,128);image.at(4,0)=solid(255,0,0,128);
    auto scope=cameraRawVectorscope(image);double total=0;for(auto n:scope.bins)total+=n;
    check(std::abs(total-(3+128./255.))<1e-9,"vectorscope counts chromatic pixels with alpha weighting and excludes gray");
    check(std::abs(scope.bins[32*64+62]-(1+128./255.))<1e-9&&scope.bins[58*64+16]==1&&scope.bins[5*64+16]==1,"vectorscope maps red green blue to original hue and saturation axes");
    Image clear(3,1);clear.at(0,0)=solid(255,0,0,0);clear.at(1,0)=solid(0,0,0);clear.at(2,0)=solid(255,255,255);auto empty=cameraRawVectorscope(clear);double sum=0;for(auto n:empty.bins)sum+=n;check(sum==0,"transparent black and neutral pixels do not generate a hue vector");
    std::atomic<bool> canceled{true};rejects([&]{cameraRawVectorscope(image,&canceled);},"vectorscope supports pre-cancellation without publishing partial results");
}
