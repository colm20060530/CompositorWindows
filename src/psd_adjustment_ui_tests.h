{
    auto importedAdjustments=importRoot/L"psd-adjustments-demo.psd";
    psdFixture::write(importedAdjustments,psdFixture::make(psdFixture::adjustmentDemo(),false,800,500));
    psdFixture::write(importRoot/L"psb-adjustments-demo.psb",psdFixture::make(psdFixture::adjustmentDemo(),true,800,500));
    auto importedBegin=std::chrono::steady_clock::now();openPath(importedAdjustments,false);
    check(app.doc.layers.size()==6&&app.doc.layers[3].adjustment&&app.doc.layers[4].adjustment&&app.doc.layers[5].adjustment,"PSD Open retains three independent editable adjustment rows");
    check(app.notice==L"PSD imported with editable adjustments; appearance may differ from Photoshop."&&app.path.empty(),"PSD adjustment import reports conversion boundary in status and never saves over source");
    check(waitForDisplay(),"imported combined PSD adjustment stack publishes complete preview");log<<"PSD_ADJUSTMENT_OPEN visible_ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-importedBegin).count()<<"\n";
    auto sourcePixels=app.doc.layers[0].image;auto importedModel=app.doc;
    auto importedWait=[&](LevelsSheet& f){auto end=GetTickCount64()+8000;while(GetTickCount64()<end){levelsTick(f);if(!f.failure.empty())throw std::runtime_error(utf8(f.failure));if(f.ready&&!f.pending&&!f.work.valid())return;std::this_thread::sleep_for(std::chrono::milliseconds(1));}throw std::runtime_error("PSD adjustment editor timed out.");};
    for(int importedIndex=3;importedIndex<6;++importedIndex){
        app.doc.active=importedIndex;app.selection={};app.maskTarget.clear();app.history.clear();sync();auto importedOriginal=app.active()->adjustment;auto importedKind=importedOriginal->kind;
        std::shared_ptr<const LayerAdjustment> importedDraft;double importedWorst=0;
        bool importedAccepted=showLevelsSheet([&](LevelsSheet& f){
            importedWait(f);check(f.adjustmentMode&&*editedAdjustment(f)==*importedOriginal,"PSD adjustment editor initializes exact imported levels curve or hue parameters");
            for(int sample=0;sample<6;++sample){auto sampleStart=std::chrono::steady_clock::now();
                if(importedKind==AdjustmentKind::Levels)SetWindowText(GetDlgItem(f.window,12),number(1.2+sample*.1).c_str());
                else if(importedKind==AdjustmentKind::Curves){f.curves.channels[0]={{0,0},{128,double(160+sample*5)},{255,255}};queueLevelsPreview(f);refreshCurvesSheet(f);}
                else SetWindowText(GetDlgItem(f.window,11),std::to_wstring(10+sample*2).c_str());
                importedWait(f);check(waitForDisplay(),"imported PSD parameter change reaches canvas before confirming dialog");importedWorst=std::max(importedWorst,std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-sampleStart).count());
                importedDraft=editedAdjustment(f);auto expected=app.doc;expected.layers[size_t(importedIndex)].adjustment=importedDraft;auto pixels=composite(expected);
                check(app.adjustmentPreview&&*app.adjustmentPreview==*importedDraft&&app.active()->adjustment==importedOriginal&&!memcmp(app.display->pixels.data(),pixels.pixels.data(),pixels.pixels.size()*4),"imported PSD latest preview matches complete combined stack while original metadata remains provisional");
            }
            check(app.doc.layers[0].image==sourcePixels&&!app.history.canUndo(),"editing imported PSD adjustment preserves original raster and provisional history");
            RedrawWindow(f.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".psd-adjustment-"+std::to_wstring(importedIndex)+L".png",f.window,true);SendMessage(f.window,WM_COMMAND,IDOK,0);
        },importedKind==AdjustmentKind::Curves,importedKind==AdjustmentKind::Hue,ToneKind::None,true);
        check(importedAccepted&&*app.active()->adjustment==*importedDraft&&!app.active()->image,"confirm imported PSD adjustment retains editable object without rasterizing");
        log<<"PSD_ADJUSTMENT_EDIT kind="<<int(importedKind)<<" worst_combined_visible_ms="<<importedWorst<<" samples=6\n";
        command(Undo);check(app.active()->adjustment==importedOriginal,"PSD adjustment parameter edit undoes in one step");command(Redo);check(*app.active()->adjustment==*importedDraft,"PSD adjustment parameter redo restores exact latest settings");
        auto importedBeforeCancel=app.active()->adjustment;showLevelsSheet([&](LevelsSheet& f){importedWait(f);SendMessage(f.window,WM_COMMAND,IDCANCEL,0);},importedKind==AdjustmentKind::Curves,importedKind==AdjustmentKind::Hue,ToneKind::None,true);
        check(app.active()->adjustment==importedBeforeCancel&&!app.adjustmentPreview&&!app.levelsWindow,"cancel imported adjustment reopen retains last confirmed parameters");
        int importedRow=-1;for(size_t item=0;item<app.listItems.size();++item)if(!app.listItems[item].effect&&app.doc.layers[app.rows[app.listItems[item].layerRow].index].id==app.active()->id)importedRow=int(item);
        RECT importedRowRect{};SendMessage(app.list,LB_SETTOPINDEX,importedRow,0);SendMessage(app.list,LB_GETITEMRECT,importedRow,LPARAM(&importedRowRect));RemoveProp(app.window,L"PSDAdjustmentDoubleSeen");
        SetTimer(app.window,0x57d1,16,[](HWND owner,UINT,UINT_PTR timer,DWORD){if(app.levelsWindow&&GetWindow(app.levelsWindow,GW_OWNER)==owner&&IsWindowVisible(app.levelsWindow)){SetProp(owner,L"PSDAdjustmentDoubleSeen",HANDLE(1));KillTimer(owner,timer);SendMessage(app.levelsWindow,WM_COMMAND,IDCANCEL,0);}});
        SendMessage(app.list,WM_LBUTTONDBLCLK,MK_LBUTTON,MAKELPARAM(app.u(55),importedRowRect.top+app.u(28)));KillTimer(app.window,0x57d1);
        check(RemoveProp(app.window,L"PSDAdjustmentDoubleSeen")!=nullptr&&app.active()->adjustment==importedBeforeCancel&&!app.levelsWindow,"actual double click on imported adjustment thumbnail opens editable panel and cancels cleanly");
    }
    auto importedSaved=importRoot/L"PSD可编辑调整.comp";saveProject(app.doc,importedSaved);auto importedReload=loadProject(importedSaved);auto importedBefore=composite(app.doc),importedAfter=composite(importedReload);
    check(importedReload.layers.size()==6&&*importedReload.layers[3].adjustment==*app.doc.layers[3].adjustment&&*importedReload.layers[4].adjustment==*app.doc.layers[4].adjustment&&*importedReload.layers[5].adjustment==*app.doc.layers[5].adjustment&&!memcmp(importedBefore.pixels.data(),importedAfter.pixels.data(),importedBefore.pixels.size()*4),"PSD edited adjustment metadata masks and composite survive actual project storage");
    app.doc=importedModel;app.selection={};app.maskTarget=app.doc.layers[3].id;app.doc.active=3;sync();command(ShowMaskAlone);check(app.viewsMaskAlone&&waitForDisplay(),"imported PSD adjustment mask is separately viewable from its row");command(ShowMaskAlone);app.maskTarget.clear();sync();
    auto importedCount=app.doc.layers.size();nativeImport(importRoot/L"psb-adjustments-demo.psb",ImportSize::Original);check(app.doc.layers.size()==importedCount+7&&app.active()->isGroup,"PSB native Import preserves adjustment layers in one wrapper group");command(Undo);check(app.doc.layers.size()==importedCount,"whole PSB adjustment import undoes once");
    auto importedBad=psdFixture::adjustmentDemo();importedBad[4].extras[0].second.resize(9);auto badPath=importRoot/L"broken-adjustment.psd";psdFixture::write(badPath,psdFixture::make(importedBad,false,800,500));auto unchanged=app.doc;bool rejectedAdjustment=false;try{openPath(badPath,false);}catch(const std::exception&){rejectedAdjustment=true;}check(rejectedAdjustment&&app.doc.id==unchanged.id&&app.doc.revision==unchanged.revision&&app.doc.layers.size()==unchanged.layers.size(),"malformed PSD adjustment rejects complete file without replacing editor document");
    app.doc.active=5;app.selection={};app.maskTarget.clear();sync();check(waitForDisplay(),"PSD adjustment demo final render completes");RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".psd-adjustments.png");
}
