#include "downsample_accel.h"
#include "image_ops.h"
#include <immintrin.h>
#include <cstring>
namespace comp {
void downsampleImageRowsAvx2(const Image& source,Image& out,PixelRect r,const double* weights){
    double sum=0;for(int i=0;i<13;++i)sum+=weights[i];auto divisor=_mm256_set1_pd(sum);
    auto add=[](__m256d& channels,const Pixel& p,double weight){uint32_t packed;std::memcpy(&packed,&p,4);auto v=_mm_cvtepu8_epi32(_mm_cvtsi32_si128(int(packed)));channels=_mm256_add_pd(channels,_mm256_mul_pd(_mm256_cvtepi32_pd(v),_mm256_set1_pd(weight)));};
    // Filter inputs and weights are finite. Clamp before truncation, then compare
    // the fractional part to preserve byte()'s half-away rounding exactly.
    auto pixel=[&](__m256d c){auto value=_mm256_min_pd(_mm256_set1_pd(255),_mm256_max_pd(_mm256_setzero_pd(),_mm256_div_pd(c,divisor)));auto whole=_mm256_cvttpd_epi32(value);auto fraction=_mm256_sub_pd(value,_mm256_cvtepi32_pd(whole));auto round=_mm256_cmp_pd(fraction,_mm256_set1_pd(.5),_CMP_GE_OQ);auto rounded=_mm_sub_epi32(whole,_mm256_cvtpd_epi32(_mm256_and_pd(round,_mm256_set1_pd(-1))));auto alpha=_mm_shuffle_epi32(rounded,_MM_SHUFFLE(3,3,3,3));auto limited=_mm_min_epi32(rounded,alpha);auto bytes=_mm_packus_epi16(_mm_packus_epi32(limited,limited),_mm_setzero_si128());uint32_t packed=uint32_t(_mm_cvtsi128_si32(bytes));Pixel p;std::memcpy(&p,&packed,4);return p;};
    for(int block=r.top;block<r.bottom;block+=64){int end=std::min(block+64,r.bottom),firstRow=std::max(0,2*block-6),lastRow=std::min(source.height,2*(end-1)+7);Image horizontal(r.right-r.left,lastRow-firstRow);
        for(int sy=firstRow;sy<lastRow;++sy)for(int x=r.left;x<r.right;++x){auto c=_mm256_setzero_pd();int firstX=2*x-6;if(firstX>=0&&firstX+12<source.width){for(int i=0;i<13;++i)add(c,source.at(firstX+i,sy),weights[i]);}else for(int i=0;i<13;++i){int sx=firstX+i;if(sx>=0&&sx<source.width)add(c,source.at(sx,sy),weights[i]);}horizontal.at(x-r.left,sy-firstRow)=pixel(c);}
        for(int y=block;y<end;++y){const Pixel* rows[13]{};for(int j=0;j<13;++j){int sy=2*y-6+j;if(sy>=firstRow&&sy<lastRow)rows[j]=&horizontal.at(0,sy-firstRow);}for(int x=r.left;x<r.right;++x){auto c=_mm256_setzero_pd();for(int j=0;j<13;++j)if(rows[j])add(c,rows[j][x-r.left],weights[j]);out.at(x,y)=pixel(c);}}
    }
    _mm256_zeroupper();
}
}
