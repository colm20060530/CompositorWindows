// Inspect real native controls, including localized text at fractional DPI.
// This suite opens production dialogs and cancels every edit.
template<class Check,class Wait> __declspec(noinline) static void smokeDialogLayouts(Check& check,std::ofstream& log,Wait& waitForDisplay){
    const auto layoutDocument=app.doc;const auto layoutSelection=app.selection;const auto layoutTarget=app.maskTarget;
    const auto layoutTool=app.tool;const bool layoutAlone=app.viewsMaskAlone;const int layoutDpi=int(std::lround(app.dpi*96));RECT layoutWindow{};GetWindowRect(app.window,&layoutWindow);
    Document fixture;fixture.id=newID();fixture.width=320;fixture.height=220;fixture.active=0;Layer layer;layer.id=newID();layer.name=L"Layout / 布局";layer.width=320;layer.height=220;layer.image=std::make_shared<Image>(320,220);
    for(int y=0;y<220;++y)for(int x=0;x<320;++x)layer.image->at(x,y)=solid(uint8_t(30+x*200/320),uint8_t(40+y*170/220),130);fixture.layers={layer};
    app.doc=fixture;app.selection={};app.maskTarget.clear();app.viewsMaskAlone=false;app.tool=MoveTool;sync();fit();requestRender();check(waitForDisplay(),"button layout fixture rendered");
    auto rectangle=[](HWND parent,HWND control){RECT result{};GetWindowRect(control,&result);MapWindowPoints(nullptr,parent,reinterpret_cast<POINT*>(&result),2);return result;};
    auto audit=[&](HWND window){
        RECT client{};GetClientRect(window,&client);std::vector<RECT> buttons;
        for(auto control=GetWindow(window,GW_CHILD);control;control=GetWindow(control,GW_HWNDNEXT)){
            wchar_t cls[32]{};GetClassName(control,cls,32);if(lstrcmpi(cls,L"BUTTON")||!IsWindowVisible(control)||GetDlgCtrlID(control)==RangeClose)continue;
            const RECT bounds=rectangle(window,control);const int id=GetDlgCtrlID(control);auto caption=text(control);log<<"LAYOUT dpi="<<int(app.dpi*96)<<" id="<<id<<" text="<<utf8(caption)<<" rect="<<bounds.left<<","<<bounds.top<<","<<bounds.right<<","<<bounds.bottom<<"\n";
            check(bounds.left>=0&&bounds.top>=0&&bounds.right<=client.right&&bounds.bottom<=client.bottom,"native button stays inside dialog client bounds");
            for(const RECT& previous:buttons){RECT overlap{};check(!IntersectRect(&overlap,&bounds,&previous),"visible native button hit areas do not overlap");}buttons.push_back(bounds);
            // Small color swatches deliberately show color instead of their accessible hex name.
            if(id>=100&&id<=167&&GetDlgItem(window,148)&&GetDlgItem(window,167))continue;
            // Canvas anchor buttons draw arrows; their names are accessibility labels.
            if(id>=100&&id<=108&&GetDlgItem(window,108)&&GetDlgItem(window,23))continue;
            auto dc=GetDC(control);auto font=SelectObject(dc,reinterpret_cast<HFONT>(SendMessage(control,WM_GETFONT,0,0)));SIZE size{};GetTextExtentPoint32(dc,caption.c_str(),int(caption.size()),&size);SelectObject(dc,font);ReleaseDC(control,dc);
            const int padding=(GetWindowLongPtr(control,GWL_STYLE)&BS_TYPEMASK)==BS_AUTOCHECKBOX?app.u(24):app.u(12);
            check(caption.empty()||size.cx+padding<=bounds.right-bounds.left,"localized button caption fits without clipping");
        }
    };
    auto row=[&](HWND window,int left,int right,std::initializer_list<int> ids){
        int previousRight=0,previousWidth=0,previousGap=-1,top=0,bottom=0,index=0;
        HWND previousEnabled=nullptr;
        for(int id:ids){auto control=GetDlgItem(window,id);check(control&&IsWindowVisible(control),"action row contains the expected visible controls");RECT r=rectangle(window,control);int width=r.right-r.left;
            if(IsWindowEnabled(control)){if(previousEnabled)check(GetNextDlgTabItem(window,previousEnabled,FALSE)==control,"keyboard Tab follows visible action row from left to right");previousEnabled=control;}
            if(index==0){check(r.left==app.u(left),"action row starts at its shared content edge");top=r.top;bottom=r.bottom;}
            else{int gap=r.left-previousRight;check(r.top==top&&r.bottom==bottom&&std::abs(width-previousWidth)<=1,"action row buttons share a baseline height and equal width");check(gap>=app.u(8)&& (previousGap<0||std::abs(gap-previousGap)<=1),"action row spacing is uniform and remains usable at fractional DPI");previousGap=gap;}
            previousRight=r.right;previousWidth=width;++index;
        }check(previousRight==app.u(right),"action row ends at its shared content edge");
    };
    auto footer=[&](HWND window,int right,int width=120){row(window,right-width*2-12,right,{IDCANCEL,IDOK});};
    auto capture=[&](HWND window,const wchar_t* name){if(int(app.dpi*96)!=96)return;RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".layout-"+name+L".png",window,true);};
    for(int dpi:{96,120,144}){
        RECT proposed{layoutWindow.left,layoutWindow.top,layoutWindow.left+1100*dpi/96,layoutWindow.top+740*dpi/96};SendMessage(app.window,WM_DPICHANGED,MAKEWPARAM(dpi,dpi),LPARAM(&proposed));
        for(int mode=0;mode<3;++mode)showLevelsSheet([&](LevelsSheet& f){
            auto layoutReadyDeadline=GetTickCount64()+5000;while(!f.ready&&GetTickCount64()<layoutReadyDeadline){levelsTick(f);Sleep(1);}check(f.ready,"layout capture waits for histogram and enabled action buttons");
            if(mode==0){row(f.window,24,436,{17,18,23});row(f.window,24,436,{24,25,26});row(f.window,24,436,{16,22});}
            else if(mode==1){row(f.window,24,436,{17,18});row(f.window,24,436,{16,22});}
            else{SendDlgItemMessage(f.window,10,CB_SETCURSEL,1,0);SendMessage(f.window,WM_COMMAND,MAKEWPARAM(10,CBN_SELCHANGE),0);row(f.window,24,436,{24,25,26,27});row(f.window,24,436,{17,16,22});}
            footer(f.window,436);audit(f.window);capture(f.window,mode==0?L"levels":mode==1?L"curves":L"hue");SendMessage(f.window,WM_COMMAND,IDCANCEL,0);
        },mode==1,mode==2);
        for(int kind=int(ToneKind::Exposure);kind<=int(ToneKind::CameraRaw);++kind){
            bool opened=false;showLevelsSheet([&](LevelsSheet& f){opened=true;row(f.window,24,436,{16,22});footer(f.window,436);audit(f.window);
                if(f.tone.kind==ToneKind::CameraRaw)for(int page=0;page<23;++page){SendDlgItemMessage(f.window,1130,CB_SETCURSEL,page,0);SendMessage(f.window,WM_COMMAND,MAKEWPARAM(1130,CBN_SELCHANGE),0);audit(f.window);}
                SendMessage(f.window,WM_COMMAND,IDCANCEL,0);},false,false,ToneKind(kind));check(opened,"tonal parameter dialog included in native layout audit");
        }
        for(int kind=0;kind<6;++kind)showEffectsSheet(EffectKind(kind),[&](EffectsSheet& f){if(kind==0)row(f.window,20,440,{21,23,25});else row(f.window,20,440,{23,25});footer(f.window,440);audit(f.window);if(kind==1)capture(f.window,L"shadow");SendMessage(f.window,WM_COMMAND,IDCANCEL,0);});
        showNewCanvas([&](NewCanvasDialog& f){row(f.window,24,496,{20,21,IDCANCEL,IDOK});audit(f.window);capture(f.window,L"new-canvas");SendMessage(f.window,WM_COMMAND,IDCANCEL,0);});
        showCanvasSize([&](CanvasSizeDialog& f){footer(f.window,620);audit(f.window);SendMessage(f.window,WM_COMMAND,IDCANCEL,0);});
        for(int mode:{0,1,3}){ImageSheet f(mode);showImageSheet(f,[&](ImageSheet& sheet){footer(sheet.window,mode==0?470:mode==1?380:395);audit(sheet.window);SendMessage(sheet.window,WM_COMMAND,IDCANCEL,0);});}
        showGridSheet([&](GridSheet& f){row(f.window,18,430,{18,IDCANCEL,IDOK});audit(f.window);capture(f.window,L"grid");SendMessage(f.window,WM_COMMAND,IDCANCEL,0);});
        showShortcuts([&](ShortcutEditor& f){row(f.window,404,590,{12,13});footer(f.window,590,100);audit(f.window);SendMessage(f.window,WM_COMMAND,IDCANCEL,0);});
        showColorPicker([&](ColorPicker& f){footer(f.window,730);audit(f.window);capture(f.window,L"color-picker");SendMessage(f.window,WM_COMMAND,IDCANCEL,0);});
        showJPEGSheet([&](JPEGSheet& f){footer(f.window,580);audit(f.window);SendMessage(f.window,WM_COMMAND,IDCANCEL,0);});
        app.doc.pixelSelection=marqueeSelection({120,90,150,120},MarqueeShape::Rectangle,false,320,220);
        showContentFillSheet([&](ContentFillSheet& f){footer(f.window,418,110);audit(f.window);SendMessage(f.window,WM_COMMAND,IDCANCEL,0);});app.doc.pixelSelection.reset();
        beginRange();check(bool(rangeEdit),"color range floating panel opens for layout audit");row(rangeEdit->window,18,336,{RangeReplace,RangeAdd,RangeRemove});footer(rangeEdit->window,336,104);audit(rangeEdit->window);finishRange(false);
        PSDReadResult layoutConversion;layoutConversion.document=app.doc;layoutConversion.conversions.push_back({layer.id,layer.name,PSDConversionKind::SmartObjectPixels,"norm"});
        psdConversionInspector=[&](PSDConversionDialog& f){footer(f.window,616);audit(f.window);capture(f.window,L"psd-conversions");SendMessage(f.window,WM_COMMAND,IDCANCEL,0);};check(!showPSDConversions(layoutConversion,L"layout.psd"),"conversion review participates in each DPI layout audit without applying staged document");psdConversionInspector={};
        check(app.doc.layers.size()==1&&app.doc.layers[0].image==layer.image&&!app.doc.pixelSelection,"canceled layout inspections preserve source layers and selection");
    }
    app.doc=layoutDocument;app.selection=layoutSelection;app.maskTarget=layoutTarget;app.tool=layoutTool;app.viewsMaskAlone=layoutAlone;SendMessage(app.window,WM_DPICHANGED,MAKEWPARAM(layoutDpi,layoutDpi),LPARAM(&layoutWindow));sync();fit();requestRender();check(waitForDisplay(),"layout audit restores editor and pending render");
}
