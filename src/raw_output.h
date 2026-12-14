#pragma once
#include "raw_decode.h"
extern "C" {
#include "../vendor/DitherPixels.h"
}
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace comp {
// RawImporter.dithered quantization order. Transfer to sRGB is our Windows
// implementation; the input must already be linear sRGB, not camera RGB.
// Exposure only: this does not implement CIRAWFilter's temperature/tint/boost.
inline std::vector<uint8_t> rawOutputBGRA(const RawLinearImage& source,double exposure=0,
                                        const std::atomic<bool>* cancel=nullptr,double boost=0){
    auto stopped=[&](){if(cancel&&cancel->load(std::memory_order_relaxed))throw std::runtime_error("RAW output canceled.");};
    stopped();
    if(!std::isfinite(exposure)||exposure < -3||exposure > 3)throw std::invalid_argument("Invalid RAW exposure.");
    if(!std::isfinite(boost)||boost<0||boost>1)throw std::invalid_argument("Invalid RAW boost.");
    if(!source.width||!source.height||source.width>16384||source.height>16384||
       uint64_t(source.width)*source.height>32000000)throw std::invalid_argument("Invalid RAW output dimensions.");
    const size_t pixels=size_t(source.width)*source.height;
    if(source.rgb.size()!=pixels*3)throw std::invalid_argument("Invalid RAW RGB buffer.");
    std::array<uint16_t,65536> transfer{};
    double gain=std::exp2(exposure);
    for(size_t i=0;i<transfer.size();++i){
        double linear=std::min(1.,double(i)/65535.*gain);
        // Windows tone replacement: monotone shadow/midtone lift, fixed black
        // and white. 0 is neutral, 1 is the full curve; not Apple's boost curve.
        linear+=(linear/(.65+.35*linear)-linear)*boost;
        double encoded=linear<=.0031308?12.92*linear:1.055*std::pow(linear,1./2.4)-.055;
        transfer[i]=uint16_t(std::clamp(std::lround(encoded*65535.),0L,65535L));
    }
    stopped();
    std::vector<uint16_t> wide(pixels*4);
    for(unsigned y=0;y<source.height;++y){
        stopped();
        for(unsigned x=0;x<source.width;++x){
            size_t i=size_t(y)*source.width+x;
            for(size_t c=0;c<3;++c)wide[i*4+c]=transfer[source.rgb[i*3+c]];
            wide[i*4+3]=65535;
        }
    }
    std::vector<uint8_t> output(pixels*4);
    stopped();
    dither_quantize16(wide.data(),output.data(),source.width,source.height,size_t(source.width)*4);
    stopped();
    for(unsigned y=0;y<source.height;++y){
        stopped();
        for(unsigned x=0;x<source.width;++x){size_t i=(size_t(y)*source.width+x)*4;std::swap(output[i],output[i+2]);}
    }
    return output;
}
}
