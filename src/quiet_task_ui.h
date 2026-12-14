// Common status-only worker for image/selection preparation. No transient UI.
struct QuietTask {std::atomic<bool> cancel{false};bool close=false;};
static QuietTask* activeQuietTask=nullptr;
template<class Result> static std::optional<Result> runQuietTask(const std::function<Result(const std::atomic<bool>*)>& compute,const std::function<void(QuietTask&)>& started={}){
    if(activeQuietTask)return {};QuietTask state;const auto before=app.doc;const auto notice=app.notice;const bool busy=app.pixelMoveBusy;
    bool quit=false,notified=false,cancelNotified=false;int quitCode=0;auto began=GetTickCount64();activeQuietTask=&state;app.pixelMoveBusy=true;
    auto restore=[&]{activeQuietTask=nullptr;app.pixelMoveBusy=busy;if(notified||cancelNotified){app.notice=notice;title();}if(!quit&&!state.close)PostMessage(app.window,LayerFooterRefresh,0,0);};
    auto deferred=[&]{if(quit)PostQuitMessage(quitCode);if(state.close)PostMessage(app.window,WM_CLOSE,0,0);};
    try{
        auto work=std::async(std::launch::async,[&]{return compute(&state.cancel);});
        try{if(started)started(state);}catch(...){state.cancel.store(true);work.wait();throw;}
        for(;;){
            MSG msg;while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){
                if(msg.message==WM_QUIT){quit=true;quitCode=int(msg.wParam);state.cancel.store(true);continue;}
                if(msg.hwnd==app.window&&(msg.message==WM_CLOSE||(msg.message==WM_SYSCOMMAND&&(msg.wParam&0xfff0)==SC_CLOSE))){state.close=true;state.cancel.store(true);continue;}
                const bool editor=msg.hwnd==app.window||IsChild(app.window,msg.hwnd);
                if(editor&&msg.message==WM_COMMAND&&LOWORD(msg.wParam)==Exit){state.close=true;state.cancel.store(true);continue;}
                if(editor&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)&&msg.wParam==VK_ESCAPE){state.cancel.store(true);continue;}
                // Consume editing input while the worker owns a snapshot, but
                // keep rendering, timers, window layout and close requests live.
                if(editor&&((msg.message>=WM_KEYFIRST&&msg.message<=WM_KEYLAST)||(msg.message>=WM_MOUSEFIRST&&msg.message<=WM_MOUSELAST)||msg.message==WM_COMMAND||msg.message==WM_HSCROLL||msg.message==WM_VSCROLL||msg.message==WM_CONTEXTMENU))continue;
                TranslateMessage(&msg);DispatchMessage(&msg);
            }
            if(work.wait_for(std::chrono::milliseconds(0))==std::future_status::ready)break;
            if(state.cancel.load()){if(!cancelNotified){app.notice=L"Canceling...";title();cancelNotified=true;}}
            else if(!notified&&GetTickCount64()-began>=300){app.notice=L"Processing image. Press Esc to cancel.";title();notified=true;}
            MsgWaitForMultipleObjects(0,nullptr,FALSE,8,QS_ALLINPUT);
        }
        std::optional<Result> result;try{result=work.get();}catch(...){if(!state.cancel.load())throw;}
        restore();deferred();if(state.cancel.load())return {};
        if(app.doc.id!=before.id||app.doc.revision!=before.revision)throw std::runtime_error("Document changed during image operation.");return result;
    }catch(...){restore();deferred();throw;}
}
