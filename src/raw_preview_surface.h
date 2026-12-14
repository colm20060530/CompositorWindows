#pragma once
// Compose the complete preview (including letterbox bars) offscreen. The
// visible DC receives one copy, never a black clear followed by image drawing.
class RawPreviewSurface {
    HDC memory_=nullptr;HBITMAP bitmap_=nullptr;HGDIOBJ previous_=nullptr;
    int width_=0,height_=0;
    void release(){if(memory_){SelectObject(memory_,previous_);DeleteObject(bitmap_);DeleteDC(memory_);}memory_=nullptr;bitmap_=nullptr;previous_=nullptr;width_=height_=0;}
public:
    ~RawPreviewSurface(){release();}
    RawPreviewSurface()=default;
    RawPreviewSurface(const RawPreviewSurface&)=delete;
    RawPreviewSurface& operator=(const RawPreviewSurface&)=delete;
    void compose(HDC reference,int width,int height,const Image* image){
        if(width<=0||height<=0)return;
        if(!memory_||width_!=width||height_!=height){
            auto memory=CreateCompatibleDC(reference);auto bitmap=CreateCompatibleBitmap(reference,width,height);
            if(!memory||!bitmap){if(bitmap)DeleteObject(bitmap);if(memory)DeleteDC(memory);throw std::runtime_error("Cannot allocate RAW preview surface.");}
            auto previous=SelectObject(memory,bitmap);release();memory_=memory;bitmap_=bitmap;previous_=previous;width_=width;height_=height;
        }
        RECT area{0,0,width,height};FillRect(memory_,&area,HBRUSH(GetStockObject(BLACK_BRUSH)));
        if(image){double ratio=std::min(double(width)/image->width,double(height)/image->height);int rw=int(image->width*ratio),rh=int(image->height*ratio);
            BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=image->width;bi.bmiHeader.biHeight=-image->height;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
            SetStretchBltMode(memory_,HALFTONE);SetBrushOrgEx(memory_,0,0,nullptr);
            StretchDIBits(memory_,(width-rw)/2,(height-rh)/2,rw,rh,0,0,image->width,image->height,image->pixels.data(),&bi,DIB_RGB_COLORS,SRCCOPY);
        }
    }
    void present(HDC destination,int x=0,int y=0)const{if(memory_)BitBlt(destination,x,y,width_,height_,memory_,0,0,SRCCOPY);}
};
static LRESULT CALLBACK RawPreviewSurfaceProc(HWND w,UINT message,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR){
    if(message==WM_ERASEBKGND)return 1;
    if(message==WM_NCDESTROY)RemoveWindowSubclass(w,RawPreviewSurfaceProc,id);
    return DefSubclassProc(w,message,wp,lp);
}
