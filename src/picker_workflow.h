#pragma once
#include "color_palette.h"
namespace comp {
// ColorPickerSheet.channelRow / scrubbable / arrowSteps (MIT, Compositor1.4.6).
inline COLORREF steppedPickerChannel(COLORREF color,int channel,double delta){
    if(channel<0||channel>2||!std::isfinite(delta))return color;
    int values[3]={GetRValue(color),GetGValue(color),GetBValue(color)};
    values[channel]=int(std::lround(std::clamp(values[channel]+delta,0.,255.)));
    return RGB(values[0],values[1],values[2]);
}
// FloatingPanel.positions remembers a panel's top-left for the app session.
// Windows work-area clamping keeps a moved/disconnected monitor's title visible.
inline RECT pickerPlacement(POINT origin,int width,int height,RECT work){
    LONG x=std::clamp(origin.x,work.left,std::max(work.left,work.right-width));
    LONG y=std::clamp(origin.y,work.top,std::max(work.top,work.bottom-height));
    return {x,y,x+width,y+height};
}
}
