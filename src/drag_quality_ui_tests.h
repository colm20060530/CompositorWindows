{
    auto dqScreenMouse=[&](UINT message,TransformPoint p){SendMessage(app.canvas,message,message==WM_LBUTTONUP?0:MK_LBUTTON,MAKELPARAM(int(std::lround(p.x)),int(std::lround(p.y))));};
    for(int kind=0;kind<8;++kind){
        distortReset();bool floating=kind>=3&&kind<=5;int gesture=floating?kind-3:kind<3?kind:0;
        if(floating)app.doc.pixelSelection=marqueeSelection({280,180,880,580},MarqueeShape::Rectangle,false,1280,800);
        if(kind==6){app.doc.layers[0].mask=std::make_shared<GrayImage>(960,600,uint8_t(180));app.doc.layers[0].maskLinked=false;app.maskTarget=app.doc.layers[0].id;}
        if(kind==7){Layer dqFolder;dqFolder.id=newID();dqFolder.isGroup=true;dqFolder.width=1280;dqFolder.height=800;auto second=app.doc.layers[0];second.id=newID();second.x+=40;second.y+=50;app.doc.layers[0].parentID=second.parentID=dqFolder.id;app.doc.layers.insert(app.doc.layers.begin(),dqFolder);app.doc.layers.push_back(second);app.doc.active=0;}
        sync();requestRender();distortVisible();command(TransformControls);distortVisible();auto geometry=shownHandleGeometry();TransformPoint start=gesture==2?geometry.rotation:gesture==1?geometry.handles[4]:TransformPoint{(geometry.handles[0].x+geometry.handles[4].x)/2,(geometry.handles[0].y+geometry.handles[4].y)/2};
        dqScreenMouse(WM_LBUTTONDOWN,start);check(app.handleEdit&&app.handleEdit->drag,"Quality matrix captures ordinary floating independent mask or group gesture");std::vector<double> times;
        TransformPoint last=start;for(int n=0;n<7;++n){last={start.x+22+n*3,start.y+15+n*2};auto began=std::chrono::steady_clock::now();dqScreenMouse(WM_MOUSEMOVE,last);distortVisible();times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count());}
        check(app.display->width==app.doc.width&&app.display->height==app.doc.height,"All image drag routes display complete document resolution rather than a scaled preview bitmap");auto frozen=*app.display;
        int frames=0,inputs=0;auto serial=app.displaySerial;auto dqUntil=GetTickCount64()+650;while(GetTickCount64()<dqUntil){last={start.x+25+(inputs%11)*3,start.y+20+(inputs%7)*2};dqScreenMouse(WM_MOUSEMOVE,last);++inputs;distortPump();if(app.displaySerial!=serial){serial=app.displaySerial;++frames;}std::this_thread::sleep_for(std::chrono::milliseconds(8));}distortVisible();frozen=*app.display;
        std::sort(times.begin(),times.end());log<<"BENCHMARK Clear drag kind="<<kind<<" median="<<times[3]<<" p95="<<times[6]<<" ms held650ms frames="<<frames<<" inputs="<<inputs<<"\n";
        check(times[3]<55&&times[6]<100&&frames>=12,"Quality matrix keeps low visible latency and continuous held frames without dropping resolution");
        dqScreenMouse(WM_LBUTTONUP,last);distortVisible();check(app.handleEdit&&distortSame(frozen,*app.display),"Releasing mouse cannot change sharpness pixels or sampling of the stationary preview");if(kind==5)distortCapture(L".drag-quality.png");distortPress(VK_ESCAPE);
        check(!app.handleEdit&&!app.history.canUndo(),"Quality matrix cancellation retains one clean original transaction");
    }
    for(int route=0;route<3;++route){
        distortReset();app.showsTransformControls=false;app.tool=route==2?MoveTool:MarqueeTool;if(route!=2)app.doc.pixelSelection=marqueeSelection({280,180,780,520},MarqueeShape::Rectangle,false,1280,800);sync();requestRender();distortVisible();
        if(route!=2){BYTE k[256]{};k[VK_CONTROL]=0x80;k[VK_MENU]=route==1?0x80:0;SetKeyboardState(k);}distortMouse(WM_LBUTTONDOWN,400,300);check(route==2?bool(app.moveBefore):bool(app.pixelMove),"Legacy plain move and Ctrl selection move copy retain their existing route");
        std::vector<double> times;for(int n=0;n<7;++n){auto began=std::chrono::steady_clock::now();distortMouse(WM_MOUSEMOVE,430+n*3,320+n*2);distortVisible();times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count());}
        check(app.display->width==1280&&app.display->height==800,"Legacy selected pixel and plain moves retain original full canvas pixels");auto dqExpected=route==2?app.doc:movedPixels(*app.pixelMove,app.pixelMoveX,app.pixelMoveY);check(distortSame(*app.display,composite(dqExpected)),"Legacy held image exactly matches full reference without delayed quality refinement");
        int frames=0,inputs=0;auto serial=app.displaySerial;auto dqLegacyUntil=GetTickCount64()+650;while(GetTickCount64()<dqLegacyUntil){distortMouse(WM_MOUSEMOVE,440+(inputs%10)*3,330+(inputs%5)*2);++inputs;distortPump();if(app.displaySerial!=serial){serial=app.displaySerial;++frames;}std::this_thread::sleep_for(std::chrono::milliseconds(8));}distortVisible();auto dqFrozen=*app.display;auto lastPoint=route==2?POINT{int(app.lastX),int(app.lastY)}:POINT{};
        std::sort(times.begin(),times.end());log<<"BENCHMARK Clear legacy route="<<route<<" median="<<times[3]<<" p95="<<times[6]<<" ms held650ms frames="<<frames<<" inputs="<<inputs<<"\n";check(times[3]<55&&times[6]<100&&frames>=12,"Legacy moves keep continuous visible frames and low latency at complete quality");
        // Release at the exact final document pointer, avoiding a new move.
        if(route==2)distortMouse(WM_LBUTTONUP,lastPoint.x,lastPoint.y);else {auto at=app.pixelPointer;SendMessage(app.canvas,WM_LBUTTONUP,0,MAKELPARAM(at.x,at.y));}distortKeys();distortVisible();check(distortSame(dqFrozen,*app.display),"Legacy mouse release preserves the exact held image rather than sharpening or jumping");command(Undo);check(app.doc.layers[0].image==distortItem.image&&!app.history.canUndo(),"Legacy drag remains one undo restoring untouched original source");
    }

}
