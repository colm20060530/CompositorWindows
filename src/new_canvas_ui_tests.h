{
    finishLayerRename(false,false);finishHandleEdit(true);finishDrag();cancelMarquee();crop.rect.reset();
    workspacePark();auto savedTabs=std::move(projectTabs);auto savedActive=workspaceActive;auto savedClipboard=std::move(app.clipboard);
    app.clipboard=std::make_unique<MemoryClipboard>();projectTabs.clear();ProjectTab tab;tab.parked=std::make_unique<EditorSessionState>();tab.parked->doc.id=newID();projectTabs.push_back(std::move(tab));workspaceRestore(0);
    auto select=[](HWND w,int id,int value){SendDlgItemMessage(w,id,CB_SETCURSEL,value,0);SendMessage(w,WM_COMMAND,MAKEWPARAM(id,CBN_SELCHANGE),LPARAM(GetDlgItem(w,id)));};
    auto originalID=app.doc.id;auto start=GetTickCount64();
    auto canceled=showNewCanvas([&](NewCanvasDialog& f){
        check(f.draft.options()->width==1920&&f.draft.options()->height==1080&&f.draft.resolution==72&&!f.clipboard,"new dialog starts author screen size and never remembers old print settings");
        check(!IsWindowEnabled(app.window)&&IsWindowEnabled(GetDlgItem(f.window,IDOK))&&!IsWindowEnabled(GetDlgItem(f.window,16)),"new dialog disables owner and exposes valid Create without clipboard");
        RedrawWindow(f.window,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_ALLCHILDREN);smokeCapture(app.smokePath.wstring()+L".new-canvas.png",f.window,true);
        struct PresetDriver {
            HMENU menu=nullptr;bool timeout=false,styled=false,submitted=false;int ticks=0;fs::path capture;
            static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD){
                auto self=reinterpret_cast<PresetDriver*>(GetProp(owner,L"CompositorNewPresetDriver"));if(!self)return;if(self->submitted){KillTimer(owner,0x4984);return;}
                if(++self->ticks>120){self->timeout=true;KillTimer(owner,0x4984);EndMenu();return;}
                if(!self->menu)for(const auto& pair:darkmenu::resources.items)if(GetMenuItemCount(pair.first)==13&&GetMenuItemID(pair.first,0)==100&&GetMenuItemID(pair.first,2)==101){self->menu=pair.first;break;}
                if(!self->menu)return;MENUINFO info{sizeof(info)};info.fMask=MIM_BACKGROUND;GetMenuInfo(self->menu,&info);self->styled=info.hbrBack==darkmenu::resources.brush;
                HWND popup=nullptr;for(;;){popup=FindWindowEx(nullptr,popup,L"#32768",nullptr);if(!popup)return;DWORD process=0;GetWindowThreadProcessId(popup,&process);if(process==GetCurrentProcessId())break;}
                if(!(GetMenuState(self->menu,106,MF_BYCOMMAND)&MF_HILITE)){PostMessage(popup,WM_KEYDOWN,VK_DOWN,0);return;}
                self->submitted=true;KillTimer(owner,0x4984);try{smokeCapture(self->capture,popup);}catch(...){self->timeout=true;EndMenu();return;}PostMessage(popup,WM_KEYDOWN,VK_RETURN,0);
            }
        } presetDriver;
        presetDriver.capture=app.smokePath.wstring()+L".new-canvas-presets.png";POINT oldPointer{};GetCursorPos(&oldPointer);RECT dialogBounds{};GetWindowRect(f.window,&dialogBounds);SetCursorPos(dialogBounds.left+3,dialogBounds.top+3);SetForegroundWindow(f.window);
        SetProp(f.window,L"CompositorNewPresetDriver",&presetDriver);SetTimer(f.window,0x4984,25,PresetDriver::tick);SendMessage(f.window,WM_COMMAND,15,0);KillTimer(f.window,0x4984);RemoveProp(f.window,L"CompositorNewPresetDriver");SetCursorPos(oldPointer.x,oldPointer.y);
        log<<"NEW-CANVAS menu timeout="<<presetDriver.timeout<<" styled="<<presetDriver.styled<<" submitted="<<presetDriver.submitted<<" ticks="<<presetDriver.ticks<<" size="<<utf8(f.draft.width)<<"x"<<utf8(f.draft.height)<<"\n";log.flush();
        check(!presetDriver.timeout&&presetDriver.styled&&f.draft.options()->width==3840&&f.draft.options()->height==2160,"real grouped preset menu uses dark drawing and native keyboard choice updates dimensions");
        check(!darkmenu::resources.items.count(presetDriver.menu),"temporary preset menu releases owner draw resources after selection");
        std::vector<double> latency;for(int i=1;i<=50;++i){auto began=std::chrono::steady_clock::now();SetDlgItemText(f.window,10,std::to_wstring(400+i).c_str());RedrawWindow(GetDlgItem(f.window,30),nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW);latency.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count());}
        std::sort(latency.begin(),latency.end());log<<"BENCHMARK new canvas field-to-painted-summary 3840x2160 preset median-ms="<<latency[25]<<" p95-ms="<<latency[47]<<" max-ms="<<latency.back()<<"\n";
        check(text(GetDlgItem(f.window,30)).find(L"450 × 2160")!=std::wstring::npos,"new canvas summary paints the latest typed value without queued preview lag");
        SetDlgItemText(f.window,10,L"2.5");check(!IsWindowEnabled(GetDlgItem(f.window,IDOK)),"fractional pixel input disables new canvas immediately");
        select(f.window,12,1);select(f.window,13,1);SetDlgItemText(f.window,10,L"1");SetDlgItemText(f.window,11,L"2");auto options=f.draft.options();check(options&&options->width==300&&options->height==600,"real new dialog fields unit and DPI notifications produce correct print size");
        select(f.window,12,0);select(f.window,13,0);check(f.draft.options()->width==300&&f.draft.options()->height==600,"real DPI dropdown in pixels leaves dimensions intact");
        SetDlgItemText(f.window,10,L"16384");SetDlgItemText(f.window,11,L"16384");check(!IsWindowEnabled(GetDlgItem(f.window,IDOK)),"new canvas combined allocation limit disables Create");
        SendMessage(f.window,WM_COMMAND,IDOK,0);check(!f.done&&!f.result,"Return or direct OK cannot bypass invalid canvas dimensions");
        SendMessage(f.window,WM_COMMAND,IDCANCEL,0);
    });
    check(!canceled&&app.doc.id==originalID&&projectTabs.size()==1&&IsWindowEnabled(app.window),"canceling new canvas restores owner and leaves current document untouched");
    auto& memory=static_cast<MemoryClipboard&>(*app.clipboard);ClipboardPacket clipboard;Image clipboardImage(317,199);clipboard.png=encodePNG(clipboardImage);memory.write(clipboard);auto sequence=memory.sequence();
    auto defaultWithClipboard=showNewCanvas([&](NewCanvasDialog& f){check(f.clipboard&&f.draft.options()->width==1920&&f.draft.options()->height==1080&&IsWindowEnabled(GetDlgItem(f.window,16)),"clipboard image leaves default 1920 by 1080 unchanged and clipboard button enabled");SendMessage(f.window,WM_COMMAND,IDOK,0);});check(defaultWithClipboard&&defaultWithClipboard->options.width==1920&&defaultWithClipboard->options.height==1080&&memory.sequence()==sequence,"confirming default canvas ignores clipboard dimensions without modifying clipboard");
    auto result=showNewCanvas([&](NewCanvasDialog& f){
        check(f.clipboard&&f.draft.options()->width==1920&&f.draft.options()->height==1080,"new dialog keeps default dimensions when clipboard has an image");
        SetDlgItemText(f.window,10,L"21");SendMessage(f.window,WM_COMMAND,16,0);check(f.draft.options()->width==317&&f.draft.options()->height==199,"clipboard size button restores suggested dimensions after manual edit");
        select(f.window,14,2);SendMessage(f.window,WM_COMMAND,IDOK,0);
    });check(result&&result->action==NewCanvasAction::Create&&result->options.background==NewCanvasBackground::Black&&memory.sequence()==sequence,"new dialog returns chosen background without changing clipboard");
    auto afterClipboardChoice=showNewCanvas([&](NewCanvasDialog& f){check(f.draft.options()->width==1920&&f.draft.options()->height==1080,"new dialog reopens at default after using clipboard dimensions");SendMessage(f.window,WM_COMMAND,IDCANCEL,0);});check(!afterClipboardChoice&&memory.sequence()==sequence,"cancel after clipboard choice retains clipboard data");
    for(int id:{20,21}){auto action=showNewCanvas([&](NewCanvasDialog& f){SetDlgItemText(f.window,10,L"bad");SendMessage(f.window,WM_COMMAND,id,0);});check(action&&action->action==(id==20?NewCanvasAction::Open:NewCanvasAction::Import)&&app.doc.id==originalID,"Open and Import leave new dialog without requiring valid unused dimensions");}
    // Drive the real File/New command through the modal message pump.
    struct NewDialogDriver {
        bool cancel=false,timedOut=false,useDefaults=false;int ticks=0;
        ~NewDialogDriver(){KillTimer(app.window,0x4983);RemoveProp(app.window,L"CompositorNewCanvasDriver");}
        static void CALLBACK tick(HWND owner,UINT,UINT_PTR,DWORD){
            auto self=reinterpret_cast<NewDialogDriver*>(GetProp(owner,L"CompositorNewCanvasDriver"));if(!self)return;
            HWND dialog=FindWindow(L"CompositorNewCanvas",nullptr);if(++self->ticks>200){self->timedOut=true;KillTimer(owner,0x4983);if(dialog)PostMessage(dialog,WM_CLOSE,0,0);return;}if(!dialog||!IsWindowVisible(dialog))return;
            KillTimer(owner,0x4983);if(self->cancel){PostMessage(dialog,WM_KEYDOWN,VK_ESCAPE,0);return;}
            if(!self->useDefaults){SetDlgItemText(dialog,10,L"7");SetDlgItemText(dialog,11,L"5");for(auto entry:{std::pair<int,int>{13,1},{14,1}}){SendDlgItemMessage(dialog,entry.first,CB_SETCURSEL,entry.second,0);SendMessage(dialog,WM_COMMAND,MAKEWPARAM(entry.first,CBN_SELCHANGE),LPARAM(GetDlgItem(dialog,entry.first)));}}
            PostMessage(dialog,WM_COMMAND,IDOK,0);
        }
        void run(bool cancelIt){cancel=cancelIt;SetProp(app.window,L"CompositorNewCanvasDriver",this);SetTimer(app.window,0x4983,20,tick);command(New);}
    } driver;
    driver.run(false);check(!driver.timedOut&&projectTabs.size()==2&&app.doc.width==7&&app.doc.height==5&&app.doc.resolution==300&&app.active()&&app.active()->name==tr(L"Background")&&!app.history.canUndo(),"real File New creates independent editable background tab with DPI and clean history");
    check(workspaceName(app)==std::wstring(tr(L"Untitled"))+L" 2","real New dialog names the second canvas Untitled 2");app.savedRevision=app.doc.revision;check(workspaceClose(workspaceActive)&&projectTabs.size()==1,"close the second canvas through the real workspace");driver.run(false);check(!driver.timedOut&&projectTabs.size()==2&&workspaceName(app)==std::wstring(tr(L"Untitled"))+L" 2","real New dialog reuses Untitled 2 after closing it");
    check(waitForDisplay()&&app.display->at(0,0).r==255&&app.display->at(6,4).a==255,"new background paints correct full resolution pixels in actual canvas");
    auto project=app.smokePath.parent_path()/L"new-canvas-native.comp";saveProject(app.doc,project);auto reloaded=loadProject(project);check(reloaded.width==7&&reloaded.height==5&&reloaded.resolution==300&&reloaded.layers[0].name==tr(L"Background")&&decodefixture::equal(composite(reloaded),*app.display),"new document actual project save reload preserves background and resolution");
    auto createdID=app.doc.id;driver.run(true);check(!driver.timedOut&&app.doc.id==createdID&&projectTabs.size()==2,"Escape cancels real New command without extra tab or edits");
    check(workspaceSelect(0)&&app.doc.id==originalID&&app.doc.layers.empty(),"previous tab and initial empty canvas survive new document workflow");
    driver.useDefaults=true;driver.run(false);check(!driver.timedOut&&app.doc.width==1920&&app.doc.height==1080&&memory.sequence()==sequence,"real New command creates default-sized canvas even while clipboard contains a different image");
    log<<"BENCHMARK new canvas modal checks total-ms="<<GetTickCount64()-start<<" (includes automation and screenshot; not input latency)\n";
    workspacePark();projectTabs=std::move(savedTabs);workspaceRestore(savedActive);app.clipboard=std::move(savedClipboard);sync();requestRender();
}
