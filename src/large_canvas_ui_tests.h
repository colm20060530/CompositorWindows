#include <wincodec.h>

template<class Check> static void smokeLargeCanvas(Check& check,std::ofstream& log){
    {
        Document scene;scene.id=newID();scene.width=1037;scene.height=1041;scene.active=1;
        for(int index=0;index<2;++index){
            Layer layer;layer.id=newID();layer.width=1037;layer.height=1041;
            layer.x=index?-7:0;layer.y=index?11:0;layer.opacity=index?.61:1.;
            layer.image=std::make_shared<Image>(scene.width,scene.height);
            for(size_t i=0;i<layer.image->pixels.size();++i)
                layer.image->pixels[i]=solid(uint8_t(i),uint8_t(i/17),uint8_t(i/31),uint8_t(i/5));
            scene.layers.push_back(std::move(layer));
        }
        check(StripCompositor::supported(scene),"aligned normal layers enter the GPU path");
        auto reference=composite(scene);
        for(auto driver:{D3D_DRIVER_TYPE_HARDWARE,D3D_DRIVER_TYPE_WARP}){
            std::unique_ptr<StripCompositor> backend;
            try{backend=std::make_unique<StripCompositor>(driver);}
            catch(const std::exception&){
                if(driver==D3D_DRIVER_TYPE_WARP)throw;
                log<<"GPU hardware unavailable, CPU fallback enabled\\n";continue;
            }
            auto actual=backend->render(scene);
            check(!memcmp(actual.pixels.data(),reference.pixels.data(),reference.pixels.size()*4),
                driver==D3D_DRIVER_TYPE_HARDWARE?"D3D11 hardware matches CPU at every pixel":"D3D11 WARP matches CPU at every pixel");
        }
        scene.layers.back().blend=Blend::Multiply;
        check(!StripCompositor::supported(scene),"unsupported blend routes to the CPU");
    }
    const auto root=app.smokePath.parent_path();
    const auto input=root/L"large-canvas-demo.png";
    constexpr int width=18000,height=2000;
    const Pixel amber=solid(218,126,38),blue=solid(34,116,206),green=solid(48,162,116);
    {
        Image fixture(width,height);
        for(int y=0;y<height;++y){
            auto* row=&fixture.at(0,y);
            std::fill_n(row,1024,amber);
            std::fill_n(row+1024,6960,blue);
            std::fill_n(row+7984,width-7984,green);
        }
        savePNG(fixture,input);
    }
    workspacePark();
    auto previous=std::move(projectTabs);
    const auto previousActive=workspaceActive;
    projectTabs.clear();
    ProjectTab first;
    first.parked=std::make_unique<EditorSessionState>();
    first.parked->doc.id=newID();
    projectTabs.push_back(std::move(first));
    workspaceRestore(0);
    auto ready=[&]{
        const auto end=GetTickCount64()+12000;
        while(app.displaySerial!=app.renderSerial&&GetTickCount64()<end){
            MsgWaitForMultipleObjects(0,nullptr,FALSE,20,QS_ALLINPUT);
            MSG message{};
            while(PeekMessage(&message,nullptr,0,0,PM_REMOVE))dispatchEditorMessage(message);
        }
        return app.display&&app.displaySerial==app.renderSerial;
    };
    auto same=[](const Pixel& left,const Pixel& right){return !std::memcmp(&left,&right,sizeof(Pixel));};
    auto repaint=[]{
        RedrawWindow(app.canvas,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);
    };
    const auto start=std::chrono::steady_clock::now();
    check(openPath(input,false)&&ready()&&app.doc.width==width&&app.doc.height==height&&
        same(app.display->at(width-1,height-1),green),"36 megapixel wide PNG opens at its original size and renders the far edge");
    repaint();
    const auto fitTiles=app.bitmap.residentTiles();
    check(fitTiles>16,"fit draws every visible part of the larger image using separate Direct2D textures");
    log<<"LARGE_CANVAS_OPEN_MS "<<std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count()
        <<" texture_tiles_at_fit="<<fitTiles<<"\n";
    RECT client{};
    GetClientRect(app.canvas,&client);
    const POINT center{client.right/2,client.bottom/2};
    auto panTo=[&](double x,double y){
        app.autoFit=false;app.zoom=1;
        app.panX=app.panY=0;
        double ox,oy;canvasOrigin(ox,oy);
        app.panX=center.x-ox-x;
        app.panY=center.y-oy-y;
        repaint();
    };
    panTo(width-350,400);
    check(app.bitmap.residentTiles()>0&&app.bitmap.residentTiles()<fitTiles,
        "actual pixels on the far edge retain only textures intersecting the viewport");
    panTo(1024,400);
    check(app.bitmap.residentTiles()>=2&&app.bitmap.residentTiles()<fitTiles,
        "panning across a texture boundary uploads both adjoining pieces");

    // Read native software-target pixels through the same upload code. The
    // colour boundary makes a missing sample, gap or repeated blend visible.
    Microsoft::WRL::ComPtr<IWICImagingFactory> wic;
    Microsoft::WRL::ComPtr<IWICBitmap> pixels;
    Microsoft::WRL::ComPtr<ID2D1RenderTarget> target;
    check(SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)))&&
        SUCCEEDED(wic->CreateBitmap(80,40,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&pixels))&&
        SUCCEEDED(app.factory->CreateWicBitmapRenderTarget(pixels.Get(),D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_SOFTWARE,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96),&target)),
        "native software target is available for texture-boundary checks");
    CanvasBitmap inspect;
    const auto viewport=D2D1::RectF(0,0,80,40);
    auto draw=[&](const Image& image,float x,float scale){
        const auto bounds=D2D1::RectF(x,-100,x+image.width*scale,-100+image.height*scale);
        target->BeginDraw();
        target->Clear(D2D1::ColorF(0,0.f));
        const bool uploaded=inspect.draw(target.Get(),image,bounds,viewport,viewport,D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        return SUCCEEDED(target->EndDraw())&&uploaded;
    };
    auto sample=[&](int x,int y){
        WICRect point{x,y,1,1};
        Pixel pixel;
        if(FAILED(pixels->CopyPixels(&point,4,4,reinterpret_cast<BYTE*>(&pixel))))throw std::runtime_error("Cannot read texture-boundary sample.");
        return pixel;
    };
    check(draw(*app.display,-984,1)&&same(sample(39,20),amber)&&same(sample(40,20),blue),
        "at actual pixels adjacent tiles meet without a blank or repeated boundary pixel");
    check(draw(*app.display,-728,.75f)&&same(sample(39,20),amber)&&same(sample(40,20),blue),
        "at fractional zoom adjacent tiles share an exact destination boundary");
    check(draw(*app.display,-727.5f,.75f)&&sample(39,20).a==255&&sample(40,20).a==255&&
        sample(39,20).r>blue.r&&sample(40,20).r<amber.r,
        "fractional-pan sampling across a tile boundary keeps neighbouring colour and full alpha");
    inspect.Reset();

    Document edited=app.doc;
    Layer paint;
    paint.id=newID();paint.name=L"Paint across display tiles";paint.x=976;paint.y=378;paint.width=96;paint.height=44;
    paint.image=std::make_shared<Image>(96,44);
    auto effects=std::make_shared<LayerEffects>();
    effects->items[0]=defaultEffect(EffectKind::Stroke);
    auto overlay=defaultEffect(EffectKind::Overlay);
    overlay.color={.85,.20,.1};overlay.opacity=.45;
    effects->items[2]=overlay;
    paint.effects=effects;
    insertLayer(edited,std::move(paint));
    commit(std::move(edited));
    app.history.clear();
    command(BrushTool);
    app.color=RGB(250,220,210);
    app.brushDiameter=14;app.brushHardness=1;app.brushOpacity=1;app.brushSmoothing=0;
    check(ready(),"large canvas with Stroke and Color Overlay is ready for real-window brush input");
    panTo(1024,400);
    auto mouse=[&](UINT event,int dx){
        SendMessage(app.canvas,event,event==WM_LBUTTONUP?0:MK_LBUTTON,MAKELPARAM(center.x+dx,center.y));
    };
    struct FollowMeasurement {
        FollowMeasurement(){brushFollowMeasuring=true;}
        ~FollowMeasurement(){brushFollowMeasuring=false;}
    } measure;
    const auto beforeDraw=brushFollowPaintSequence;
    mouse(WM_LBUTTONDOWN,-24);
    std::vector<double> samples;
    for(int x=-20;x<=24;x+=4){
        const auto tick=std::chrono::steady_clock::now();
        mouse(WM_MOUSEMOVE,x);
        UpdateWindow(app.canvas);
        samples.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-tick).count());
    }
    check(app.dragging&&app.active()->image->at(48,22).a>0&&
        !same(app.display->at(1023,400),amber)&&!same(app.display->at(1024,400),blue)&&
        brushFollowPaintSequence>=beforeDraw+2,
        "held brush paints across both textures with two active effects in the real canvas");
    mouse(WM_LBUTTONUP,24);
    check(!app.dragging&&app.history.canUndo()&&ready(),"release confirms the large-canvas edit on the full-resolution compositor");
    const auto pixel=app.display->at(1024,400);
    command(Undo);
    check(ready()&&same(app.display->at(1024,400),blue),"undo restores pixels on the tile boundary");
    command(Redo);
    check(ready()&&same(app.display->at(1024,400),pixel),"redo restores the edited boundary");
    std::sort(samples.begin(),samples.end());
    log<<"LARGE_CANVAS_BRUSH held_samples="<<samples.size()<<" median_ms="<<samples[samples.size()/2]
        <<" max_ms="<<samples.back()<<"\n";

    const auto project=root/L"large-canvas.comp";
    saveProject(app.doc,project);
    {
        const auto reopened=loadProject(project);
        check(reopened.width==width&&reopened.height==height&&reopened.layers.size()==2&&
            same(reopened.layers.front().image->at(width-1,height-1),green)&&
            same(reopened.layers.back().image->at(48,22),app.active()->image->at(48,22)),
            "large image and editable layers survive project save and reopen");
    }
    auto png=root/L"large-export.png";
    check(exportPNGBackground(png),"large canvas PNG export completes");
    {
        const auto exported=loadImage(png);
        check(exported.width==width&&exported.height==height&&same(exported.at(1024,400),pixel)&&
            same(exported.at(width-1,height-1),green),"large PNG export preserves the edited boundary and entire source dimensions");
    }
    const JPEGOptions jpegOptions{.95,{1,1,1}};
    auto encoded=encodeJPEG(*app.display,jpegOptions,app.doc.resolution);
    const auto jpg=root/L"large-export.jpg";
    const auto farPixel=encoded.preview.at(width-10,height-10);
    check(encoded.preview.width==width&&encoded.preview.height==height&&
        std::abs(int(farPixel.g)-int(green.g))<=3&&exportJPEGBackground(jpg,encoded.data),
        "bounded JPEG encoding retains the full dimensions and correct far-edge colour");
    projectTabs=std::move(previous);
    workspaceRestore(previousActive);
}

