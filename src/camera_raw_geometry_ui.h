// CameraRawGeometryControls / begin, continue, commitCameraRawGeometryGuide.
static void endRawGuide(LevelsSheet& f){f.rawGuideDragging=false;if(GetCapture()==app.canvas)ReleaseCapture();InvalidateRect(app.canvas,nullptr,FALSE);}
static bool rawGuidePoint(const LevelsSheet& f,LPARAM lp,double& u,double& v){double x,y,sx,sy;documentPoint(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),x,y);if(!localPoint(f.source,x,y,sx,sy))return false;u=sx/f.source.image->width;v=1-sy/f.source.image->height;return true;}
static void paintRawGuides(const LevelsSheet& f,HWND w){
    if(!f.rawGuideArmed&&!f.rawGuideDragging)return;auto dc=GetDC(w);int saved=SaveDC(dc);RECT bounds{};GetClientRect(w,&bounds);IntersectClipRect(dc,bounds.left,bounds.top,bounds.right,bounds.bottom);
    double ox,oy;canvasOrigin(ox,oy);auto point=[&](double u,double v){const auto& l=f.source;v=1-v;if(l.flipX)u=1-u;if(l.flipY)v=1-v;double x=(u-.5)*l.width,y=(v-.5)*l.height,a=l.rotation*3.141592653589793/180;return POINT{LONG(std::lround(ox+(l.x+l.width/2+x*std::cos(a)-y*std::sin(a))*app.zoom)),LONG(std::lround(oy+(l.y+l.height/2+x*std::sin(a)+y*std::cos(a))*app.zoom))};};
    auto draw=[&](const auto& line){auto a=point(line.x0,line.y0),b=point(line.x1,line.y1);for(int pass=0;pass<2;++pass){auto pen=CreatePen(PS_SOLID,app.u(pass?1:3),pass?RGB(90,235,235):RGB(20,30,35));auto old=SelectObject(dc,pen);MoveToEx(dc,a.x,a.y,nullptr);LineTo(dc,b.x,b.y);SelectObject(dc,old);DeleteObject(pen);}SetDCBrushColor(dc,RGB(90,235,235));for(auto p:{a,b}){RECT r{p.x-app.u(3),p.y-app.u(3),p.x+app.u(3),p.y+app.u(3)};FillRect(dc,&r,HBRUSH(GetStockObject(DC_BRUSH)));}};
    for(auto& line:f.tone.rawGeometry.guides)if(line.length()>.01)draw(line);if(f.rawGuideDragging)draw(f.rawGuideDraft);RestoreDC(dc,saved);ReleaseDC(w,dc);
}
static std::optional<LRESULT> rawGeometryCanvasMessage(LevelsSheet& f,HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_PAINT&&f.rawGuideArmed){auto r=DefSubclassProc(w,m,wp,lp);paintRawGuides(f,w);return r;}
    if(m==WM_CANCELMODE||m==WM_KILLFOCUS||m==WM_CAPTURECHANGED){if(f.rawGuideDragging)endRawGuide(f);return {};}
    if(!f.rawGuideArmed||f.committing)return {};
    if(!f.rawGuideDragging&&navigationPanning())return {};
    if(m==WM_SETCURSOR||m==WM_MOUSEMOVE&&!f.rawGuideDragging){SetCursor(LoadCursor(nullptr,IDC_CROSS));if(m==WM_SETCURSOR)return TRUE;return 0;}
    if(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK){if(!f.ready)return 0;refreshToneSheet(f,true);if(!f.valid)return 0;double u,v;if(!rawGuidePoint(f,lp,u,v))return 0;SetFocus(w);f.rawGuideDraft={u,v,u,v};f.rawGuideDragging=true;SetCapture(w);InvalidateRect(w,nullptr,FALSE);return 0;}
    if((m==WM_MOUSEMOVE||m==WM_LBUTTONUP)&&f.rawGuideDragging){double u,v;if(rawGuidePoint(f,lp,u,v)){f.rawGuideDraft.x1=u;f.rawGuideDraft.y1=v;}if(m==WM_LBUTTONUP){auto line=f.rawGuideDraft;endRawGuide(f);if(line.length()>.01){f.tone.rawGeometry.guides.push_back(line);f.tone.rawGeometry.guided=true;rawColorChanged(f);}}else InvalidateRect(w,nullptr,FALSE);return 0;}
    if(m==WM_RBUTTONDOWN){endRawGuide(f);f.rawGuideArmed=false;refreshToneSheet(f);return 0;}return {};
}
static void refreshRawGeometry(LevelsSheet& f){
    bool upright=f.tone.range==20,geometry=f.tone.range>=20;auto& g=f.tone.rawGeometry;
    for(int id:{1163,1164,1165,1166,1167,1241,1242,1243}){bool show=id==1167?geometry:upright&&(id!=1165&&id!=1166&&id!=1243||g.guided&&(id!=1166||!g.guides.empty()));auto w=GetDlgItem(f.window,id);if(bool(GetWindowLongPtr(w,GWL_STYLE)&WS_VISIBLE)!=show)ShowWindow(w,show?SW_SHOWNA:SW_HIDE);}
    SendDlgItemMessage(f.window,1163,CB_SETCURSEL,g.guided?1:0,0);SendDlgItemMessage(f.window,1164,CB_SETCURSEL,g.rectilinear?1:0,0);
    levelsText(f,1165,std::wstring(f.rawGuideArmed?L"✓ ":L"□ ")+tr(L"Draw Guides"));levelsText(f,1167,std::wstring(g.crop?L"✓ ":L"□ ")+tr(L"Constrain Crop"));
}
template<class Add>static void createRawGeometry(LevelsSheet&,Add& add){
    add(L"STATIC",L"Upright",1241,24,118,130,22,SS_OWNERDRAW);auto mode=add(L"COMBOBOX",L"",1163,170,112,266,120,CBS_DROPDOWNLIST|WS_TABSTOP);for(auto name:{L"Off",L"Guided"})SendMessage(mode,CB_ADDSTRING,0,LPARAM(tr(name)));
    add(L"STATIC",L"Projection",1242,24,160,130,22,SS_OWNERDRAW);auto projection=add(L"COMBOBOX",L"",1164,170,154,266,120,CBS_DROPDOWNLIST|WS_TABSTOP);for(auto name:{L"Perspective",L"Rectilinear"})SendMessage(projection,CB_ADDSTRING,0,LPARAM(tr(name)));
    add(L"BUTTON",L"Draw Guides",1165,24,202,196,30,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"Clear Guides",1166,240,202,196,30,BS_OWNERDRAW|WS_TABSTOP);
    add(L"STATIC",L"Drag on the layer to place a guide. Draw at least two lines.",1243,24,246,412,54,SS_OWNERDRAW);
    add(L"BUTTON",L"Constrain Crop",1167,240,450,196,30,BS_OWNERDRAW|WS_TABSTOP);
}
static bool rawGeometryCommand(LevelsSheet& f,int id,int event){
    if(id<1163||id>1167)return false;if(f.tone.range<20||id!=1167&&f.tone.range!=20)return true;
    refreshToneSheet(f,true);if(!f.valid){refreshRawGeometry(f);return true;}auto& g=f.tone.rawGeometry;
    if(id==1163&&event==CBN_SELCHANGE){int mode=int(SendDlgItemMessage(f.window,id,CB_GETCURSEL,0,0));if(mode<0||mode>1)return true;g.guided=mode==1;if(!g.guided){f.rawGuideArmed=false;endRawGuide(f);}}
    else if(id==1164&&event==CBN_SELCHANGE){int mode=int(SendDlgItemMessage(f.window,id,CB_GETCURSEL,0,0));if(mode<0||mode>1)return true;g.rectilinear=mode==1;}
    else if(id==1165){if(!g.guided)return true;endRawGuide(f);f.rawGuideArmed=!f.rawGuideArmed;f.rawTarget=false;f.sampleMode=-1;refreshToneSheet(f);return true;}
    else if(id==1166){if(!g.guided)return true;endRawGuide(f);g.guides.clear();}
    else if(id==1167)g.crop=!g.crop;else return true;
    rawColorChanged(f);InvalidateRect(app.canvas,nullptr,FALSE);return true;
}
