// MIT UI/CurvesControls.swift; shared tone-preview lifecycle stays in levels_ui.h.
static void refreshCurvesSheet(LevelsSheet& f,bool read){
    if(f.updating)return;f.updating=true;auto& p=f.curves.channels[size_t(f.curves.channel)];bool selected=f.curveSelected>=0&&f.curveSelected<int(p.size());
    if(read&&selected){double values[2]{};f.valid=true;for(int i=0;i<2;++i){try{auto input=text(GetDlgItem(f.window,11+i));size_t n=0;values[i]=std::stod(input,&n);if(n!=input.size()||!std::isfinite(values[i]))f.valid=false;}catch(...){f.valid=false;}}
        f.valid=f.valid&&values[0]>=0&&values[0]<=255&&values[1]>=0&&values[1]<=255;if(f.valid){int i=f.curveSelected;f.valid=i==0?values[0]==0:i==int(p.size())-1?values[0]==255:values[0]>=p[size_t(i)-1].x+1&&values[0]<=p[size_t(i)+1].x-1;if(f.valid){auto point=CurvePoint{values[0],values[1]};if(!(point==p[size_t(i)])){p[size_t(i)]=point;queueLevelsPreview(f);}f.failure.clear();}}}
    else {for(int i=0;i<2;++i)levelsText(f,11+i,selected?number(i==0?p[size_t(f.curveSelected)].x:p[size_t(f.curveSelected)].y):L"—");if(SendDlgItemMessage(f.window,10,CB_GETCURSEL,0,0)!=int(f.curves.channel))SendDlgItemMessage(f.window,10,CB_SETCURSEL,int(f.curves.channel),0);levelsText(f,16,tr(f.preview?L"✓ Preview":L"□ Preview"));f.valid=true;}
    levelsEnable(f,11,selected&&f.curveSelected>0&&f.curveSelected<int(p.size())-1&&!f.committing);levelsEnable(f,12,selected&&!f.committing);f.updating=false;levelsStatus(f);invalidateLevelsGraph(f);
}
template<class Add>static void createCurvesControls(LevelsSheet& f,Add& add){
    add(L"STATIC",L"Channel",30,24,24,92,24);auto combo=add(L"COMBOBOX",L"",10,122,18,314,160,CBS_DROPDOWNLIST|WS_TABSTOP);for(auto label:{L"RGB",L"Red",L"Green",L"Blue"})SendMessage(combo,CB_ADDSTRING,0,LPARAM(tr(label)));
    add(L"STATIC",L"Input",31,24,354,72,24);add(L"EDIT",L"",11,96,350,100,30,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);add(L"STATIC",L"Output",32,240,354,76,24);add(L"EDIT",L"",12,316,350,120,30,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);
    add(L"BUTTON",L"Remove point",17,24,400,160,30,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"Reset curve",18,276,400,160,30,BS_OWNERDRAW|WS_TABSTOP);
    add(L"STATIC",L"Click to add a point. Drag to adjust.",20,24,454,412,40);add(L"BUTTON",L"",16,24,508,160,30,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"Reset all curves",22,266,508,170,30,BS_OWNERDRAW|WS_TABSTOP);add(L"STATIC",L"",19,24,554,412,32,SS_OWNERDRAW);
    add(L"BUTTON",L"Cancel",IDCANCEL,24,600,120,32,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"OK",IDOK,316,600,120,32,BS_OWNERDRAW|WS_TABSTOP);dialogButtonRow(f.window,app.dpi,24,400,412,30,{17,18});dialogButtonRow(f.window,app.dpi,24,508,412,30,{16,22});dialogButtonFooter(f.window,app.dpi,436,600);f.curveSelected=f.curveDragging=-1;
}
static void curvesCommand(LevelsSheet& f,int id,int event){
    if((id==11||id==12)&&event==EN_CHANGE){refreshCurvesSheet(f,true);return;}
    if((id==10&&event==CBN_SELCHANGE)||id==17||id==18||id==22)if(GetCapture()==f.window)ReleaseCapture();
    if(id==10&&event==CBN_SELCHANGE){f.curves.channel=LevelsChannel(SendDlgItemMessage(f.window,10,CB_GETCURSEL,0,0));f.curveSelected=f.curveDragging=-1;}
    else if(id==16){f.preview=!f.preview;queueLevelsPreview(f);}
    else if(id==17){if(removeCurvePoint(f.curves,f.curveSelected)){f.curveSelected=f.curveDragging=-1;queueLevelsPreview(f);}}
    else if(id==18){f.curves.channels[size_t(f.curves.channel)]={{0,0},{255,255}};f.curveSelected=f.curveDragging=-1;f.failure.clear();queueLevelsPreview(f);}
    else if(id==22){f.curves={};f.curveSelected=f.curveDragging=-1;f.failure.clear();queueLevelsPreview(f);}
    else return; // Ignore EN_UPDATE, focus and combo notifications without a settings change.
    refreshCurvesSheet(f);
}
static std::pair<double,double> curvesCoordinates(POINT point){return {std::clamp((point.x-app.u(24))*255./app.u(412),0.,255.),std::clamp(255-(point.y-app.u(64))*255./app.u(260),0.,255.)};}
static void moveCurvesDrag(LevelsSheet& f,POINT point){if(f.curveDragging<0||f.committing)return;auto p=curvesCoordinates(point);if(moveCurvePoint(f.curves,f.curveDragging,p.first,p.second)){f.failure.clear();queueLevelsPreview(f);refreshCurvesSheet(f);}}
static void beginCurvesDrag(LevelsSheet& f,POINT point){
    if(point.x<app.u(24)||point.x>app.u(436)||point.y<app.u(64)||point.y>app.u(324))return;auto p=curvesCoordinates(point);auto before=f.curves.channels;f.curveDragging=beginCurvePoint(f.curves,p.first,p.second);f.curveSelected=f.curveDragging;
    if(f.curveDragging>=0){SetCapture(f.window);moveCurvePoint(f.curves,f.curveDragging,p.first,p.second);}if(f.curves.channels!=before){f.failure.clear();queueLevelsPreview(f);}refreshCurvesSheet(f);
}
static void paintCurvesSheet(LevelsSheet& f,HDC dc){
    RECT client{};GetClientRect(f.window,&client);FillRect(dc,&client,app.panelBrush);RECT graph{app.u(24),app.u(64),app.u(436),app.u(324)};auto brush=CreateSolidBrush(RGB(22,22,22));FillRect(dc,&graph,brush);DeleteObject(brush);int saved=SaveDC(dc);IntersectClipRect(dc,graph.left,graph.top,graph.right+1,graph.bottom+1);
    auto pen=CreatePen(PS_SOLID,1,RGB(55,55,55));auto old=SelectObject(dc,pen);for(int i=0;i<=4;++i){int x=graph.left+(graph.right-graph.left)*i/4,y=graph.top+(graph.bottom-graph.top)*i/4;MoveToEx(dc,x,graph.top,nullptr);LineTo(dc,x,graph.bottom);MoveToEx(dc,graph.left,y,nullptr);LineTo(dc,graph.right,y);}SelectObject(dc,old);DeleteObject(pen);
    auto point=[&](double x,double y){return POINT{graph.left+int(std::lround(x/255*(graph.right-graph.left))),graph.bottom-int(std::lround(y/255*(graph.bottom-graph.top)))};};pen=CreatePen(PS_SOLID,std::max(1,app.u(2)),RGB(235,235,235));old=SelectObject(dc,pen);for(int x=0;x<=255;++x){auto p=point(x,f.curves.value(x,int(f.curves.channel)));if(x==0)MoveToEx(dc,p.x,p.y,nullptr);else LineTo(dc,p.x,p.y);}SelectObject(dc,old);DeleteObject(pen);RestoreDC(dc,saved);
    auto& points=f.curves.channels[size_t(f.curves.channel)];for(int i=0;i<int(points.size());++i){auto p=point(points[size_t(i)].x,points[size_t(i)].y);int radius=app.u(4);auto dot=CreateSolidBrush(i==f.curveSelected?RGB(100,165,231):RGB(235,235,235));RECT rect{p.x-radius,p.y-radius,p.x+radius,p.y+radius};auto oldBrush=SelectObject(dc,dot);auto oldPen=SelectObject(dc,GetStockObject(NULL_PEN));Ellipse(dc,rect.left,rect.top,rect.right,rect.bottom);SelectObject(dc,oldPen);SelectObject(dc,oldBrush);DeleteObject(dot);}
}
