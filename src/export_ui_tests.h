{
    auto saved=app.doc;auto savedHistory=app.history;auto savedSelection=app.selection;auto savedMask=app.maskTarget;auto savedNotice=app.notice;
    Document fixture;fixture.id=newID();fixture.width=257;fixture.height=301;fixture.resolution=144;fixture.active=0;
    Layer base;base.id=newID();base.name=L"Export fixture";base.width=fixture.width;base.height=fixture.height;base.image=std::make_shared<Image>(fixture.width,fixture.height);
    for(int y=0;y<fixture.height;++y)for(int x=0;x<fixture.width;++x)base.image->at(x,y)=solid(uint8_t(x),uint8_t(y),uint8_t(x+y),uint8_t(20+(x+y)%236));fixture.layers={base};app.doc=fixture;app.selection={};app.maskTarget.clear();app.history.clear();sync();
    auto root=app.smokePath.parent_path();auto png=root/L"background-export.png",jpg=root/L"background-export.jpg";
    auto bytes=[](const fs::path& path){std::ifstream file(path,std::ios::binary);return std::vector<uint8_t>((std::istreambuf_iterator<char>(file)),{});};
    auto seed=[](const fs::path& path){std::ofstream file(path,std::ios::binary|std::ios::trunc);file<<"original destination";};
    auto noStaged=[&](const fs::path& target){auto prefix=target.filename().wstring()+L".saving-";for(const auto& item:fs::directory_iterator(target.parent_path()))if(item.path().filename().wstring().rfind(prefix,0)==0)return false;return true;};
    seed(png);auto pngDone=exportPNGBackground(png);auto actual=loadImage(png),expected=decodeImageBytes(encodePNG(composite(fixture)));
    check(pngDone&&actual.width==expected.width&&actual.height==expected.height&&!std::memcmp(actual.pixels.data(),expected.pixels.data(),actual.pixels.size()*4),"background PNG exports complete alpha composite with unchanged band boundaries");
    check(noStaged(png)&&!app.history.canUndo()&&app.doc.revision==fixture.revision&&!activeQuietTask,"successful PNG replaces destination without temporary files or document history");
    JPEGOptions options;options.quality=.82;auto encoded=encodeJPEG(composite(fixture),options,fixture.resolution);seed(jpg);auto jpgDone=exportJPEGBackground(jpg,encoded.data);
    check(jpgDone&&bytes(jpg)==encoded.data&&noStaged(jpg)&&!app.history.canUndo(),"background JPEG publishes exactly the confirmed encoded bytes and no history");
    for(int kind=0;kind<2;++kind){auto path=kind?jpg:png;seed(path);auto original=bytes(path);auto started=[](QuietTask&){PostMessage(app.window,WM_KEYDOWN,VK_ESCAPE,0);};
        bool done=kind?exportJPEGBackground(path,encoded.data,started):exportPNGBackground(path,started);
        check(!done&&bytes(path)==original&&noStaged(path)&&!activeQuietTask&&!app.pixelMoveBusy,"Escape cancels background export and preserves the previous destination");
    }
    auto folder=root/L"export-destination-directory";fs::create_directories(folder);bool failed=false;try{exportPNGBackground(folder);}catch(const std::exception&){failed=true;}
    check(failed&&fs::is_directory(folder)&&noStaged(folder)&&!activeQuietTask&&!app.pixelMoveBusy,"failed final replacement leaves existing destination and cleans staged PNG");
    seed(png);auto original=bytes(png);bool stale=false;try{exportPNGBackground(png,[](QuietTask&){++app.doc.revision;});}catch(const std::exception&){stale=true;}
    check(stale&&bytes(png)==original&&noStaged(png),"stale snapshot is refused before replacing an existing PNG");app.doc=fixture;
    struct Probe{std::atomic<bool> release{false};ULONGLONG began=0;int ticks=0;bool status=false;};Probe probe;
    WNDCLASS cls{};cls.hInstance=app.instance;cls.lpszClassName=L"CompositorExportProbe";cls.lpfnWndProc=[](HWND w,UINT m,WPARAM wp,LPARAM lp)->LRESULT{if(m==WM_NCCREATE)SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams));auto p=reinterpret_cast<Probe*>(GetWindowLongPtr(w,GWLP_USERDATA));if(m==WM_TIMER&&p){++p->ticks;if(app.notice==L"Processing image. Press Esc to cancel.")p->status=true;if(GetTickCount64()-p->began>=360)p->release.store(true);return 0;}return DefWindowProc(w,m,wp,lp);};RegisterClass(&cls);
    HWND timer=CreateWindow(cls.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,app.instance,&probe);check(timer!=nullptr,"export responsiveness probe creates message-only timer");probe.began=GetTickCount64();SetTimer(timer,1,16,nullptr);
    bool responsive=exportStaged(png,[&](const fs::path& path,const std::atomic<bool>* stop){auto deadline=GetTickCount64()+5000;while(!probe.release.load()){if(stop->load()||GetTickCount64()>deadline)throw std::runtime_error("Export probe stopped.");Sleep(1);}writeImageBytesAtomic(encoded.data,path);});KillTimer(timer,1);DestroyWindow(timer);
    check(responsive&&probe.ticks>=3&&probe.status&&noStaged(png),"slow background export pumps window messages and displays cancelable status without a progress popup");
    app.doc=std::move(saved);app.history=std::move(savedHistory);app.selection=std::move(savedSelection);app.maskTarget=savedMask;app.notice=savedNotice;sync();requestRender();check(waitForDisplay(),"export tests restore the prior document and renderer");
}
