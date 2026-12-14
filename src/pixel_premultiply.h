#pragma once
#include "core.h"
#include <emmintrin.h>
namespace comp {
// WIC straight BGRA -> the editor's exact integer premultiplication. Most
// photographs are opaque, so four alpha bytes can bypass twelve divisions.
inline void premultiplyDecodedPixels(Pixel* data,size_t count){
    size_t i=0;auto zero=_mm_setzero_si128(),ones=_mm_set1_epi8(-1);
    for(;i+4<=count;i+=4){auto v=_mm_loadu_si128(reinterpret_cast<const __m128i*>(data+i));if((_mm_movemask_epi8(_mm_cmpeq_epi8(v,ones))&0x8888)==0x8888)continue;if((_mm_movemask_epi8(_mm_cmpeq_epi8(v,zero))&0x8888)==0x8888){_mm_storeu_si128(reinterpret_cast<__m128i*>(data+i),zero);continue;}for(size_t j=i;j<i+4;++j)for(int c=0;c<3;++c)(&data[j].b)[c]=uint8_t((int((&data[j].b)[c])*data[j].a+127)/255);}
    for(;i<count;++i)for(int c=0;c<3;++c)(&data[i].b)[c]=uint8_t((int((&data[i].b)[c])*data[i].a+127)/255);
}
}
