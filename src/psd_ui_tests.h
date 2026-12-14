{
    auto psdPath=importRoot/L"中文 分层.psd",psbPath=importRoot/L"中文 分层.psb";
    psdFixture::write(psdPath,psdFixture::make(psdFixture::grouped()));psdFixture::write(psbPath,psdFixture::make(psdFixture::grouped(),true));
    auto tabsBefore=projectTabs.size();auto start=GetTickCount64();openPath(psdPath,false);
    check(projectTabs.size()==tabsBefore+1&&app.doc.width==8&&app.doc.height==6&&app.doc.layers.size()==5&&app.doc.resolution==144,"PSD Open creates a separate layered document at source size and resolution");
    check(app.path.empty()&&app.doc.revision!=app.savedRevision,"PSD imported source is unsaved and Save cannot overwrite original PSD");
    check(!app.active()->visible&&text(ctl(TransformScale))==L"100.00","PSD initially selected hidden raster reports correct source scale");
    check(waitForDisplay()&&!activeQuietTask&&!app.pixelMoveBusy,"PSD decoded and rendered through quiet background worker with no processing popup");log<<"PSD_OPEN decode_to_visible_ms="<<GetTickCount64()-start<<"\n";
    auto source=loadPSD(psdPath);auto expected=composite(source);check(!memcmp(app.display->pixels.data(),expected.pixels.data(),expected.pixels.size()*4),"PSD initial UI pixels match decoded layered composite");
    app.doc.active=1;app.selection={};sync();command(Visibility);check(!app.doc.layers[1].visible,"PSD imported layer supports native visibility command");command(Undo);check(app.doc.layers[1].visible,"PSD imported layer visibility undo restores state");
    nativeImport(psbPath,ImportSize::FitCanvas);
    check(app.doc.layers.size()==11&&app.active()->isGroup&&app.doc.width==8&&app.doc.layers[7].parentID==app.doc.layers[9].id,"PSB native import chooser preserves nested group and pixel coordinates");
    auto grouped=app.doc;command(Undo);check(app.doc.layers.size()==5,"PSD entire imported group undoes in one step");command(Redo);check(app.doc.layers.size()==11&&app.doc.layers[5].id==grouped.layers[5].id,"PSD entire imported group redo preserves identities");
    auto rejectedPath=importRoot/L"unsupported-text.psd";psdFixture::Spec unsupported;unsupported.unsupportedKey="TySh";psdFixture::write(rejectedPath,psdFixture::make({unsupported}));
    auto beforeReject=app.doc;auto beforeTabs=projectTabs.size();bool psdRejected=false;try{openPath(rejectedPath,false);}catch(const std::exception&){psdRejected=true;}
    check(psdRejected&&app.doc.id==beforeReject.id&&app.doc.revision==beforeReject.revision&&projectTabs.size()==beforeTabs,"PSD unsupported text refuses Open without replacing current document or tabs");
    auto broken=psdFixture::make(psdFixture::grouped());broken.resize(70);psdFixture::write(importRoot/L"broken.psd",broken);psdRejected=false;try{openPath(importRoot/L"broken.psd",true);}catch(const std::exception&){psdRejected=true;}
    check(psdRejected&&app.doc.revision==beforeReject.revision&&app.doc.layers.size()==11,"PSD truncated Import leaves current layers unchanged");
    auto canceled=decodePhotoshop(psdPath,true,[](QuietTask& task){task.cancel.store(true);});check(!canceled&&!activeQuietTask&&app.doc.revision==beforeReject.revision,"PSD worker cancellation restores editor and commits nothing");
    auto psdSaved=importRoot/L"PSD 导入保存.comp";saveProject(app.doc,psdSaved);auto again=loadProject(psdSaved);auto beforePixels=composite(app.doc),afterPixels=composite(again);
    check(again.layers.size()==11&&!memcmp(beforePixels.pixels.data(),afterPixels.pixels.data(),beforePixels.pixels.size()*4),"PSD UI imported nested groups and masks save/reopen byte-exact composite");
    auto beforeDrop=app.doc.layers.size();dropFile(psbPath);check(app.doc.layers.size()==beforeDrop+6,"PSB Explorer drop imports all layers in one wrapper group");
    check(waitForDisplay(),"PSD post-drop preview completes");
    auto demoPath=importRoot/L"psd-layer-demo.psd";psdFixture::write(demoPath,psdFixture::make(psdFixture::demo(),false,800,500));
    psdFixture::write(importRoot/L"psb-layer-demo.psb",psdFixture::make(psdFixture::demo(),true,800,500));
    auto demoStart=GetTickCount64();openPath(demoPath,false);check(waitForDisplay()&&app.doc.layers.size()==5,"PSD 800x500 demo layers mask and clipping render in actual editor");log<<"PSD_DEMO decode_to_visible_ms="<<GetTickCount64()-demoStart<<"\n";
    app.doc.active=1;app.selection={};sync();
    log<<"PSD_INSPECTOR source="<<(app.active()->image?app.active()->image->width:0)<<" target="<<bool(handleTarget(app.doc,maskSelected(),app.selection.ids))<<" scale="<<utf8(text(ctl(TransformScale)))<<"\n";log.flush();
    check(text(ctl(TransformScale))==L"100.00"&&SendMessage(ctl(TransformSampling),CB_GETCURSEL,0,0)==int(LayerSampling::High),"PSD selected raster layer shows 100 percent scale and high quality sampling");
    psdFixture::Spec zipLayer;zipLayer.name=L"ZIP 图层";zipLayer.w=8;zipLayer.h=6;zipLayer.gradient=true;zipLayer.mask=true;zipLayer.zip=3;auto zipPath=importRoot/L"ZIP预测分层.psb";auto zipBytes=psdFixture::make({zipLayer},true,8,6);psdFixture::write(zipPath,zipBytes);auto zipTabs=projectTabs.size();check(openPath(zipPath,false)&&projectTabs.size()==zipTabs+1&&app.doc.layers.size()==1&&app.active()->name==L"ZIP 图层"&&app.active()->mask&&app.active()->image->at(3,2).r==uint8_t(zipLayer.r+3+2*13)&&waitForDisplay(),"native ZIP prediction PSB opens editable gradient layer and mask");auto zipBefore=app.doc.layers.size();nativeImport(zipPath,ImportSize::Original);check(app.doc.layers.size()==zipBefore+2&&app.active()->isGroup,"native ZIP PSB import creates one editable group");command(Undo);check(app.doc.layers.size()==zipBefore,"ZIP PSB grouped import undoes in one step");auto zipSave=importRoot/L"ZIP工程.comp";saveProject(app.doc,zipSave);auto zipReopen=loadProject(zipSave);check(zipReopen.layers[0].mask&&zipReopen.layers[0].image->at(3,2).r==uint8_t(zipLayer.r+3+2*13),"ZIP prediction pixels and mask survive project save reopen");std::ifstream zipOriginal(zipPath,std::ios::binary);std::vector<uint8_t> zipAfter((std::istreambuf_iterator<char>(zipOriginal)),{});check(zipAfter==zipBytes,"ZIP source file remains unchanged after open import and save");
    RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".psd-import.png");
}
