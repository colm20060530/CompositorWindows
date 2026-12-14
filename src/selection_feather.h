#pragma once
#include "pixel_selection.h"
#include <complex>
namespace comp {
inline void selectionModifyCanceled(const std::atomic<bool>* cancel){if(cancel&&cancel->load())throw std::runtime_error("Selection operation canceled.");}
namespace selectionblur {
using Complex=std::complex<double>;
inline void fft(std::vector<Complex>& a,bool inverse){
    const size_t n=a.size();for(size_t i=1,j=0;i<n;++i){size_t b=n>>1;for(;j&b;b>>=1)j^=b;j^=b;if(i<j)std::swap(a[i],a[j]);}
    for(size_t len=2;len<=n;len*=2){double angle=(inverse?2:-2)*3.14159265358979323846/len;Complex step(std::cos(angle),std::sin(angle));
        for(size_t i=0;i<n;i+=len){Complex w=1;for(size_t j=0;j<len/2;++j){auto u=a[i+j],v=a[i+j+len/2]*w;a[i+j]=u+v;a[i+j+len/2]=u-v;w*=step;}}}
    if(inverse)for(auto& v:a)v/=double(n);
}
// Discrete normalized Gaussian, truncated at 4 sigma. FFT for wider kernels
// computes the SAME convolution as the small-radius direct implementation.
struct Gaussian {
    int radius;std::vector<double> kernel;std::vector<Complex> spectrum,work;
    Gaussian(double sigma,int length):radius(int(std::ceil(4*sigma))),kernel(size_t(2*radius+1)){
        double sum=0;for(int i=-radius;i<=radius;++i){double v=std::exp(-.5*i*i/(sigma*sigma));kernel[size_t(i+radius)]=v;sum+=v;}for(auto& v:kernel)v/=sum;
        if(radius>=16){size_t n=1;while(n<size_t(length+4*radius))n*=2;spectrum.resize(n);work.resize(n);for(size_t i=0;i<kernel.size();++i)spectrum[i]=kernel[i];fft(spectrum,false);}
    }
    void apply(const std::vector<float>& input,std::vector<float>& output){int n=int(input.size());output.resize(n);
        if(spectrum.empty()){for(int x=0;x<n;++x){double sum=0;for(int k=-radius;k<=radius;++k)sum+=input[std::clamp(x+k,0,n-1)]*kernel[size_t(k+radius)];output[x]=float(sum);}return;}
        std::fill(work.begin(),work.end(),Complex{});for(int i=0;i<n+2*radius;++i)work[size_t(i)]=input[std::clamp(i-radius,0,n-1)];fft(work,false);
        for(size_t i=0;i<work.size();++i)work[i]*=spectrum[i];fft(work,true);for(int x=0;x<n;++x)output[x]=float(std::clamp(work[size_t(x+2*radius)].real(),0.,1.));
    }
};
}
inline PixelSelectionPtr rebuildFeather(PixelSelectionPtr original,int width,int height,const std::atomic<bool>* cancel){
    if(!original||original->feather<=0)return original;checkSize(width,height);selectionModifyCanceled(cancel);
    auto result=std::make_shared<PixelSelection>(*original);result->featherWidth=width;result->featherHeight=height;
    auto soft=std::make_shared<SelectionMask>();result->softMask=soft;if(original->empty())return result;
    auto b=original->coverageBounds();int l=std::clamp(b.left,0,width),t=std::clamp(b.top,0,height),r=std::clamp(b.right,0,width),h=std::clamp(b.bottom,0,height);if(l>=r||t>=h)return result;
    int w=r-l,hh=h-t;std::vector<float> buffer(size_t(w)*hh),line,filtered;line.resize(w);selectionblur::Gaussian horizontal(original->feather/2,w),vertical(original->feather/2,hh);
    for(int y=t;y<h;++y){selectionModifyCanceled(cancel);for(int x=l;x<r;++x){uint16_t bits=original->bits(x,y);int count=0;while(bits){bits&=uint16_t(bits-1);++count;}line[x-l]=count/16.f;}
        horizontal.apply(line,filtered);std::copy(filtered.begin(),filtered.end(),buffer.begin()+size_t(y-t)*w);}
    line.resize(hh);for(int x=0;x<w;++x){selectionModifyCanceled(cancel);for(int y=0;y<hh;++y)line[y]=buffer[size_t(y)*w+x];vertical.apply(line,filtered);for(int y=0;y<hh;++y)buffer[size_t(y)*w+x]=filtered[y];}
    int dx=result->offsetX,dy=result->offsetY;
    for(int ty=SelectionMask::tileCoord(t-dy);ty<=SelectionMask::tileCoord(h-1-dy);++ty)for(int tx=SelectionMask::tileCoord(l-dx);tx<=SelectionMask::tileCoord(r-1-dx);++tx){
        selectionModifyCanceled(cancel);auto tile=std::make_shared<std::array<uint16_t,4096>>();
        for(int y=std::max(t,ty*64+dy);y<std::min(h,(ty+1)*64+dy);++y)for(int x=std::max(l,tx*64+dx);x<std::min(r,(tx+1)*64+dx);++x)
            (*tile)[size_t(y-dy-ty*64)*64+x-dx-tx*64]=uint16_t(std::lround(std::clamp(double(buffer[size_t(y-t)*w+x-l]),0.,1.)*65535));
        storeSelectionTile(*soft,tx,ty,std::move(tile));}
    selectionModifyCanceled(cancel);return result;
}
inline PixelSelectionPtr featherPixelSelection(PixelSelectionPtr original,int amount,int width,int height,const std::atomic<bool>* cancel=nullptr){
    if(amount<1||amount>250)throw std::runtime_error("Feather must be between 1 and 250 pixels.");
    if(!original||original->empty())return original;auto result=std::make_shared<PixelSelection>(*original);
    result->feather=std::min(250.,std::hypot(original->feather,double(amount)));return rebuildFeather(result,width,height,cancel);
}
}
