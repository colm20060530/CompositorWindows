// Native CameraRawControls light/color pages. Original C grade; no RAW decoding.
#include "camera_raw_grading_ui.h"
#include "camera_raw_curve_mixer_ui.h"
#include "camera_raw_geometry_ui.h"
#include "camera_raw_scope_ui.h"
static void clearRawSharpenMask(LevelsSheet& f){if(f.rawSharpenMask){f.rawSharpenMask=false;queueLevelsPreview(f);}}
static int cameraRawClipMode(int axis){return axis==0||axis==2||axis==4?1:axis==3||axis==5?2:0;}
static void refreshCameraRawControls(LevelsSheet& f){
    int count=rawColorRows(f);
    for(int row=0;row<8;++row){bool visible=row<count;for(int base:{1100,1200}){auto w=GetDlgItem(f.window,base+row);if(bool(GetWindowLongPtr(w,GWL_STYLE)&WS_VISIBLE)!=visible)ShowWindow(w,visible?SW_SHOWNA:SW_HIDE);}
        if(visible){int y=rawColorRowY(f,row);SetWindowPos(GetDlgItem(f.window,1200+row),nullptr,app.u(24),app.u(y),app.u(250),app.u(f.tone.range>=9?18:24),SWP_NOZORDER|SWP_NOACTIVATE);SetWindowPos(GetDlgItem(f.window,1100+row),nullptr,app.u(340),app.u(y-6),0,0,SWP_NOZORDER|SWP_NOSIZE|SWP_NOACTIVATE);levelsText(f,1200+row,tr(rawColorLabel(f,row)));}
    }
    if(SendDlgItemMessage(f.window,1130,CB_GETCURSEL,0,0)!=f.tone.range)SendDlgItemMessage(f.window,1130,CB_SETCURSEL,f.tone.range,0);
    levelsText(f,1132,std::wstring(f.tone.rawLight?L"✓ ":L"□ ")+tr(L"Light enabled"));
    levelsText(f,1133,std::wstring(f.tone.rawColor?L"✓ ":L"□ ")+tr(L"Color enabled"));
    for(int id:{1134,1135}){auto w=GetDlgItem(f.window,id);bool visible=f.tone.range==1;if(bool(GetWindowLongPtr(w,GWL_STYLE)&WS_VISIBLE)!=visible)ShowWindow(w,visible?SW_SHOWNA:SW_HIDE);}
    bool effects=f.tone.range>=2,styled=f.tone.range==3||f.tone.range==4||(f.tone.range==7||f.tone.range==8);
    for(auto pair:{std::pair<int,bool>{1136,effects},{1137,styled}}){auto w=GetDlgItem(f.window,pair.first);if(bool(GetWindowLongPtr(w,GWL_STYLE)&WS_VISIBLE)!=pair.second)ShowWindow(w,pair.second?SW_SHOWNA:SW_HIDE);}
    levelsText(f,1136,std::wstring((f.tone.range>=20?f.tone.rawGeometry.enabled:f.tone.range>=17?f.tone.rawOptics.enabled:f.tone.range>=14?f.tone.rawDetail.enabled:f.tone.range>=11?f.tone.rawMixer.enabled:f.tone.range>=9?f.tone.rawCurve.enabled:(f.tone.range==7||f.tone.range==8)?f.tone.rawCalibration.enabled:f.tone.range==6?f.tone.rawGrading.enabled:f.tone.rawEffects.enabled)?L"✓ ":L"□ ")+tr(f.tone.range>=20?L"Geometry enabled":f.tone.range>=17?L"Optics enabled":f.tone.range>=14?L"Detail enabled":f.tone.range>=11?L"Mixer enabled":f.tone.range>=9?L"Curve enabled":(f.tone.range==7||f.tone.range==8)?L"Calibration enabled":f.tone.range==6?L"Grading enabled":L"Effects enabled"));
    if(styled){if(f.rawStylePage!=f.tone.range){SendDlgItemMessage(f.window,1137,CB_RESETCONTENT,0,0);if((f.tone.range==7||f.tone.range==8)){for(int i=1;i<=6;++i){auto label=std::wstring(tr(L"Process Version"))+L" "+std::to_wstring(i);SendDlgItemMessage(f.window,1137,CB_ADDSTRING,0,LPARAM(label.c_str()));}}else for(auto name:f.tone.range==3?std::array<const wchar_t*,3>{L"Diffusion",L"Bloom",L"Halation"}:std::array<const wchar_t*,3>{L"Highlight Priority",L"Color Priority",L"Paint Overlay"})SendDlgItemMessage(f.window,1137,CB_ADDSTRING,0,LPARAM(tr(name)));f.rawStylePage=f.tone.range;}int style=(f.tone.range==7||f.tone.range==8)?f.tone.rawCalibration.process-1:f.tone.range==3?f.tone.rawEffects.glowStyle:f.tone.rawEffects.vignetteStyle;if(SendDlgItemMessage(f.window,1137,CB_GETCURSEL,0,0)!=style)SendDlgItemMessage(f.window,1137,CB_SETCURSEL,style,0);}
    for(int id:{1138,1238,1140,1141,1142}){auto w=GetDlgItem(f.window,id);bool visible=f.tone.range==6&&(id<1140||id>1142||f.rawGradePage==0||id==1140);if(bool(GetWindowLongPtr(w,GWL_STYLE)&WS_VISIBLE)!=visible)ShowWindow(w,visible?SW_SHOWNA:SW_HIDE);if(id>=1140&&id<=1142&&visible){SetWindowPos(w,nullptr,app.u(f.rawGradePage==0?24+(id-1140)*151:175),app.u(148),0,0,SWP_NOZORDER|SWP_NOSIZE|SWP_NOACTIVATE);InvalidateRect(w,nullptr,FALSE);}}
    if(SendDlgItemMessage(f.window,1138,CB_GETCURSEL,0,0)!=f.rawGradePage)SendDlgItemMessage(f.window,1138,CB_SETCURSEL,f.rawGradePage,0);
    for(int id:{1132,1133}){auto control=GetDlgItem(f.window,id);bool visible=f.tone.range!=13;if(bool(GetWindowLongPtr(control,GWL_STYLE)&WS_VISIBLE)!=visible)ShowWindow(control,visible?SW_SHOWNA:SW_HIDE);}
    if(f.tone.range==14)ShowWindow(GetDlgItem(f.window,1238),SW_SHOWNA);levelsText(f,1238,tr(f.tone.range==14?L"Alt-drag Masking to preview sharpening edges":L"Drag wheel / bar · double-click resets"));
    for(int id:{1160,1161,1240,1162}){auto w=GetDlgItem(f.window,id);bool visible=id==1162?f.tone.range==18:f.tone.range==17&&(id!=1240||f.tone.rawOptics.profile);if(bool(GetWindowLongPtr(w,GWL_STYLE)&WS_VISIBLE)!=visible)ShowWindow(w,visible?SW_SHOWNA:SW_HIDE);}
    levelsText(f,1160,std::wstring(f.tone.rawOptics.chromatic?L"✓ ":L"□ ")+tr(L"Remove Chromatic Aberration"));
    levelsText(f,1161,std::wstring(f.tone.rawOptics.profile?L"✓ ":L"□ ")+tr(L"Enable Lens Profile Corrections"));
    levelsText(f,1162,std::wstring(f.sampleMode==5?L"✓ ":L"")+tr(L"Defringe Eyedropper"));
    refreshRawGeometry(f);
    refreshRawColorControls(f);
    levelsText(f,1135,std::wstring(f.sampleMode==3?L"✓ ":L"")+tr(L"White Balance Eyedropper"));
}
template<class Add>static void createCameraRawControls(LevelsSheet& f,Add& add){
    add(L"STATIC",L"Section",1230,24,18,130,22);
    auto section=add(L"COMBOBOX",L"",1130,170,12,266,270,CBS_DROPDOWNLIST|WS_TABSTOP);
    for(auto name:{L"Light",L"Color",L"Effects · Presence",L"Effects · Glow",L"Effects · Vignette",L"Effects · Grain",L"Color Grading",L"Calibration · Shadows / Red / Green",L"Calibration · Blue",L"Curve · Parametric",L"Curve · Point",L"Color Mixer · HSL",L"Color Mixer · Color",L"Color Mixer · Point Color",L"Detail · Sharpening",L"Detail · Luminance Noise",L"Detail · Color Noise",L"Optics · Lens",L"Optics · Defringe",L"Optics · Vignetting",L"Geometry · Upright",L"Geometry · Perspective",L"Geometry · Frame"})SendMessage(section,CB_ADDSTRING,0,LPARAM(tr(name)));
    auto scope=add(L"COMBOBOX",L"",1250,24,40,132,120,CBS_DROPDOWNLIST|WS_TABSTOP);SendMessage(scope,CB_ADDSTRING,0,LPARAM(tr(L"Histogram")));SendMessage(scope,CB_ADDSTRING,0,LPARAM(tr(L"Vectorscope")));SendMessage(scope,CB_SETCURSEL,0,0);
    add(L"STATIC",L"R —  G —  B —",1251,164,44,164,18,SS_OWNERDRAW);auto expand=add(L"BUTTON",L"Expand",1252,338,39,98,24,BS_OWNERDRAW|WS_TABSTOP);EnableWindow(expand,FALSE);
    add(L"BUTTON",L"",1132,24,414,196,30,BS_OWNERDRAW|WS_TABSTOP);
    add(L"BUTTON",L"",1133,240,414,196,30,BS_OWNERDRAW|WS_TABSTOP);
    add(L"BUTTON",L"Auto White Balance",1134,24,450,196,30,BS_OWNERDRAW|WS_TABSTOP);
    add(L"BUTTON",L"White Balance Eyedropper",1135,240,450,196,30,BS_OWNERDRAW|WS_TABSTOP);
    add(L"BUTTON",L"",1136,24,450,196,30,BS_OWNERDRAW|WS_TABSTOP);
    add(L"COMBOBOX",L"",1137,240,450,196,210,CBS_DROPDOWNLIST|WS_TABSTOP);
    auto grading=add(L"COMBOBOX",L"",1138,24,112,412,180,CBS_DROPDOWNLIST|WS_TABSTOP);for(auto name:{L"Three-Way",L"Shadows",L"Midtones",L"Highlights",L"Global"})SendMessage(grading,CB_ADDSTRING,0,LPARAM(tr(name)));
    for(int i=0;i<3;++i){auto w=add(L"STATIC",L"",1140+i,24+i*151,148,110,154,SS_NOTIFY|WS_TABSTOP);SetWindowSubclass(w,RawWheelProc,87,DWORD_PTR(&f));}
    add(L"BUTTON",L"",1160,24,112,412,30,BS_OWNERDRAW|WS_TABSTOP);
    add(L"BUTTON",L"",1161,24,148,412,30,BS_OWNERDRAW|WS_TABSTOP);
    add(L"STATIC",L"No lens metadata on this layer. Profile sliders set generic correction strength.",1240,24,184,412,46,SS_OWNERDRAW);
    add(L"BUTTON",L"Defringe Eyedropper",1162,240,450,196,30,BS_OWNERDRAW|WS_TABSTOP);
    createRawGeometry(f,add);
    createRawColorControls(f,add);
    add(L"STATIC",L"Drag wheel / bar · double-click resets",1238,24,396,412,18,SS_OWNERDRAW);

}
static bool cameraRawCommand(LevelsSheet& f,int id,int event){
    if(id==1250){if(event==CBN_SELCHANGE){int mode=int(SendDlgItemMessage(f.window,1250,CB_GETCURSEL,0,0));if((mode==0||mode==1)&&mode!=f.rawScopeMode){f.rawScopeMode=mode;if(mode==1)f.rawScopeReady=false;if(!mode&&f.rawScopeWindow)DestroyWindow(f.rawScopeWindow);scheduleRawScope(f,f.rawLastGrade?f.rawLastGrade:f.previewSource.image);EnableWindow(GetDlgItem(f.window,1252),mode==1);invalidateLevelsGraph(f);advanceRawScope(f);}}return true;}
    if(id==1252){if(f.rawScopeMode==1&&!f.committing)showRawScopeWindow(f);return true;}
    if(rawGeometryCommand(f,id,event))return true;
    if(rawColorCommand(f,id,event))return true;
    if(id==1130&&event==CBN_SELCHANGE){int page=int(SendDlgItemMessage(f.window,id,CB_GETCURSEL,0,0));if(page<0||page>22)return true;
        refreshToneSheet(f,true);if(!f.valid){SendDlgItemMessage(f.window,id,CB_SETCURSEL,f.tone.range,0);return true;}
        f.rawGuideArmed=false;endRawGuide(f);bool wasVisual=f.rawVisualize>=0||f.rawSharpenMask;f.rawSharpenMask=false;f.rawGraphDrag=-1;f.rawTargetDragging=false;f.rawTarget=false;f.rawVisualize=-1;if(GetCapture()==app.canvas||GetCapture()&&GetParent(GetCapture())==f.window)ReleaseCapture();f.tone.range=page;f.sampleMode=-1;f.toneAxis=-1;f.toneScrubbing=false;f.rawClipping=0;
        if(GetCapture()==f.window)ReleaseCapture();f.toneTrackKind=ToneKind::None;if(wasVisual)queueLevelsPreview(f);refreshToneSheet(f);InvalidateRect(f.window,nullptr,FALSE);return true;
    }
    if(id==1138&&event==CBN_SELCHANGE){int view=int(SendDlgItemMessage(f.window,id,CB_GETCURSEL,0,0));refreshToneSheet(f,true);if(!f.valid||view<0||view>4){SendDlgItemMessage(f.window,id,CB_SETCURSEL,f.rawGradePage,0);return true;}f.rawWheelDragging=-1;if(GetCapture()&&GetParent(GetCapture())==f.window)ReleaseCapture();f.rawGradePage=view;refreshToneSheet(f);return true;}
    if(id==1137&&event==CBN_SELCHANGE){int old=(f.tone.range==7||f.tone.range==8)?f.tone.rawCalibration.process-1:f.tone.range==3?f.tone.rawEffects.glowStyle:f.tone.rawEffects.vignetteStyle;int style=int(SendDlgItemMessage(f.window,id,CB_GETCURSEL,0,0));refreshToneSheet(f,true);if(!f.valid||style<0||style>((f.tone.range==7||f.tone.range==8)?5:2)){SendDlgItemMessage(f.window,id,CB_SETCURSEL,old,0);return true;}if((f.tone.range==7||f.tone.range==8))f.tone.rawCalibration.process=style+1;else if(f.tone.range==3)f.tone.rawEffects.glowStyle=style;else if(f.tone.range==4)f.tone.rawEffects.vignetteStyle=style;else return true;f.failure.clear();queueLevelsPreview(f);refreshToneSheet(f);return true;}
    if(id==1136){clearRawSharpenMask(f);if(f.tone.range>=20)f.tone.rawGeometry.enabled=!f.tone.rawGeometry.enabled;else if(f.tone.range>=17)f.tone.rawOptics.enabled=!f.tone.rawOptics.enabled;else if(f.tone.range>=14)f.tone.rawDetail.enabled=!f.tone.rawDetail.enabled;else if(f.tone.range>=11)f.tone.rawMixer.enabled=!f.tone.rawMixer.enabled;else if(f.tone.range>=9)f.tone.rawCurve.enabled=!f.tone.rawCurve.enabled;else if((f.tone.range==7||f.tone.range==8))f.tone.rawCalibration.enabled=!f.tone.rawCalibration.enabled;else if(f.tone.range==6)f.tone.rawGrading.enabled=!f.tone.rawGrading.enabled;else f.tone.rawEffects.enabled=!f.tone.rawEffects.enabled;}
    else if(id==1160){if(f.tone.range!=17)return true;f.tone.rawOptics.chromatic=!f.tone.rawOptics.chromatic;}
    else if(id==1161){if(f.tone.range!=17)return true;refreshToneSheet(f,true);if(!f.valid)return true;f.tone.rawOptics.profile=!f.tone.rawOptics.profile;}
    else if(id==1162){if(f.tone.range!=18)return true;f.sampleMode=f.sampleMode==5?-1:5;f.rawTarget=false;clearRawSharpenMask(f);refreshToneSheet(f);return true;}
    else if(id==1132)f.tone.rawLight=!f.tone.rawLight;
    else if(id==1133)f.tone.rawColor=!f.tone.rawColor;
    else if(id==1134){if(!f.rawBalance||!f.ready)return true;f.tone.values[6]=(*f.rawBalance)[0];f.tone.values[7]=(*f.rawBalance)[1];f.sampleMode=-1;}
    else if(id==1135){f.sampleMode=f.sampleMode==3?-1:3;refreshToneSheet(f);return true;}
    else return false;
    f.failure.clear();queueLevelsPreview(f);refreshToneSheet(f);return true;
}
static void paintCameraRawHistogram(const LevelsSheet& f,HDC dc){
    RECT box{app.u(24),app.u(66),app.u(436),app.u(104)};FillRect(dc,&box,HBRUSH(GetStockObject(BLACK_BRUSH)));
    if(f.rawScopeMode==1){paintRawVectorscope(f,dc,box);return;}
    double peak=0;for(int c=1;c<=3;++c)peak=std::max(peak,levelsHistogramScale(f.histogram[size_t(c)]));
    if(peak<=0)return;
    for(int i=0;i<256;++i){int height[3]{};for(int c=0;c<3;++c)height[c]=int(std::round((box.bottom-box.top)*std::clamp(f.histogram[size_t(c+1)][size_t(i)]/peak,0.,1.)));
        std::array<int,4> edges{{0,height[0],height[1],height[2]}};std::sort(edges.begin(),edges.end());
        for(size_t k=1;k<edges.size();++k){int low=edges[k-1],high=edges[k];if(high<=low)continue;SetDCBrushColor(dc,RGB(low<height[0]?200:0,low<height[1]?200:0,low<height[2]?230:0));RECT bar{box.left+i*(box.right-box.left)/256,box.bottom-high,box.left+(i+1)*(box.right-box.left)/256+1,box.bottom-low};FillRect(dc,&bar,HBRUSH(GetStockObject(DC_BRUSH)));}
    }
}
static LRESULT CALLBACK CameraRawFieldProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR data){
    auto& f=*reinterpret_cast<LevelsSheet*>(data);
    if(m==WM_KEYDOWN&&(wp==VK_UP||wp==VK_DOWN)&&!f.committing&&IsWindowEnabled(w)){int row=GetDlgCtrlID(w)-1100;if(row<0||row>=rawColorRows(f)||!IsWindowVisible(w))return 0;int index=rawColorIndex(f,row);auto bounds=f.tone.limits(index);double step=index==0?.1:index>=75&&index<128&&(index-75)%6>=4?.01:1.;if(GetKeyState(VK_SHIFT)&0x8000)step*=10;
        auto value=std::clamp(f.tone.value(index)+(wp==VK_UP?step:-step),bounds.first,bounds.second);SetWindowText(w,number(value).c_str());SendMessage(w,EM_SETSEL,0,-1);return 0;}
    if(m==WM_NCDESTROY)RemoveWindowSubclass(w,CameraRawFieldProc,id);return DefSubclassProc(w,m,wp,lp);
}
