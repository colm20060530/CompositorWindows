// Timed posted input exercises the event queue; it does not assume that
// synchronous SendMessage benchmark time equals real brush following latency.
{
    auto saved=app.doc;auto savedSelection=app.selection;auto savedTarget=app.maskTarget;bool savedAlone=app.viewsMaskAlone;auto savedHistory=app.history;int savedTool=app.tool;
    auto savedDiameter=app.brushDiameter;double savedOpacity=app.brushOpacity,savedHardness=app.brushHardness,savedSmoothing=app.brushSmoothing;bool savedWhite=app.maskPaintWhite;
    Document d;d.id=newID();d.width=1280;d.height=800;d.active=0;Layer l;l.id=newID();l.name=L"Follow test";l.x=0;l.y=61.5;l.width=1280;l.height=677;l.image=std::make_shared<Image>(3840,2031);
    for(int y=0;y<2031;++y)for(int x=0;x<3840;++x)l.image->at(x,y)=solid(uint8_t((x/5)%256),uint8_t((y/3)%256),uint8_t(((x+y)/7)%256));
    l.mask=std::make_shared<GrayImage>(3840,2031,uint8_t(255));for(int x=300;x<3300;++x){int y=450+int(75*std::sin(x*.00333));for(int dy=-30;dy<=30;++dy)l.mask->at(x,y+dy)=0;}d.layers={l};
    auto run=[&](int period,const char* label,bool mask){
        finishDrag();app.doc=d;app.selection={};app.maskTarget=mask?l.id:std::string{};app.viewsMaskAlone=false;app.history.clear();app.tool=BrushTool;app.maskPaintWhite=false;app.brushDiameter=40;app.brushOpacity=1;app.brushHardness=1;app.brushSmoothing=0;sync();set(BrushSize,L"40");set(BrushOpacity,L"100");set(BrushHardness,L"100");set(BrushSmoothing,L"0");fit();app.autoFit=false;app.zoom=.59;app.panX=app.panY=0;requestRender();check(waitForDisplay(),"recorded-size image and previously edited mask are ready");
        double ox,oy;canvasOrigin(ox,oy);constexpr int count=60;std::array<POINT,count> points{};for(int i=0;i<count;++i)points[i]={int(ox+(640+480*std::sin(i*.33))*app.zoom),int(oy+(400+250*std::sin(i*.51))*app.zoom)};
        auto first=std::chrono::steady_clock::now();SendMessage(app.canvas,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(points[0].x,points[0].y));RedrawWindow(app.canvas,nullptr,nullptr,RDW_UPDATENOW);double firstMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-first).count();
        std::array<std::atomic<long long>,count> sent{};std::atomic<bool> sentDone{false};auto epoch=std::chrono::steady_clock::now();HWND target=app.canvas;
        std::thread producer(BrushFollowProducer{target,&points,&sent,&sentDone,epoch,period});
        std::vector<double> lag,service;int updates=0,paintedIndex=0;bool released=false;brushFollowMeasuring=true;uint64_t paintSeen=brushFollowPaintSequence;auto deadline=GetTickCount64()+30000;
        while(!released&&GetTickCount64()<deadline){MsgWaitForMultipleObjects(0,nullptr,FALSE,10,QS_ALLINPUT);MSG msg{};while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){
            int index=-1;if(msg.hwnd==target&&msg.message==WM_MOUSEMOVE&&(msg.wParam&MK_LBUTTON)){for(int i=1;i<count;++i)if(LOWORD(msg.lParam)==points[i].x&&HIWORD(msg.lParam)==points[i].y){index=i;break;}}
            auto entered=std::chrono::steady_clock::now();dispatchEditorMessage(msg);auto finished=std::chrono::steady_clock::now();
            if(index>=0){service.push_back(std::chrono::duration<double,std::milli>(finished-entered).count());++updates;}
            if(brushFollowPaintSequence!=paintSeen){paintSeen=brushFollowPaintSequence;for(int i=count-1;i>paintedIndex;--i)if(brushFollowPaintPoint.x==points[i].x&&brushFollowPaintPoint.y==points[i].y){auto posted=sent[i].load(std::memory_order_acquire);if(posted){lag.push_back((std::chrono::duration_cast<std::chrono::microseconds>(brushFollowPaintTime-epoch).count()-posted)/1000.);paintedIndex=i;}break;}}

            if(msg.hwnd==target&&msg.message==WM_LBUTTONUP){released=true;break;}
        }}brushFollowMeasuring=false;producer.join();if(!released&&GetCapture()==target)SendMessage(target,WM_CANCELMODE,0,0);
        check(released&&sentDone.load()&&updates==count-1&&!app.brushBefore&&app.history.canUndo(),"timed brush moves are processed and committed in order");check(waitForDisplay(),"timed brush stroke final preview completes");auto full=composite(app.doc);check(app.display&&app.display->pixels.size()==full.pixels.size()&&!std::memcmp(app.display->pixels.data(),full.pixels.data(),full.pixels.size()*sizeof(Pixel)),"timed brush stroke matches full compositor after release");
        std::sort(lag.begin(),lag.end());std::sort(service.begin(),service.end());if(lag.empty())throw std::runtime_error("No brush input latency samples.");log<<"MASK_FOLLOW "<<label<<" period_ms="<<period<<" visible_frames="<<lag.size()<<" inputs="<<updates<<" first_ms="<<firstMs<<" visible_median_ms="<<lag[lag.size()/2]<<" visible_p95_ms="<<lag[(lag.size()*95+99)/100-1]<<" visible_max_ms="<<lag.back()<<" service_median_ms="<<service[service.size()/2]<<" service_p95_ms="<<service[(service.size()*95+99)/100-1]<<"\n";
    };
    run(16,"image-60Hz",false);run(8,"image-125Hz",false);run(16,"mask-60Hz",true);run(8,"mask-125Hz",true);
    auto referenceFixture=d;d.layers[0].mask=std::make_shared<GrayImage>(1,1,255);d.layers[0].maskPlacement.reset();
    for(int round=0;round<8;++round){auto label=std::string("soak-mask-")+std::to_string(round+1);run(8,label.c_str(),true);d=app.doc;}
    d=std::move(referenceFixture);
    // Compare held previews with a fresh, independently reduced source on
    // every movement, so a stale mutable cache cannot validate itself.
    for(bool mask:{false,true}){
        finishDrag();app.doc=d;app.selection={};app.maskTarget=mask?l.id:std::string{};app.viewsMaskAlone=false;app.history.clear();app.tool=BrushTool;app.maskPaintWhite=false;app.brushDiameter=40;app.brushOpacity=1;app.brushHardness=.45;app.brushSmoothing=0;sync();set(BrushSize,L"40");set(BrushOpacity,L"100");set(BrushHardness,L"45");set(BrushSmoothing,L"0");fit();app.autoFit=false;app.zoom=.59;app.panX=app.panY=0;requestRender();check(waitForDisplay(),"dense soft brush reference starts from complete display");double ox,oy;canvasOrigin(ox,oy);auto pt=[&](int x,int y){return MAKELPARAM(int(ox+x*app.zoom),int(oy+y*app.zoom));};SendMessage(app.canvas,WM_LBUTTONDOWN,MK_LBUTTON,pt(250,420));bool exact=true;
        for(int i=0;i<3;++i){SendMessage(app.canvas,WM_MOUSEMOVE,MK_LBUTTON,pt(280+i*35,420+i*12));auto reference=app.doc;reference.layers[0].image=std::make_shared<Image>(*reference.layers[0].image);reference.layers[0].mask=std::make_shared<GrayImage>(*reference.layers[0].mask);auto full=composite(reference);exact&=app.display&&app.display->pixels.size()==full.pixels.size()&&!std::memcmp(app.display->pixels.data(),full.pixels.data(),full.pixels.size()*sizeof(Pixel));}
        check(exact&&GetCapture()==app.canvas,"dense soft image or mask held preview matches fresh full reduction at each move");SendMessage(app.canvas,WM_LBUTTONUP,0,pt(350,444));check(waitForDisplay()&&app.history.canUndo(),"dense soft stroke finishes as one undoable edit");command(Undo);check(waitForDisplay()&&!app.history.canUndo(),"dense soft stroke undo restores pre-stroke data");
    }
    app.doc=std::move(saved);app.selection=std::move(savedSelection);app.maskTarget=savedTarget;app.viewsMaskAlone=savedAlone;app.history=savedHistory;app.tool=savedTool;app.brushDiameter=savedDiameter;app.brushOpacity=savedOpacity;app.brushHardness=savedHardness;app.brushSmoothing=savedSmoothing;app.maskPaintWhite=savedWhite;sync();fit();requestRender();check(waitForDisplay(),"timed brush test restores the previous editor state");
}


