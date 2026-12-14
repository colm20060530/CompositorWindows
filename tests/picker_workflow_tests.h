#include "../src/picker_workflow.h"
static void pickerWorkflowTests(){
    auto color=RGB(20,100,240);
    check(steppedPickerChannel(color,0,1)==RGB(21,100,240)&&steppedPickerChannel(color,1,-10)==RGB(20,90,240),"picker arrows change one channel by one or Shift ten without changing others");
    check(steppedPickerChannel(color,2,100)==RGB(20,100,255)&&steppedPickerChannel(color,0,-100)==RGB(0,100,240),"RGB scrub clamps exactly to eight-bit channel boundaries");
    check(steppedPickerChannel(color,0,.49)==color&&steppedPickerChannel(color,0,.5)==RGB(21,100,240),"RGB label scrub rounds logical subpixel motion to nearest channel value");
    check(steppedPickerChannel(color,0,1e300)==RGB(255,100,240)&&steppedPickerChannel(color,0,-1e300)==RGB(0,100,240),"extreme RGB drag is clamped before integer conversion");
    check(steppedPickerChannel(color,-1,1)==color&&steppedPickerChannel(color,3,1)==color&&steppedPickerChannel(color,0,NAN)==color,"invalid scrub channel or nonfinite input preserves original color");
    for(int channel=0;channel<3;++channel)check(steppedPickerChannel(steppedPickerChannel(color,channel,5),channel,-5)==color,"opposite unclamped RGB arrow steps restore original color on every channel");
    PickerHSB state;state.setRGB(RGB(255,128,0));auto hue=state.hue;state.setRGB(RGB(128,128,128));check(state.hue==hue&&state.saturation==0,"gray picker sample preserves remembered hue");state.saturation=.5;state.setRGB(RGB(0,0,0));check(state.hue==hue&&state.saturation==.5&&state.brightness==0,"black picker sample preserves remembered hue and saturation like source");
    auto rect=pickerPlacement({60,80},754,550,{0,0,1920,1040});check(rect.left==60&&rect.top==80&&rect.right==814,"session panel position is kept when inside monitor work area");
    rect=pickerPlacement({5000,-1000},754,550,{0,0,1920,1040});check(rect.left==1166&&rect.top==0&&rect.right==1920,"disconnected or offscreen saved panel position is clamped into current work area");
    rect=pickerPlacement({-1800,900},754,550,{-1920,0,0,1040});check(rect.left==-1800&&rect.top==490,"panel restoration supports monitors with negative screen coordinates");
    rect=pickerPlacement({30,30},1508,1100,{0,0,1280,720});check(rect.left==0&&rect.top==0,"oversized panel keeps title and origin visible on a smaller monitor");
}
