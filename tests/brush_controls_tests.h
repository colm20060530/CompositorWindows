#include "../src/brush_controls.h"
void brushControlsTests(){
    BrushTipDrag drag{100,80,40,.5,false};auto value=drag.move(120,false,1);
    check(value.diameter==80&&value.hardness==.5&&!drag.hardnessShown,"source right drag changes radius by one screen point per pointer point");
    value=drag.move(110,false,1);check(value.diameter==60,"right drag always measures from initial size and press instead of accumulating deltas");
    value=drag.move(120,false,.5);check(value.diameter==120,"zoomed out right drag maps screen distance into document diameter");
    value=drag.move(120,false,2);check(value.diameter==60,"zoomed in right drag uses fewer document pixels for the same screen distance");
    value=drag.move(100.4,false,1);check(value.diameter==41,"source right drag rounds diameter to integer document pixels");
    value=drag.move(-10000,false,1);check(value.diameter==1,"right drag clamps diameter to one pixel");
    value=drag.move(10000,false,1);check(value.diameter==2000,"right drag clamps diameter to two thousand pixels");
    value=drag.move(150,true,1);check(value.diameter==40&&value.hardness==.75&&drag.hardnessShown,"Shift right drag covers complete hardness range across two hundred logical screen points");
    value=drag.move(50,true,1);check(value.hardness==.25,"Shift right drag left decreases hardness from press baseline");
    value=drag.move(150,true,.5);check(value.hardness==.75,"hardness drag is independent of viewport zoom");
    value=drag.move(-10000,true,1);check(value.hardness==0&&value.diameter==40,"hardness left clamp preserves initial diameter");
    value=drag.move(10000,true,1);check(value.hardness==1,"hardness right clamp reaches full hardness");
    value=drag.move(120,false,1);check(value.diameter==80&&value.hardness==.5&&!drag.hardnessShown,"releasing Shift returns to diameter mode and restores press hardness");
    value=drag.move(100,true,1);check(value.diameter==40&&value.hardness==.5,"returning pointer to press restores both original settings");
    auto circle=brushCircle(100,80,40,.5,1);check(circle.x==100&&circle.y==80&&circle.diameter==20&&!circle.hardness,"cursor circle maps document diameter to viewport pixels without hardness ring at rest");
    circle=brushCircle(100,80,40,2,1,.75);check(circle.diameter==80&&circle.hardness==.75,"hardness preview inner diameter uses source fractional radius");
    circle=brushCircle(100,80,1,.01,1.5);check(circle.diameter==1.5,"very small cursor retains minimum one logical screen point at high DPI");
    circle=brushCircle(100,80,2000,32,1.5);check(circle.diameter==64000,"maximum zoom cursor remains geometry without allocating a giant image");
}
