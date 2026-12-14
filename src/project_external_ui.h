// IO/ProjectController+ExternalChanges.swift + EditorSession+Projects.reloadProject.
constexpr UINT_PTR ProjectExternalTimer=122;
constexpr UINT ProjectExternalRefresh=WM_APP+24;
static bool externalTestingEnabled=false,externalTickRunning=false,externalPrompt=false,externalDeferredClose=false;
static std::vector<std::shared_ptr<ProjectDiskRead>> externalJobs;
struct ExternalProjectState {
    fs::path path;std::unique_ptr<ProjectWatch> watch;std::optional<ProjectDigest> known;
    std::shared_ptr<ProjectDiskRead> reading;std::optional<ProjectDiskResult> candidate;
    uint64_t epoch=0,event=0,due=0,readStarted=0,reloadCount=0,approvedRevision=0;
    unsigned retry=0;bool pending=false,approved=false;std::string warning;
};
static bool externalProjectBusy(){return externalPrompt;}
static bool externalEnabled(){return !app.smoke||externalTestingEnabled||app.smokeExternalOnly;}
static bool sameExternalPath(const fs::path& a,const fs::path& b){auto left=RecentProjects::normalized(a),right=RecentProjects::normalized(b);return left&&right&&RecentProjects::same(*left,*right);}
static void externalSaveBegan(EditorSessionState& s){
    if(!s.external)return;auto& e=*s.external;++e.epoch;e.pending=true;e.candidate.reset();e.approved=false;
    if(e.reading){e.reading->canceled.store(true);e.reading.reset();}
}
static void watchOpenedProject(EditorSessionState& s,const ProjectDigest& digest){
    if(!externalEnabled()||s.path.empty())return;
    if(!s.external)s.external=std::make_shared<ExternalProjectState>();auto& e=*s.external;
    ++e.epoch;e.known=digest;e.warning.clear();e.pending=true;e.approved=false;e.candidate.reset();e.due=GetTickCount64()+300;e.retry=0;
    if(e.reading){e.reading->canceled.store(true);e.reading.reset();}
    if(!e.watch||!sameExternalPath(e.path,s.path))e.watch=std::make_unique<ProjectWatch>(s.path);
    e.path=s.path;
    SetTimer(app.window,ProjectExternalTimer,100,nullptr);
}
static void externalSaveFinished(EditorSessionState& s,const std::optional<ProjectDigest>& digest){
    if(digest){watchOpenedProject(s,*digest);return;}
    if(s.external){auto& e=*s.external;e.pending=true;e.due=GetTickCount64()+300;++e.epoch;}
}
static std::wstring externalProjectStatus(){
    if(!app.external)return L"";const auto& e=*app.external;
    if(e.watch&&!e.watch->available())return tr(L"Project monitoring is unavailable; close and reopen to refresh.");
    if(!e.warning.empty())return tr(L"Disk changes could not be loaded; current document kept.");
    if(e.candidate)return tr(L"Project changed on disk; waiting for this edit to finish.");
    if(e.reading&&GetTickCount64()-e.readStarted>=300)return tr(L"Checking project changes...");
    return L"";
}
static void resumeExternalProject(){
    if(!externalEnabled())return;
    if(app.external){app.external->due=0;app.external->retry=0;if(!app.external->watch||!app.external->watch->available()){app.external->watch=std::make_unique<ProjectWatch>(app.path);app.external->pending=true;}}
    PostMessage(app.window,ProjectExternalRefresh,0,0);
}
static void applyExternalProject(size_t index,Document next,const ProjectDigest& digest){
    auto& s=workspaceState(index);validate(next);if(index==workspaceActive)s.listTop=int(SendMessage(app.list,LB_GETTOPINDEX,0,0));auto oldActive=s.doc.active>=0?s.doc.layers[s.doc.active].id:std::string{};auto selected=s.selection;
    auto collapsed=s.collapsedGroups;for(auto it=collapsed.begin();it!=collapsed.end();)if(layerIndex(next,*it)<0)it=collapsed.erase(it);else ++it;
    if(layerIndex(next,oldActive)>=0){next.active=layerIndex(next,oldActive);for(auto it=selected.ids.begin();it!=selected.ids.end();)if(layerIndex(next,*it)<0)it=selected.ids.erase(it);else ++it;selected.ids.insert(oldActive);selected.primary=oldActive;selected.anchor=oldActive;}
    else selected={};
    next.revision=app.nextRevision++;s.doc=std::move(next);s.savedRevision=s.doc.revision;s.history.clear();s.selection=std::move(selected);s.collapsedGroups=std::move(collapsed);s.initialEmpty=false;
    s.maskTarget.clear();s.viewsMaskAlone=false;s.effectSelection.reset();s.handleEdit.reset();s.pixelMove.reset();s.display.reset();s.displayedMove.reset();s.displayedTransform.reset();s.snapLines={};s.displayedSnapLines={};
    s.lastBrushEndpoint.reset();s.lastBrushDocument.clear();s.sampleImage.reset();s.levelsSource.reset();s.levelsPreview.reset();s.lastLevels.reset();s.lastCurves.reset();s.lastHue.reset();s.lastTone={};s.saveError.clear();
    auto& e=*s.external;e.known=digest;e.candidate.reset();e.pending=false;e.approved=false;e.retry=0;e.warning.clear();++e.reloadCount;
    s.notice=L"Project reloaded from disk.";
    if(index==workspaceActive){app.bitmap.Reset();app.displaySerial=0;app.renderer->cancelPending();sync();layout();refreshTools();refreshGuideMenus();SendMessage(app.list,LB_SETTOPINDEX,s.listTop,0);requestRender();InvalidateRect(app.canvas,nullptr,FALSE);}
    else title();
}
static std::optional<bool> askExternalRevert(const EditorSessionState& s){
    externalPrompt=true;int answer=1002;auto heading=L"“"+workspaceName(s)+L"” "+tr(L"was changed on disk.");
    TASKDIALOG_BUTTON buttons[]={{1001,tr(L"Revert")},{1002,tr(L"Keep Mine")}};TASKDIALOGCONFIG dialog{sizeof(dialog)};dialog.hwndParent=app.window;dialog.dwFlags=TDF_ALLOW_DIALOG_CANCELLATION|TDF_POSITION_RELATIVE_TO_WINDOW|TDF_SIZE_TO_CONTENT;
    dialog.pszWindowTitle=tr(L"Project changed on disk");dialog.pszMainInstruction=heading.c_str();dialog.pszContent=tr(L"Another app changed this project. Revert loads the disk version and discards unsaved changes. Keep Mine preserves your current edits.");dialog.pszMainIcon=TD_WARNING_ICON;dialog.cButtons=2;dialog.pButtons=buttons;dialog.nDefaultButton=1002;
    dialog.pfCallback=[](HWND w,UINT notification,WPARAM,LPARAM,LONG_PTR)->HRESULT{if(notification==TDN_CREATED)darkFrame(w);return S_OK;};
    HRESULT result=TaskDialogIndirect(&dialog,&answer,nullptr,nullptr);if(app.smoke){std::ofstream diagnostic(app.smokePath.wstring()+L".dialogs.txt",std::ios::app);diagnostic<<"TaskDialog result="<<result<<" answer="<<answer<<"\n";}externalPrompt=false;title();
    if(externalDeferredClose){externalDeferredClose=false;PostMessage(app.window,WM_CLOSE,0,0);}
    if(FAILED(result))return {};return answer==1001;
}
static void tickExternalProjects(){
    if(!externalEnabled()||externalTickRunning||externalPrompt)return;
    struct TickScope{TickScope(){externalTickRunning=true;}~TickScope(){externalTickRunning=false;}} scope;
    auto now=GetTickCount64();bool any=false;
    // Notifications are coalesced before any fingerprinting or WIC work.
    for(size_t i=0;i<projectTabs.size();++i){auto& s=workspaceState(i);if(!s.external)continue;auto& e=*s.external;any=true;
        // Both strings were captured from the same session path. Do not call
        // weakly_canonical here: idle timer ticks must not probe the disk.
        if(CompareStringOrdinal(e.path.c_str(),-1,s.path.c_str(),-1,TRUE)!=CSTR_EQUAL){s.external.reset();continue;}
        if(e.watch&&e.watch->takeEvent()){++e.event;e.pending=true;e.due=now+300;e.candidate.reset();}
    }
    for(size_t i=0;i<projectTabs.size();++i){auto& s=workspaceState(i);if(!s.external)continue;auto& e=*s.external;
        if(e.reading&&e.reading->done()){
            auto work=std::move(e.reading);
            if(work->epoch!=e.epoch||work->event!=e.event||!sameExternalPath(work->path,s.path)){e.pending=true;e.due=now+300;continue;}
            try{auto result=work->finish();e.warning.clear();if(result.document)e.candidate=std::move(result);else {e.pending=false;e.retry=0;}}
            catch(const std::exception& error){e.warning=error.what();e.pending=false;e.approved=false;}title();
        }
        if(s.writing||s.saveAgain||waitingForProjectSave())continue;
        bool settled=!s.typeDraft&&!s.brushBefore&&!s.opacityBefore&&!s.visibilityBefore&&!s.blendTracking&&!s.moveBefore&&!s.handleEdit&&!s.pixelMove;
        bool allowed=!workspaceManaging&&settled&&(i!=workspaceActive||workspaceCanSwitch())&&IsWindowEnabled(app.window);
        if(e.candidate&&now>=e.due){
            if(!allowed){e.due=now+(250ull<<std::min(e.retry++,7u));continue;}
            bool dirty=s.doc.revision!=s.savedRevision;
            bool approved=e.approved&&e.approvedRevision==s.doc.revision;
            if(dirty&&!approved){
                DWORD foregroundProcess=0;GetWindowThreadProcessId(GetForegroundWindow(),&foregroundProcess);
                if(i!=workspaceActive||IsIconic(app.window)||foregroundProcess!=GetCurrentProcessId())continue;
                auto digest=e.candidate->digest;
                auto decision=askExternalRevert(s);if(!decision){e.warning="Could not show project conflict dialog.";e.due=now+3000;continue;}
                if(*decision){e.approved=true;e.approvedRevision=s.doc.revision;e.pending=true;e.candidate.reset();e.due=0;}
                else {e.known=digest;e.candidate.reset();e.pending=false;e.approved=false;s.notice=L"Current edits kept; disk version left unchanged.";title();}
                continue;
            }
            auto result=std::move(*e.candidate);applyExternalProject(i,std::move(*result.document),result.digest);continue;
        }
        if(e.pending&&!e.reading&&!e.candidate&&now>=e.due){
            if(std::any_of(externalJobs.begin(),externalJobs.end(),[](const auto& job){return !job->done();}))continue;
            e.readStarted=now;e.reading=std::make_shared<ProjectDiskRead>(s.path,e.approved?std::nullopt:e.known,e.epoch,e.event);externalJobs.push_back(e.reading);
        }
    }
    externalJobs.erase(std::remove_if(externalJobs.begin(),externalJobs.end(),[](const auto& job){return job->done();}),externalJobs.end());
    if(!any&&externalJobs.empty())KillTimer(app.window,ProjectExternalTimer);
}
static void stopExternalProjects(){
    KillTimer(app.window,ProjectExternalTimer);for(auto& job:externalJobs)job->canceled.store(true);
    for(size_t i=0;i<projectTabs.size();++i)workspaceState(i).external.reset();externalJobs.clear();
}
