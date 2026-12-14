#pragma once
#include <windows.h>
#include <map>
#include <cmath>
#include <vector>
namespace comp {
// Native alpha cursor: a white curved rotation arrow with a dark outline.
// Generated once per DPI with supersampling, no bitmap asset or shared cursor mutation.
inline HCURSOR rotationCursor(double dpi){
    struct Cursors {std::map<int,HCURSOR> items;~Cursors(){for(auto item:items)DestroyCursor(item.second);}};static Cursors cache;
    int side=std::clamp(int(std::lround(32*dpi)),32,96);auto found=cache.items.find(side);if(found!=cache.items.end())return found->second;
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=side;info.bmiHeader.biHeight=-side;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
    void* memory=nullptr;HBITMAP color=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&memory,nullptr,0);if(!color)return LoadCursor(nullptr,IDC_ARROW);
    auto segment=[](double x,double y,double ax,double ay,double bx,double by){double dx=bx-ax,dy=by-ay,t=std::clamp(((x-ax)*dx+(y-ay)*dy)/(dx*dx+dy*dy),0.,1.);return std::hypot(x-ax-t*dx,y-ay-t*dy);};
    auto pixels=static_cast<uint32_t*>(memory);double factor=double(side)/32;
    for(int y=0;y<side;++y)for(int x=0;x<side;++x){int alpha=0,white=0;for(int sy=0;sy<4;++sy)for(int sx=0;sx<4;++sx){double xx=(x+(sx+.5)/4)/factor-16,yy=(y+(sy+.5)/4)/factor-16;double angle=std::atan2(yy,xx),distance=1e9;
        if(angle>=-2.65&&angle<=1.05)distance=std::abs(std::hypot(xx,yy)-9);
        distance=std::min({distance,segment(xx,yy,4.5,7.8,9.,7.1),segment(xx,yy,4.5,7.8,5.3,3.2)});
        if(distance<=2.6)++alpha;if(distance<=1.15)++white;
    }unsigned a=unsigned((alpha*255+8)/16),c=unsigned((white*255+8)/16);pixels[size_t(y)*side+x]=(a<<24)|(c<<16)|(c<<8)|c;}
    int stride=((side+15)/16)*2;std::vector<uint8_t> bits(size_t(stride)*side,0);HBITMAP mask=CreateBitmap(side,side,1,1,bits.data());ICONINFO icon{};icon.fIcon=FALSE;icon.xHotspot=icon.yHotspot=DWORD(side/2);icon.hbmColor=color;icon.hbmMask=mask;
    HCURSOR cursor=mask?static_cast<HCURSOR>(CreateIconIndirect(&icon)):nullptr;DeleteObject(color);if(mask)DeleteObject(mask);if(!cursor)return LoadCursor(nullptr,IDC_ARROW);cache.items.emplace(side,cursor);return cursor;
}
}
