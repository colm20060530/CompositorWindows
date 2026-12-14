// ProjectController.swift save/prepareSave/write/finishWriting (MIT).
constexpr UINT_PTR ProjectSaveTimer=121;
static bool projectSaveAwaiting=false;
static bool projectSaveDeferredClose=false;
static bool waitingForProjectSave(){return projectSaveAwaiting;}
static void startProjectWrite(EditorSessionState& s,const fs::path& path,const std::function<void()>& beforeWrite={}){
    if(s.writing)throw std::runtime_error("This project is already being saved.");
    auto work=std::make_shared<ProjectWrite>(s.doc,path,beforeWrite);
    s.writing=std::move(work);externalSaveBegan(s);s.saveError.clear();s.saveAgain=false;
    SetTimer(app.window,ProjectSaveTimer,60,nullptr);title();
}
static void collectProjectWrites(){
    bool changed=false,busy=false;
    for(size_t i=0;i<projectTabs.size();++i){auto& s=workspaceState(i);
        if(s.writing&&s.writing->done()){
            auto work=std::move(s.writing);
            try{work->finish();s.path=work->destination;s.savedRevision=work->revision;s.initialEmpty=false;++projectSaveGeneration;
                s.notice=L"Project saved (previous version retained on overwrite)";externalSaveFinished(s,work->writtenDigest);noteRecentProject(s.path);
            }catch(const std::exception& e){s.saveError=e.what();s.saveAgain=false;externalSaveFinished(s,{});}
            changed=true;
        }
        bool settled=!s.brushBefore&&!s.opacityBefore&&!s.visibilityBefore&&!s.blendTracking&&!s.moveBefore;
        if(!s.writing&&s.saveAgain&&settled&&(i!=workspaceActive||projectSaveAwaiting||workspaceCanSwitch())){
            auto path=s.path;s.saveAgain=false;
            try{startProjectWrite(s,path);}catch(const std::exception& e){s.saveError=e.what();}
            changed=true;
        }
        busy=busy||bool(s.writing)||s.saveAgain;
    }
    if(!busy)KillTimer(app.window,ProjectSaveTimer);
    if(changed)title();
}
static std::wstring projectSaveStatus(){
    if(app.writing)return tr(app.saveAgain?L"Saving project; another save is queued.":L"Saving project in background...");
    if(app.saveAgain)return tr(L"Save queued; waiting for this edit to finish.");
    if(!app.saveError.empty())return std::wstring(tr(L"Project save failed: "))+translatedError(app.saveError);
    size_t other=0;for(size_t i=0;i<projectTabs.size();++i)if(i!=workspaceActive&&(workspaceState(i).writing||workspaceState(i).saveAgain))++other;
    return other?std::wstring(tr(L"Other projects saving: "))+std::to_wstring(other):externalProjectStatus();
}
static bool finishProjectWriting(){
    if(!app.writing&&!app.saveAgain)return true;
    if(projectSaveAwaiting)return false;
    projectSaveAwaiting=true;bool quit=false;int quitCode=0;
    auto restore=[&]{projectSaveAwaiting=false;title();PostMessage(app.window,LayerFooterRefresh,0,0);if(quit)PostQuitMessage(quitCode);if(projectSaveDeferredClose){projectSaveDeferredClose=false;PostMessage(app.window,WM_CLOSE,0,0);}};
    try{
        while(app.writing||app.saveAgain){
            collectProjectWrites();if(!app.writing&&!app.saveAgain)break;
            MSG msg{};while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){
                if(msg.message==WM_QUIT){quit=true;quitCode=int(msg.wParam);continue;}
                bool editor=msg.hwnd==app.window||IsChild(app.window,msg.hwnd);
                if(editor&&(msg.message==WM_CLOSE||(msg.message==WM_SYSCOMMAND&&(msg.wParam&0xfff0)==SC_CLOSE)||(msg.message==WM_COMMAND&&LOWORD(msg.wParam)==Exit))){projectSaveDeferredClose=true;continue;}
                if(editor&&((msg.message>=WM_KEYFIRST&&msg.message<=WM_KEYLAST)||(msg.message>=WM_MOUSEFIRST&&msg.message<=WM_MOUSELAST)||msg.message==WM_COMMAND||msg.message==WM_HSCROLL||msg.message==WM_VSCROLL||msg.message==WM_CONTEXTMENU))continue;
                TranslateMessage(&msg);DispatchMessage(&msg);
            }
            MsgWaitForMultipleObjects(0,nullptr,FALSE,8,QS_ALLINPUT);
        }
        auto failure=app.saveError;restore();if(!failure.empty())throw std::runtime_error(failure);return !quit;
    }catch(...){if(projectSaveAwaiting)restore();throw;}
}
static bool save(bool as,bool wait){
    if(!finishTextEdit())return false;
    // Repeated Save requests wait logically behind the active write, then
    // capture the latest committed state. Coalesce requests for the same path.
    if(!as&&!wait&&app.writing){app.saveAgain=true;title();return true;}
    if(!finishProjectWriting())return false;
    fs::path path=app.path;if(as||path.empty())path=dialog(true);if(path.empty())return false;
    if(fs::exists(path)&&path!=app.path&&MessageBox(app.window,tr(L"Replace this project? A recovery copy of its previous contents will be kept beside it."),tr(L"Save project"),MB_YESNO|MB_ICONQUESTION)!=IDYES)return false;
    if(workspacePathConflict(path))throw std::runtime_error("This project is already open in another tab. Choose a different save location.");
    startProjectWrite(app,path);return !wait||finishProjectWriting();
}
static bool confirmDiscard(){
    if(!finishProjectWriting())return false;
    if(app.doc.revision==app.savedRevision)return true;
    int r=MessageBox(app.window,tr(L"Save changes to this project before continuing?"),tr(L"Unsaved changes"),MB_YESNOCANCEL|MB_ICONQUESTION);
    return r==IDNO||(r==IDYES&&save(false));
}
