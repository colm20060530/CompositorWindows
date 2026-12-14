// Basic mode of upstream SubjectRemoval.swift. U2NetP is the Windows-only
// detection replacement; Advanced refinement and instance picking are separate.
#include "subject_cache.h"
static comp::SubjectMaskCache subjectMaskCache;
static fs::path subjectComponentPath(){wchar_t path[32768]{};DWORD n=GetModuleFileNameW(nullptr,path,32768);if(!n||n>=32768)throw std::runtime_error("Cannot locate the program folder.");return fs::path(path).parent_path()/L".compositor-cache"/L"subject-0.94.1";}
static void selectSubjectCommand(){
    if(app.handleEdit||app.doc.layers.empty())return;
    auto before=app.doc;
    auto result=runQuietSelectionTask([before](const std::atomic<bool>* cancel){
        imageOperationCancelled(cancel);auto shown=composite(before);imageOperationCancelled(cancel);
        prepareEmbeddedSubject(subjectComponentPath());auto mask=detectSubject(shown,subjectComponentPath(),cancel);return subjectSelection(*mask,shown,cancel);
    });
    if(result&&*result){commitPixelSelection(*result);app.notice=L"Subject selected";title();SetFocus(app.canvas);}
}
// MIT FilterSheet / automatic filters: one full-resolution immutable result is
// shared by preview and confirmation. Reuse the editor's view-only panel host.
struct SubjectSheet:LevelsSheet {bool canceling=false,changed=false;SubjectRefineSettings refine;std::shared_ptr<GrayImage> baseMask;std::future<std::shared_ptr<GrayImage>> maskWork;std::shared_ptr<std::atomic<bool>> renderCancel;uint64_t wanted=0,runningGeneration=0,changedAt=0,fastFrames=0;bool pending=false,runningFast=false,needsFull=false;};
struct SubjectSliderDrag {HWND window=nullptr;int original=0,offset=0;};
static SubjectSliderDrag subjectSliderDrag;
static void subjectSliderUpdate(HWND w,int x){auto g=brushSliderGeometry(w);double fraction=std::clamp((x-subjectSliderDrag.offset-g.left)/double(g.right-g.left),0.,1.);int value=int(std::lround(g.low+(g.high-g.low)*fraction));if(int(SendMessage(w,TBM_GETPOS,0,0))!=value){SendMessage(w,TBM_SETPOS,FALSE,value);InvalidateRect(w,nullptr,FALSE);UpdateWindow(w);SendMessage(GetParent(w),WM_HSCROLL,MAKEWPARAM(TB_THUMBTRACK,value),LPARAM(w));}}
static void paintSubjectSlider(HWND w,HDC dc){auto g=brushSliderGeometry(w);HDC buffer=CreateCompatibleDC(dc);HBITMAP bitmap=buffer?CreateCompatibleBitmap(dc,g.client.right,g.client.bottom):nullptr;HGDIOBJ old=bitmap?SelectObject(buffer,bitmap):nullptr;HDC target=bitmap?buffer:dc;FillRect(target,&g.client,app.panelBrush);RECT channel{g.left,g.client.bottom/2-1,g.right+1,g.client.bottom/2+1};SetDCBrushColor(target,RGB(87,87,87));FillRect(target,&channel,HBRUSH(GetStockObject(DC_BRUSH)));SetDCBrushColor(target,IsWindowEnabled(w)?RGB(80,160,230):RGB(115,115,115));FillRect(target,&g.thumb,HBRUSH(GetStockObject(DC_BRUSH)));if(bitmap){BitBlt(dc,0,0,g.client.right,g.client.bottom,buffer,0,0,SRCCOPY);SelectObject(buffer,old);DeleteObject(bitmap);}if(buffer)DeleteDC(buffer);}
static LRESULT CALLBACK SubjectSliderProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_PAINT){PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);paintSubjectSlider(w,dc);EndPaint(w,&ps);return 0;}
    if(m==WM_PRINTCLIENT){paintSubjectSlider(w,HDC(wp));return 0;}
    if(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK){SetFocus(w);auto g=brushSliderGeometry(w);POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};bool hit=PtInRect(&g.thumb,p)!=FALSE;subjectSliderDrag={w,int(SendMessage(w,TBM_GETPOS,0,0)),hit?int(p.x-g.center):0};SetCapture(w);if(!hit)subjectSliderUpdate(w,p.x);return 0;}
    if(subjectSliderDrag.window==w){if(m==WM_MOUSEMOVE&&GetCapture()==w){subjectSliderUpdate(w,GET_X_LPARAM(lp));return 0;}if(m==WM_LBUTTONUP){subjectSliderUpdate(w,GET_X_LPARAM(lp));subjectSliderDrag={};if(GetCapture()==w)ReleaseCapture();SendMessage(GetParent(w),WM_HSCROLL,TB_ENDTRACK,LPARAM(w));return 0;}if(m==WM_KEYDOWN&&wp==VK_ESCAPE){int original=subjectSliderDrag.original;subjectSliderDrag={};SendMessage(w,TBM_SETPOS,FALSE,original);InvalidateRect(w,nullptr,FALSE);UpdateWindow(w);SendMessage(GetParent(w),WM_HSCROLL,MAKEWPARAM(TB_THUMBTRACK,original),LPARAM(w));if(GetCapture()==w)ReleaseCapture();return 0;}if(m==WM_CANCELMODE||m==WM_CAPTURECHANGED||m==WM_NCDESTROY)subjectSliderDrag={};}
    if(m==WM_NCDESTROY)RemoveWindowSubclass(w,SubjectSliderProc,1);return DefSubclassProc(w,m,wp,lp);
}
static void subjectBackgroundStatus(SubjectSheet& f){
    levelsText(f,50,std::wstring(f.refine.advanced?L"  ":L"✓ ")+tr(L"Basic"));levelsText(f,51,std::wstring(f.refine.advanced?L"✓ ":L"  ")+tr(L"Advanced"));
    levelsText(f,16,std::wstring(f.preview?L"✓ ":L"□ ")+tr(L"Preview"));
    auto status=f.canceling?tr(L"Canceling subject recognition..."):!f.failure.empty()?f.failure.c_str():!f.ready?tr(f.baseMask?L"Updating background preview...":L"Recognizing the foreground locally..."):f.changed?tr(L"Full-resolution preview ready. OK applies this result."):tr(L"No foreground subject was detected. Try a more distinct subject.");
    levelsText(f,19,status);levelsEnable(f,IDOK,f.ready&&f.failure.empty()&&!f.canceling);levelsEnable(f,16,!f.canceling);levelsEnable(f,IDCANCEL,!f.canceling);
}
static void subjectBackgroundPreview(SubjectSheet& f){
    if(f.preview&&f.changed&&f.result&&!f.canceling){const auto& layer=f.result->layers[f.result->active];app.levelsSource=layer;app.levelsPreview=layer.image;app.levelsLayer=layer.id;requestRender();}
    else clearLevelsPreview();
}
static void subjectBackgroundTick(SubjectSheet& f){
    try{
        if(levelsReady(f.maskWork)){f.baseMask=f.maskWork.get();f.pending=true;}
        if(levelsReady(f.commitWork)){auto result=f.commitWork.get();if(!f.canceling&&(f.runningGeneration==f.wanted||f.runningFast)){f.result=std::move(result);f.changed=f.result.has_value();f.ready=!f.runningFast&&f.runningGeneration==f.wanted;subjectBackgroundPreview(f);if(f.runningFast){++f.fastFrames;f.needsFull=true;}}}
        if(app.doc.id!=f.original.id||app.doc.revision!=f.original.revision)throw std::runtime_error("Document changed during image operation.");
        if(f.canceling){if(!f.maskWork.valid()&&!f.commitWork.valid())f.done=true;}
        else if(f.baseMask&&!f.commitWork.valid()&&(f.pending||(f.needsFull&&GetTickCount64()-f.changedAt>=140))){bool fast=f.pending&&f.refine.advanced&&std::max(f.baseMask->width,f.baseMask->height)>768;f.pending=false;f.needsFull=false;f.runningFast=fast;f.runningGeneration=f.wanted;auto original=f.original;auto mask=f.baseMask;auto settings=f.refine;f.renderCancel=std::make_shared<std::atomic<bool>>(false);auto cancel=f.renderCancel;f.commitWork=std::async(std::launch::async,[original,mask,settings,cancel,fast]{auto refined=fast?refineSubjectPreview(*mask,*original.layers[original.active].image,settings,cancel.get()):refineSubjectMask(*mask,*original.layers[original.active].image,settings,cancel.get());return std::optional<Document>(withSubjectMask(original,*refined,cancel.get()));});}
    }catch(const std::exception& e){if(!f.canceling&&!(f.renderCancel&&f.renderCancel->load())){f.failure=tr(wide(e.what()).c_str());f.result.reset();f.changed=false;f.ready=false;}if(f.canceling&&!f.maskWork.valid()&&!f.commitWork.valid())f.done=true;}
    subjectBackgroundStatus(f);
}
static LRESULT CALLBACK SubjectBackgroundProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto f=reinterpret_cast<SubjectSheet*>(GetWindowLongPtr(w,GWLP_USERDATA));if(m==WM_NCCREATE){f=static_cast<SubjectSheet*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);f->window=w;SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(f));}if(!f)return DefWindowProc(w,m,wp,lp);
    try{switch(m){
    case WM_CREATE:{darkFrame(w);auto add=[&](const wchar_t* cls,const wchar_t* caption,int id,int x,int y,int width,int height,DWORD style){auto h=CreateWindowEx(0,cls,tr(caption),WS_CHILD|WS_VISIBLE|style,app.u(x),app.u(y),app.u(width),app.u(height),w,HMENU(INT_PTR(id)),app.instance,nullptr);if(!h)throw std::runtime_error("Cannot create Windows control.");SendMessage(h,WM_SETFONT,WPARAM(app.font),TRUE);SetWindowTheme(h,L"",L"");return h;};
        add(L"STATIC",L"Remove the background with an editable layer mask. Original pixels are preserved.",30,22,22,396,54,SS_OWNERDRAW);
        add(L"BUTTON",L"Basic",50,22,80,190,32,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"Advanced",51,228,80,190,32,BS_OWNERDRAW|WS_TABSTOP);
        int initial[]={12,25,10};int maxima[]={40,100,20};const wchar_t* labels[]={L"Refine (px)",L"Contrast (%)",L"Shift Edge (px)"};
        for(int i=0;i<3;++i){int y=126+i*58;add(L"STATIC",labels[i],60+i,22,y,120,24,SS_OWNERDRAW);auto slider=add(TRACKBAR_CLASS,L"",70+i,145,y-4,210,32,TBS_NOTICKS|WS_TABSTOP);SendMessage(slider,TBM_SETRANGE,TRUE,MAKELPARAM(0,maxima[i]));SendMessage(slider,TBM_SETPOS,TRUE,initial[i]);SetWindowSubclass(slider,SubjectSliderProc,1,0);add(L"STATIC",i==0?L"12":i==1?L"25":L"0",80+i,370,y,48,24,SS_OWNERDRAW);EnableWindow(slider,FALSE);}
        add(L"STATIC",L"",19,22,306,396,48,SS_OWNERDRAW);
        add(L"BUTTON",L"Preview",16,22,364,150,34,BS_OWNERDRAW|WS_TABSTOP);
        add(L"BUTTON",L"Cancel",IDCANCEL,22,420,110,36,BS_OWNERDRAW|WS_TABSTOP);add(L"BUTTON",L"OK",IDOK,308,420,110,36,BS_OWNERDRAW|WS_TABSTOP);dialogButtonRow(w,app.dpi,22,364,396,34,{16});dialogButtonFooter(w,app.dpi,418,420,36,110);subjectBackgroundStatus(*f);return 0;}
    case WM_TIMER:if(wp==1)subjectBackgroundTick(*f);return 0;
    case WM_COMMAND:{int id=LOWORD(wp);if((id==50||id==51)&&!f->canceling&&f->refine.advanced!=(id==51)){f->refine.advanced=id==51;for(int i=0;i<3;++i)EnableWindow(GetDlgItem(w,70+i),f->refine.advanced);++f->wanted;f->changedAt=GetTickCount64();f->pending=true;f->needsFull=false;f->ready=false;if(f->renderCancel&&!f->runningFast)f->renderCancel->store(true);subjectBackgroundTick(*f);}else if(id==16&&!f->canceling){f->preview=!f->preview;subjectBackgroundPreview(*f);subjectBackgroundStatus(*f);}else if(id==IDOK&&f->ready&&f->failure.empty()&&!f->canceling){f->accepted=true;f->done=true;}else if(id==IDCANCEL){f->canceling=true;f->cancel->store(true);if(f->renderCancel)f->renderCancel->store(true);f->done=!f->maskWork.valid()&&!f->commitWork.valid();clearLevelsPreview();subjectBackgroundStatus(*f);}return 0;}
    case WM_HSCROLL:{auto control=HWND(lp);for(int i=0;i<3;++i)if(control==GetDlgItem(w,70+i)&&!f->canceling){int v=int(SendMessage(control,TBM_GETPOS,0,0));if((i==0&&v==f->refine.refine)||(i==1&&v==f->refine.contrast)||(i==2&&v-10==f->refine.shift))break;if(i==0)f->refine.refine=v;else if(i==1)f->refine.contrast=v;else f->refine.shift=v-10;SetDlgItemText(w,80+i,std::to_wstring(i==2?v-10:v).c_str());++f->wanted;f->changedAt=GetTickCount64();f->pending=true;f->needsFull=false;f->ready=false;if(f->renderCancel&&!f->runningFast)f->renderCancel->store(true);subjectBackgroundTick(*f);break;}return 0;}
    case WM_CLOSE:SendMessage(w,WM_COMMAND,IDCANCEL,0);return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps;auto dc=BeginPaint(w,&ps);RECT r{};GetClientRect(w,&r);FillRect(dc,&r,app.panelBrush);EndPaint(w,&ps);return 0;}
    case WM_PRINTCLIENT:{RECT r{};GetClientRect(w,&r);FillRect(HDC(wp),&r,app.panelBrush);return 0;}
    case WM_DRAWITEM:drawLevelsItem(*reinterpret_cast<DRAWITEMSTRUCT*>(lp));return TRUE;
    case WM_CTLCOLORSTATIC:case WM_CTLCOLORBTN:SetBkColor(HDC(wp),RGB(40,40,40));SetTextColor(HDC(wp),RGB(225,225,225));return LRESULT(app.panelBrush);
    }}catch(const std::exception& e){f->failure=tr(wide(e.what()).c_str());if(m==WM_CREATE)return -1;subjectBackgroundStatus(*f);}return DefWindowProc(w,m,wp,lp);
}
static bool showSubjectSheet(const std::function<void(SubjectSheet&)>& inspect={}){
    if(app.levelsWindow||!(!multipleLayers()&&!maskSelected()&&canRemoveSubjectBackground(app.doc)))return false;SubjectSheet f;
    auto close=[&]{f.cancel->store(true);if(f.renderCancel)f.renderCancel->store(true);if(f.maskWork.valid())f.maskWork.wait();if(f.commitWork.valid())f.commitWork.wait();SendMessage(app.canvas,WM_CANCELMODE,0,0);RemoveWindowSubclass(app.canvas,LevelsCanvasProc,83);app.levelsWindow=nullptr;clearLevelsPreview();app.levelsSource.reset();app.levelsLayer.clear();for(auto c:f.enabledControls)if(IsWindow(c.first))EnableWindow(c.first,c.second);for(auto state:f.menus)EnableMenuItem(state.menu,state.position,MF_BYPOSITION|state.flags);DrawMenuBar(app.window);if(f.window){KillTimer(f.window,1);DestroyWindow(f.window);}SetActiveWindow(app.window);SetFocus(app.canvas);};
    try{
        WNDCLASS wc{};wc.lpfnWndProc=SubjectBackgroundProc;wc.hInstance=app.instance;wc.lpszClassName=L"CompositorSubjectBackground";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=app.panelBrush;wc.hIcon=HICON(GetClassLongPtr(app.window,GCLP_HICON));RegisterClass(&wc);
        RECT parent{},r{0,0,app.u(440),app.u(478)};GetWindowRect(app.window,&parent);AdjustWindowRectEx(&r,WS_CAPTION|WS_SYSMENU,FALSE,WS_EX_DLGMODALFRAME);int width=r.right-r.left,height=r.bottom-r.top;
        f.window=CreateWindowEx(WS_EX_DLGMODALFRAME,wc.lpszClassName,tr(L"Remove Background"),WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,std::max(parent.left,parent.right-width-app.u(24)),std::max(0L,(parent.top+parent.bottom-height)/2),width,height,app.window,nullptr,app.instance,&f);if(!f.window)throw std::runtime_error("Cannot open dialog.");
        app.levelsWindow=f.window;app.levelsLayer=f.original.layers[f.original.active].id;SetWindowSubclass(app.canvas,LevelsCanvasProc,83,DWORD_PTR(static_cast<LevelsSheet*>(&f)));app.brushHover=false;refreshBrushPointer();
        for(auto control:app.children){int id=GetDlgCtrlID(control);if(control!=app.canvas&&id!=Fit&&id!=Actual&&id!=ZoomIn&&id!=ZoomOut&&id!=Status){f.enabledControls.emplace_back(control,IsWindowEnabled(control)!=0);EnableWindow(control,FALSE);}}
        auto menu=editorMenu();for(int i=0;i<GetMenuItemCount(menu);++i){auto sub=GetSubMenu(menu,i);for(int j=0;j<GetMenuItemCount(sub);++j){UINT id=GetMenuItemID(sub,j);if(!id||id==UINT(-1)||id==Fit||id==Actual||id==ZoomIn||id==ZoomOut)continue;f.menus.push_back({sub,j,GetMenuState(sub,j,MF_BYPOSITION)&(MF_DISABLED|MF_GRAYED)});EnableMenuItem(sub,j,MF_BYPOSITION|MF_GRAYED);}}DrawMenuBar(app.window);
        auto original=f.original;auto cancel=f.cancel;f.maskWork=std::async(std::launch::async,[original,cancel]{auto image=original.layers[original.active].image;return subjectMaskCache.get(image,cancel.get(),[&]{prepareEmbeddedSubject(subjectComponentPath());return detectSubject(*image,subjectComponentPath(),cancel.get());});});if(!SetTimer(f.window,1,16,nullptr))throw std::runtime_error("Cannot start subject preview timer.");ShowWindow(f.window,SW_SHOW);SetFocus(GetDlgItem(f.window,IDCANCEL));if(inspect)inspect(f);
        MSG message{};while(!f.done){int n=GetMessage(&message,nullptr,0,0);if(n<=0){if(!n)PostQuitMessage(int(message.wParam));f.cancel->store(true);break;}if(!levelsMessage(f,message)){TranslateMessage(&message);DispatchMessage(&message);}}
    }catch(...){close();throw;}close();if(f.accepted&&f.result){if(app.doc.id!=f.original.id||app.doc.revision!=f.original.revision)throw std::runtime_error("Document changed during image operation.");app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();app.maskTarget=f.result->layers[f.result->active].id;app.viewsMaskAlone=false;commit(std::move(*f.result),app.selection);}return f.accepted;
}
