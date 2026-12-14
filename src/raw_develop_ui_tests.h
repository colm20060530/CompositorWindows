// Runs the real modal, worker, native slider notifications and import paths.
struct RawDevelopQA {int mode=0,phase=0,steps=0;uint64_t began=0;Image original;bool changed=false,reset=false;uint64_t statusStart=0,importStart=0;};
static bool rawQAEqual(const Image& a,const Image& b){return a.width==b.width&&a.height==b.height&&a.pixels.size()==b.pixels.size()&&std::memcmp(a.pixels.data(),b.pixels.data(),a.pixels.size()*sizeof(Pixel))==0;}
static RawDevelopQA* rawDevelopQA=nullptr;
static void CALLBACK rawDevelopTestTimer(HWND w,UINT,UINT_PTR,DWORD){
    auto f=reinterpret_cast<RawDevelopDialog*>(GetWindowLongPtr(w,GWLP_USERDATA));auto q=rawDevelopQA;if(!f||!q)return;
    try{
        if(GetTickCount64()-q->began>30000)throw std::runtime_error("RAW UI validation timed out.");
        if(q->mode==1){KillTimer(w,2);rawDevelopCancel(*f);return;}
        if(q->mode==2){auto status=text(GetDlgItem(w,230));if(status!=tr(L"Updating RAW preview...")){KillTimer(w,2);rawDevelopCancel(*f);}return;}
        if(q->mode==3){if(f->valid){SendMessage(w,WM_COMMAND,IDOK,0);KillTimer(w,2);rawDevelopCancel(*f);}return;}
        if(q->mode==4){if(f->valid&&!f->settings.raw.draft){KillTimer(w,2);SendMessage(w,WM_COMMAND,IDOK,0);}return;}
        if(q->phase==0){if(!f->valid||f->settings.raw.draft||f->refine)return;q->original=*f->preview;q->phase=1;
            SendDlgItemMessage(w,211,TBM_SETPOS,TRUE,7000);SendMessage(w,WM_HSCROLL,TB_THUMBTRACK,LPARAM(GetDlgItem(w,211)));
            SendDlgItemMessage(w,212,TBM_SETPOS,TRUE,15);SendMessage(w,WM_HSCROLL,TB_THUMBTRACK,LPARAM(GetDlgItem(w,212)));
            SendDlgItemMessage(w,213,TBM_SETPOS,TRUE,70);SendMessage(w,WM_HSCROLL,TB_THUMBTRACK,LPARAM(GetDlgItem(w,213)));SetCapture(GetDlgItem(w,210));q->statusStart=f->metrics.statusChanges;q->importStart=f->metrics.importChanges;return;}
        if(q->phase==1){
            if(f->preview&&!rawQAEqual(*f->preview,q->original))q->changed=true;
            int position=-100+(q->steps%30)*7;SendDlgItemMessage(w,210,TBM_SETPOS,TRUE,position);SendMessage(w,WM_HSCROLL,TB_THUMBTRACK,LPARAM(GetDlgItem(w,210)));
            if(++q->steps>=160){if(f->metrics.statusChanges!=q->statusStart||f->metrics.importChanges!=q->importStart)throw std::runtime_error("RAW drag status or Import button flickers.");ReleaseCapture();SendMessage(w,WM_HSCROLL,TB_ENDTRACK,LPARAM(GetDlgItem(w,210)));q->phase=2;}return;}
        if(q->phase==2){if(!f->valid||f->settings.raw.draft||f->refine)return;SendMessage(w,WM_COMMAND,202,0);q->phase=3;return;}
        if(q->phase==3){if(!f->valid)return;q->reset=f->preview&&rawQAEqual(*f->preview,q->original);
            smokeCapture(app.smokePath.wstring()+L".develop.png",w);KillTimer(w,2);q->phase=4;SendMessage(w,WM_COMMAND,IDOK,0);}
    }catch(...){f->failure=std::current_exception();KillTimer(w,2);rawDevelopCancel(*f);}
}
template<class Check> static void rawDevelopTiming(Check& check,std::ofstream& log){
    auto ages=lastRawDevelopMetrics.heldLatency;auto gaps=lastRawDevelopMetrics.heldGaps;
    check(ages.size()>=60&&!gaps.empty(),"RAW native high-frequency drag produces continuous held frames");
    std::sort(ages.begin(),ages.end());double p95=ages[size_t((ages.size()-1)*.95)],maximum=*std::max_element(gaps.begin(),gaps.end());
    check(p95<80&&maximum<180,"RAW held input-to-paint p95 and maximum frame gap stay responsive");
    log<<"RAW_RESPONSIVENESS held="<<ages.size()<<" input_to_paint_median_ms="<<ages[ages.size()/2]<<" p95_ms="<<p95<<" max_frame_gap_ms="<<maximum<<"\n";
}
template<class Check,class Wait> static void smokeDevelopChecks(Check& check,std::ofstream& log,Wait& waitForDisplay){
    {HDC screen=GetDC(app.window),target=CreateCompatibleDC(screen);HBITMAP bitmap=CreateCompatibleBitmap(screen,80,60);auto old=SelectObject(target,bitmap);
        RECT rect{0,0,80,60};auto brush=CreateSolidBrush(RGB(210,10,200));FillRect(target,&rect,brush);DeleteObject(brush);
        Image frame(40,20);std::fill(frame.pixels.begin(),frame.pixels.end(),solid(30,100,170));RawPreviewSurface surface;
        surface.compose(screen,80,60,&frame);
        check(GetPixel(target,40,30)==RGB(210,10,200),"RAW offscreen composition never clears the visible destination");
        surface.present(target);check(GetPixel(target,40,30)==RGB(30,100,170)&&GetPixel(target,40,0)==RGB(0,0,0),"RAW one-copy presentation contains image and complete letterbox bars");
        surface.compose(screen,60,60,&frame);surface.present(target);check(GetPixel(target,30,30)==RGB(30,100,170)&&GetPixel(target,30,10)==RGB(0,0,0),"RAW surface resize redraws complete image and margins");
        SelectObject(target,old);DeleteObject(bitmap);DeleteDC(target);ReleaseDC(app.window,screen);}
    auto folder=app.smokePath.parent_path()/L"raw-import-qa";fs::create_directories(folder);
    auto resource=FindResourceW(nullptr,MAKEINTRESOURCEW(210),RT_RCDATA);check(resource!=nullptr,"original RAW fixture embedded");
    auto size=SizeofResource(nullptr,resource);auto data=static_cast<const char*>(LockResource(LoadResource(nullptr,resource)));auto raw=folder/L"中文 RAW 样本.dng";
    {std::ofstream out(raw,std::ios::binary);out.write(data,size);}
    auto originalDoc=app.doc;auto originalMode=app.importSize;
    struct InspectorReset{~InspectorReset(){rawDevelopInspector={};rawDevelopQA=nullptr;}} resetInspector;
    RawDevelopQA driver;rawDevelopQA=&driver;
    rawDevelopInspector=[&](RawDevelopDialog& f){
        check((GetWindowLongPtr(f.window,GWL_STYLE)&WS_CLIPCHILDREN)!=0,"RAW parent background excludes child preview");
        auto preview=GetDlgItem(f.window,200);auto dc=GetDC(preview);auto before=GetPixel(dc,5,5);
        check(SendMessage(preview,WM_ERASEBKGND,WPARAM(dc),0)==1&&GetPixel(dc,5,5)==before,"RAW preview background erase preserves the displayed frame");ReleaseDC(preview,dc);
        driver.began=GetTickCount64();SetTimer(f.window,2,1,rawDevelopTestTimer);};
    if(!rawDevelopQAPath.empty()){
        auto result=showRawDevelop(rawDevelopQAPath);
        check(result&&result->width>800&&lastRawDevelopMetrics.full,"real-camera RAW confirms full original dimensions");
        check(driver.changed&&driver.reset&&lastRawDevelopMetrics.heldPaints>=60,"real-camera combined controls paint during held drag and reset exactly");
        rawDevelopTiming(check,log);
        log<<"RAW_REAL dimensions="<<result->width<<"x"<<result->height<<" inputs="<<lastRawDevelopMetrics.inputs<<" paints="<<lastRawDevelopMetrics.paints<<" heldPaints="<<lastRawDevelopMetrics.heldPaints<<" input_to_paint_ms=";for(auto ms:lastRawDevelopMetrics.latency)log<<ms<<",";log<<"\n";return;
    }
    openPath(raw,true,ImportSize::Original);
    check(driver.changed&&driver.reset,"combined RAW controls visibly change preview and reset returns identical BGRA pixels");
    check(lastRawDevelopMetrics.inputs>=40&&lastRawDevelopMetrics.heldPaints>=60,"RAW paints multiple frames while native slider remains captured");
    check(lastRawDevelopMetrics.full&&app.active()->image->width==1600&&app.active()->image->height==1000,"RAW confirmation develops original size rather than reusing 800px preview");
    check(waitForDisplay(),"RAW confirmed layer appears on canvas");
    rawDevelopTiming(check,log);
    log<<"RAW_UI inputs="<<lastRawDevelopMetrics.inputs<<" paints="<<lastRawDevelopMetrics.paints<<" heldPaints="<<lastRawDevelopMetrics.heldPaints<<" input_to_paint_ms=";for(auto ms:lastRawDevelopMetrics.latency)log<<ms<<",";log<<"\n";
    auto inserted=*app.active()->image;auto package=folder/L"raw-save.comp";saveProject(app.doc,package);auto reopened=loadProject(package);
    check(rawQAEqual(*reopened.layers[reopened.active].image,inserted),"developed RAW survives project save and reopen exactly");
    command(Undo);check(app.doc.layers.size()==originalDoc.layers.size(),"RAW layer import is one undo step");command(Redo);check(rawQAEqual(*app.active()->image,inserted),"RAW redo restores full-size developed pixels");
    auto stable=app.doc;auto layerCount=stable.layers.size();
    for(int mode:{1,3}){driver=RawDevelopQA{};driver.mode=mode;openPath(raw,true,ImportSize::FitCanvas);check(app.doc.revision==stable.revision&&app.doc.layers.size()==layerCount&&IsWindowEnabled(app.window)&&!app.pixelMoveBusy,"RAW cancel before decode or during confirmation preserves live document");}
    auto broken=folder/L"broken.dng";{std::ofstream out(broken);out<<"not a raw file";}driver=RawDevelopQA{};driver.mode=2;openPath(broken,true);
    check(app.doc.revision==stable.revision&&app.doc.layers.size()==layerCount,"broken RAW displays error without committing");
    driver=RawDevelopQA{};driver.mode=4;Image ordinary(16,16);std::fill(ordinary.pixels.begin(),ordinary.pixels.end(),solid(10,40,90));auto png=folder/L"ordinary.png";savePNG(ordinary,png);
    auto batch=importBatch({png,raw},ImportSize::FitCanvas);
    check(batch.imported==2&&batch.failures.empty()&&app.doc.layers.size()==layerCount+2,"mixed PNG and RAW batch shares native develop flow");command(Undo);check(app.doc.layers.size()==layerCount,"mixed RAW batch remains one undo step");
    driver=RawDevelopQA{};driver.mode=4;
    {auto names=raw.wstring();names.push_back(L'\0');names.push_back(L'\0');auto memory=GlobalAlloc(GHND,sizeof(DROPFILES)+names.size()*sizeof(wchar_t));auto drop=static_cast<DROPFILES*>(GlobalLock(memory));drop->pFiles=sizeof(DROPFILES);drop->fWide=TRUE;drop->pt={app.u(150),app.u(230)};std::memcpy(reinterpret_cast<char*>(drop)+sizeof(DROPFILES),names.data(),names.size()*sizeof(wchar_t));GlobalUnlock(memory);SendMessage(app.window,WM_DROPFILES,WPARAM(memory),0);
        check(app.doc.layers.size()==layerCount+1&&app.active()->image->width==1600,"Explorer RAW drop uses develop panel and retains full-resolution pixels");command(Undo);check(app.doc.layers.size()==layerCount,"RAW Explorer drop undoes as one step");}
    driver=RawDevelopQA{};driver.mode=4;auto tabs=projectTabs.size();openPath(raw,false);
    check(app.doc.width==1600&&app.doc.height==1000&&app.path.empty()&&projectTabs.size()>=tabs,"RAW Open creates unsaved full-size document protecting source");
    std::ifstream in(raw,std::ios::binary);std::vector<char> after((std::istreambuf_iterator<char>(in)),{});check(after.size()==size&&std::memcmp(after.data(),data,size)==0,"RAW source remains byte-identical after import reset cancel save and batch");
    check(fs::exists(fs::path(app.settingsPath).parent_path()/L"CompositorWindows-data"/L"raw"/L"raw-source.zip")||FindResourceW(nullptr,MAKEINTRESOURCEW(209),RT_RCDATA),"offline RAW source and license payload available");
    app.importSize=originalMode;saveImportSize(importSizePath(),originalMode);log.flush();
}
