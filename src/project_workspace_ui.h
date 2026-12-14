// Source: Document/ProjectWorkspace.swift, UI/ProjectTabs.swift (MIT).
#include "project_workspace_ops.h"
struct ProjectToolState {
    BrushToolTip normal,clone{40,0,1,0},smear{40,0,1,0};
    CloneSettings cloneOptions;CloneSource source;WandSettings wandOptions;
    HealingMode healing=HealingMode::ContentAware;SmearMode smearType=SmearMode::Liquify;double blur=5;
    MarqueeUI marqueeState;CropUI cropState;
    void capture(){
        normal=normalTip;clone=cloneTip;smear=smearTip;cloneOptions=cloneSettings;source=cloneSource;
        wandOptions=wand;healing=healingMode;smearType=smearMode;blur=blurBrushRadius;
        marqueeState=std::move(marquee);cropState=std::move(crop);
    }
    void restore(){
        normalTip=normal;cloneTip=clone;smearTip=smear;cloneSettings=cloneOptions;cloneSource=source;
        wand=wandOptions;healingMode=healing;smearMode=smearType;blurBrushRadius=blur;
        marquee=std::move(marqueeState);crop=std::move(cropState);
        marquee.labelsLanguage.reset();marquee.labelsTool=0;crop.labelsLanguage.reset();
        clonePrepared.reset();cloneHover.source.reset();cloneHover.selection.reset();cloneHover.key.clear();cloneHover.bitmap.Reset();cloneHover.target.Reset();cloneHover.uploaded=false;previousCloneMarker.reset();
    }
};
struct ProjectTab {std::unique_ptr<EditorSessionState> parked;ProjectToolState tools;};
static std::vector<ProjectTab> projectTabs;
static size_t workspaceActive=0;
static bool workspaceManaging=false;
struct ProjectTabHit {size_t index;RECT bounds,close;};
struct ProjectTabsGesture {
    int pressed=-1;
    bool close=false;
    POINT start{};
    RECT client{};
    std::string session;
    std::vector<std::string> order;
    std::vector<ProjectTabHit> neighbors;
    RECT dragged{};
    size_t originalSlot=0,slot=0;
    LONG left=0,minLeft=0,maxLeft=0;
    bool dragging() const {return !order.empty();}
};
static ProjectTabsGesture projectTabsGesture;
static std::vector<ProjectTabHit> projectTabHits;
static std::vector<size_t> projectHidden;
static RECT projectOverflow{};
static EditorSessionState& workspaceState(size_t i){return i==workspaceActive?static_cast<EditorSessionState&>(app):*projectTabs.at(i).parked;}
static void workspaceInitialize(){if(projectTabs.empty())projectTabs.emplace_back();}
// Allocate the lowest free label; never rename an existing open document.
static unsigned workspaceFreeUntitled(std::optional<size_t> except={}){
    std::set<unsigned> used;for(size_t i=0;i<projectTabs.size();++i){if(except&&*except==i)continue;const auto& s=workspaceState(i);if(s.path.empty()&&s.untitled)used.insert(s.untitled);}
    unsigned n=1;while(used.count(n))++n;return n;
}
static bool workspaceCanSwitch(){
    return !workspaceManaging&&layerFooterEditable()&&!app.dragging&&!app.panning&&!app.brushFinishing&&!app.brushTipDrag&&!app.guideEdit&&
        !app.samplingColor&&!marquee.drag&&!marquee.lassoDraft&&!clipboardBusy&&!floatingPickerActive()&&!inspector.dragging&&!inspector.composing;
}
static std::wstring workspaceName(const EditorSessionState& s){
    return s.path.empty()?std::wstring(tr(L"Untitled"))+(s.untitled>1?L" "+std::to_wstring(s.untitled):L""):s.path.filename().wstring();
}
static bool workspaceIdle(size_t index){
    if(index>=projectTabs.size())return false;
    const auto& s=workspaceState(index);
    return projectTabs.size()==1&&s.initialEmpty&&!s.writing&&!s.saveAgain&&s.path.empty()&&s.doc.layers.empty()&&s.doc.revision==s.savedRevision;
}
static bool workspaceCanClose(size_t index){return index<projectTabs.size()&&!workspaceIdle(index)&&workspaceCanSwitch();}
static void refreshProjectTabs(){if(ctl(1000))InvalidateRect(ctl(1000),nullptr,FALSE);if(editorMenu())EnableMenuItem(editorMenu(),CloseProject,MF_BYCOMMAND|(workspaceCanClose(workspaceActive)?MF_ENABLED:MF_GRAYED));}
static int workspacePathIndex(const fs::path& path){
    auto canonical=RecentProjects::normalized(path);if(!canonical)return -1;
    for(size_t i=0;i<projectTabs.size();++i){const auto& s=workspaceState(i);for(const auto& p:{s.path,s.writing?s.writing->destination:fs::path()}){if(p.empty())continue;auto other=RecentProjects::normalized(p);if(other&&RecentProjects::same(*canonical,*other))return int(i);}}return -1;
}
static bool workspacePathConflict(const fs::path& path){int index=workspacePathIndex(path);return index>=0&&size_t(index)!=workspaceActive;}
static void workspacePark(){
    app.listTop=int(SendMessage(app.list,LB_GETTOPINDEX,0,0));
    // Discard a cached canvas whose newest edit is still awaiting the worker.
    if(app.displaySerial!=app.renderSerial)app.display.reset();
    app.brushHover=false;app.previousBrushCircle.reset();app.snapLines={};app.displayedSnapLines={};
    projectTabs[workspaceActive].tools.capture();
    projectTabs[workspaceActive].parked=std::make_unique<EditorSessionState>(std::move(static_cast<EditorSessionState&>(app)));
}
static void workspaceRestore(size_t index){
    workspaceActive=index;static_cast<EditorSessionState&>(app)=std::move(*projectTabs[index].parked);projectTabs[index].parked.reset();
    projectTabs[index].tools.restore();
    // A globally increasing floor rejects *all* in-flight jobs from the old
    // session, including equal-size documents and copies sharing Document.id.
    app.renderFloor=++app.renderSerial;app.displaySerial=0;app.bitmap.Reset();app.renderer->cancelPending();
    app.displayedMove.reset();app.displayedTransform.reset();app.displayedTransformToken=0;
    navigation.space=false;navigation.gesture=NavigationUI::None;navigation.displayedText.clear();
    app.updating=true;set(BrushSize,std::to_wstring(app.brushDiameter));set(BrushHardness,number(app.brushHardness*100));set(BrushOpacity,number(app.brushOpacity*100));set(BrushSmoothing,number(app.brushSmoothing));app.updating=false;
    sync();layout();if(app.autoFit)fit();SendMessage(app.list,LB_SETTOPINDEX,app.listTop,0);refreshTools();refreshGuideMenus();requestRender();
    SetFocus(app.canvas);InvalidateRect(app.canvas,nullptr,FALSE);
}
static void resumeExternalProject();
static bool workspaceSelect(size_t index){
    if(!finishTextEdit())return false;
    workspaceInitialize();if(index>=projectTabs.size())return false;if(index==workspaceActive)return true;
    if(!workspaceCanSwitch())return false;
    cancelBlend();finishVisibility();finishOpacity();
    workspacePark();workspaceRestore(index);resumeExternalProject();return true;
}
static void workspaceInstall(Document document,const fs::path& path,bool saved,bool reuseEmpty){
    if(!finishTextEdit())return;
    workspaceInitialize();if(!workspaceCanSwitch())return;
    validate(document);
    bool reuse=reuseEmpty&&projectTabs.size()==1&&app.initialEmpty&&!app.writing&&!app.saveAgain&&app.doc.layers.empty()&&app.doc.revision==app.savedRevision&&app.path.empty();
    auto fresh=std::make_unique<EditorSessionState>();fresh->doc=std::move(document);fresh->path=path;fresh->initialEmpty=false;
    fresh->untitled=path.empty()?workspaceFreeUntitled(reuse?std::optional<size_t>(workspaceActive):std::nullopt):1;fresh->doc.revision=saved?0:app.nextRevision++;fresh->notice=L"Opened";
    ProjectTab tab;tab.parked=std::move(fresh);
    if(reuse){projectTabs[0]=std::move(tab);workspaceRestore(0);}
    else {projectTabs.reserve(projectTabs.size()+1);workspacePark();projectTabs.push_back(std::move(tab));workspaceRestore(projectTabs.size()-1);}
}
static bool workspaceClose(size_t index){
    if(!finishTextEdit())return false;
    if(!workspaceCanClose(index))return false;
    size_t previous=workspaceActive;
    if(!workspaceSelect(index))return false;
    bool discard=false;try{workspaceManaging=true;discard=confirmDiscard();workspaceManaging=false;}catch(...){workspaceManaging=false;workspaceSelect(previous);throw;}
    if(!discard){workspaceSelect(previous);return false;}
    if(projectTabs.size()==1){
        ProjectTab fresh;fresh.parked=std::make_unique<EditorSessionState>();fresh.parked->doc.id=newID();
        projectTabs[0]=std::move(fresh);workspaceRestore(0);
    }else{
        projectTabs.erase(projectTabs.begin()+index);
        size_t destination=previous==index?std::min(index,projectTabs.size()-1):(previous>index?previous-1:previous);
        workspaceRestore(destination);
    }return true;
}
static bool workspaceConfirmQuit(){
    if(!workspaceCanSwitch())return false;
    const auto first=workspaceActive;std::vector<size_t> order{first};
    for(size_t i=0;i<projectTabs.size();++i)if(i!=first)order.push_back(i);
    // No tab is removed until every decision succeeds. A cancellation or failed
    // save leaves every editor and undo stack accessible.
    for(auto i:order){if(!workspaceSelect(i))return false;bool ok=false;try{workspaceManaging=true;ok=confirmDiscard();workspaceManaging=false;}catch(...){workspaceManaging=false;throw;}if(!ok)return false;}
    return true;
}
static bool workspaceHasCopiedLayers(){
    if(!app.clipboard)return false;auto sequence=app.clipboard->sequence();if(!sequence)return false;
    for(size_t i=0;i<projectTabs.size();++i){const auto& s=workspaceState(i);if(s.copied.sequence==sequence)for(const auto& id:s.copied.roots)if(layerIndex(s.doc,id)>=0)return true;}return false;
}
struct PreparedProjectCopy {Document document;LayerSelection selection;};
static std::optional<PreparedProjectCopy> prepareProjectCopy(Document target,Document source,std::set<std::string> ids){
    return runQuietTask<PreparedProjectCopy>([target=std::move(target),source=std::move(source),ids=std::move(ids)](const std::atomic<bool>* cancel)mutable{
        auto selected=copyProjectLayers(target,source,ids,{},cancel);return PreparedProjectCopy{std::move(target),std::move(selected)};
    });
}
static bool pasteWorkspaceLayers(){
    if(!workspaceCanSwitch()||!app.clipboard)return false;
    for(size_t i=0;i<projectTabs.size();++i){
        const auto& source=workspaceState(i);if(!source.copied.sequence||source.copied.sequence!=app.clipboard->sequence())continue;
        std::set<std::string> ids;for(const auto& id:source.copied.roots)if(layerIndex(source.doc,id)>=0)ids.insert(id);if(ids.empty())continue;
        if(i==workspaceActive)return false; // Existing duplicate-on-same-tab path.
        Document next=app.doc;if(app.initialEmpty){next.width=source.doc.width;next.height=source.doc.height;}
        auto prepared=prepareProjectCopy(std::move(next),source.doc,ids);if(!prepared)return true;if(prepared->selection.ids.empty())return false;
        app.maskTarget.clear();app.viewsMaskAlone=false;commit(std::move(prepared->document),std::move(prepared->selection));SetFocus(app.canvas);return true;
    }return false;
}
static void workspaceReorder(size_t from,size_t to){
    if(from>=projectTabs.size()||to>=projectTabs.size()||from==to)return;
    auto tab=std::move(projectTabs[from]);projectTabs.erase(projectTabs.begin()+from);projectTabs.insert(projectTabs.begin()+to,std::move(tab));
    // The active slot alone has no parked state, so its identity survives move.
    for(size_t i=0;i<projectTabs.size();++i)if(!projectTabs[i].parked){workspaceActive=i;break;}
    refreshProjectTabs();
}
static void cancelProjectTabGesture(HWND w){
    projectTabsGesture={};
    if(GetCapture()==w)ReleaseCapture();
    InvalidateRect(w,nullptr,FALSE);
}
static bool projectTabGestureCurrent(const ProjectTabsGesture& gesture,HWND w){
    RECT client{};
    GetClientRect(w,&client);
    if(gesture.pressed<0||size_t(gesture.pressed)>=projectTabs.size()||
       !EqualRect(&gesture.client,&client)||workspaceState(gesture.pressed).sessionID!=gesture.session)return false;
    if(!gesture.dragging())return true;
    if(gesture.order.size()!=projectTabs.size()||workspaceActive!=size_t(gesture.pressed))return false;
    for(size_t i=0;i<gesture.order.size();++i)if(gesture.order[i]!=workspaceState(i).sessionID)return false;
    return true;
}
static void projectTabGeometry(HWND w){
    if(projectTabsGesture.dragging()){
        if(projectTabGestureCurrent(projectTabsGesture,w))return;
        cancelProjectTabGesture(w);
    }
    projectTabHits.clear();projectHidden.clear();projectOverflow={};if(projectTabs.empty())return;
    RECT rc{};GetClientRect(w,&rc);HDC dc=GetDC(w);auto old=SelectObject(dc,app.font);std::vector<int> widths;
    for(size_t i=0;i<projectTabs.size();++i){auto name=workspaceName(workspaceState(i));SIZE size{};GetTextExtentPoint32(dc,name.c_str(),int(name.size()),&size);widths.push_back(std::clamp(int(size.cx)+app.u(44),app.u(90),app.u(240)));}
    SelectObject(dc,old);ReleaseDC(w,dc);
    auto result=projectTabLayout(widths,int(rc.right),workspaceActive,app.u(78),app.u(6));projectHidden=result.hidden;
    int pill=result.hidden.empty()?0:std::min(app.u(78),std::max(0,int(rc.right)-app.u(56)));
    int left=pill?pill+app.u(6):0,available=int(rc.right);
    for(auto i:result.visible){int width=std::min(widths[i],std::max(0,available-left));RECT r{left,0,left+width,rc.bottom};RECT close{std::max(r.left,r.right-app.u(24)),r.top,r.right,r.bottom};projectTabHits.push_back({i,r,close});left=r.right+app.u(6);}
    if(!result.hidden.empty())projectOverflow={0,0,pill,rc.bottom};
}
static bool beginProjectTabDrag(HWND w){
    auto& gesture=projectTabsGesture;
    const auto source=std::find_if(projectTabHits.begin(),projectTabHits.end(),[&](const ProjectTabHit& hit){
        return hit.index==size_t(gesture.pressed);
    });
    if(source==projectTabHits.end()||!workspaceCanSwitch()||!projectTabGestureCurrent(gesture,w))return false;
    const auto sourceHit=*source;
    const size_t originalSlot=size_t(source-projectTabHits.begin());
    // The active tab can affect overflow layout. Save the visible slots first.
    const auto originalHits=projectTabHits;
    const auto originalHidden=projectHidden;
    const auto originalOverflow=projectOverflow;
    std::vector<std::string> order;
    for(size_t i=0;i<projectTabs.size();++i)order.push_back(workspaceState(i).sessionID);
    if(!workspaceSelect(sourceHit.index)||GetCapture()!=w||!projectTabGestureCurrent(gesture,w)||
       workspaceActive!=sourceHit.index)return false;
    projectTabHits=originalHits;
    projectHidden=originalHidden;
    projectOverflow=originalOverflow;
    gesture.order=std::move(order);
    gesture.dragged=sourceHit.bounds;
    gesture.left=gesture.dragged.left;
    const LONG width=gesture.dragged.right-gesture.dragged.left;
    gesture.minLeft=projectTabHits.front().bounds.left;
    gesture.maxLeft=projectTabHits.back().bounds.right-width;
    gesture.originalSlot=originalSlot;
    gesture.slot=originalSlot;
    gesture.neighbors=projectTabHits;
    gesture.neighbors.erase(gesture.neighbors.begin()+gesture.originalSlot);
    for(size_t i=gesture.originalSlot;i<gesture.neighbors.size();++i)
        OffsetRect(&gesture.neighbors[i].bounds,-width-app.u(6),0);
    SetFocus(w);
    return true;
}
static void positionProjectTabDrag(ProjectTabsGesture& gesture,LONG x){
    gesture.left=std::clamp(gesture.dragged.left+x-gesture.start.x,gesture.minLeft,gesture.maxLeft);
    gesture.slot=gesture.neighbors.size();
    LONG bestDistance=gesture.maxLeft-gesture.left;
    for(size_t i=0;i<gesture.neighbors.size();++i){
        const LONG distance=std::abs(gesture.neighbors[i].bounds.left-gesture.left);
        if(distance<bestDistance){gesture.slot=i;bestDistance=distance;}
    }
}
static int workspaceHitScreen(POINT point){
    projectTabGeometry(ctl(1000));ScreenToClient(ctl(1000),&point);
    for(const auto& hit:projectTabHits)if(PtInRect(&hit.bounds,point))return int(hit.index);return -1;
}
static int projectOverflowMenu(HWND w){
    HMENU menu=CreatePopupMenu();for(auto i:projectHidden){auto label=workspaceName(workspaceState(i));for(size_t at=0;(at=label.find(L'&',at))!=std::wstring::npos;at+=2)label.insert(at,1,L'&');AppendMenu(menu,MF_STRING,UINT_PTR(i+1),label.c_str());}
    darkmenu::apply(menu);POINT p{projectOverflow.left,projectOverflow.bottom};ClientToScreen(w,&p);int result=int(TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,app.window,nullptr));darkmenu::forget(menu);DestroyMenu(menu);return result-1;
}
static void drawProjectTabs(HWND w,HDC dc){
    RECT rc{};GetClientRect(w,&rc);auto fill=[&](RECT r,COLORREF color){auto b=CreateSolidBrush(color);FillRect(dc,&r,b);DeleteObject(b);};fill(rc,RGB(40,40,40));projectTabGeometry(w);
    auto font=SelectObject(dc,app.font);SetBkMode(dc,TRANSPARENT);
    const auto& gesture=projectTabsGesture;
    POINT mouse{};GetCursorPos(&mouse);ScreenToClient(w,&mouse);
    auto drawTab=[&](size_t index,RECT r){
        fill(r,index==workspaceActive?RGB(57,78,100):RGB(48,48,48));
        if(oleDropHighlight==int(index)){auto border=CreateSolidBrush(RGB(100,180,255));FrameRect(dc,&r,border);DeleteObject(border);}
        const auto& s=workspaceState(index);bool writing=s.writing||s.saveAgain;auto label=(s.doc.revision!=s.savedRevision?L"* ":L"")+workspaceName(s);
        RECT textRect=r;textRect.left+=app.u(8);textRect.right-=app.u(writing?43:25);SetTextColor(dc,RGB(228,228,228));DrawText(dc,label.c_str(),-1,&textRect,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
        if(writing){RECT indicator{r.right-app.u(43),r.top,r.right-app.u(25),r.bottom};SetTextColor(dc,RGB(145,195,246));DrawText(dc,L"…",1,&indicator,DT_CENTER|DT_SINGLELINE|DT_VCENTER);}
        RECT close=r;close.left=std::max(r.left,close.right-app.u(24));bool canClose=workspaceCanClose(index);if(!gesture.dragging()&&canClose&&PtInRect(&close,mouse))fill(close,RGB(150,55,55));SetTextColor(dc,canClose?RGB(228,228,228):RGB(110,110,110));DrawText(dc,L"×",1,&close,DT_CENTER|DT_SINGLELINE|DT_VCENTER);
    };
    if(gesture.dragging()){
        const LONG gap=gesture.dragged.right-gesture.dragged.left+app.u(6);
        for(size_t i=0;i<gesture.neighbors.size();++i){
            const auto& hit=gesture.neighbors[i];
            RECT r=hit.bounds;
            if(i>=gesture.slot)OffsetRect(&r,gap,0);
            drawTab(hit.index,r);
        }
        RECT r=gesture.dragged;
        OffsetRect(&r,gesture.left-r.left,0);
        drawTab(size_t(gesture.pressed),r);
    }else{
        for(const auto& hit:projectTabHits)drawTab(hit.index,hit.bounds);
    }
    if(!projectHidden.empty()){fill(projectOverflow,RGB(54,54,54));if(oleDropHighlight==-2){auto border=CreateSolidBrush(RGB(100,180,255));FrameRect(dc,&projectOverflow,border);DeleteObject(border);}auto label=L"+"+std::to_wstring(projectHidden.size())+L" ▾";DrawText(dc,label.c_str(),-1,&projectOverflow,DT_CENTER|DT_SINGLELINE|DT_VCENTER);}
    SelectObject(dc,font);
}
static LRESULT CALLBACK projectTabsProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    try{
        if(m==WM_ERASEBKGND)return 1;
        if(m==WM_PAINT){PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);RECT rc{};GetClientRect(w,&rc);HDC back=CreateCompatibleDC(dc);auto bitmap=CreateCompatibleBitmap(dc,std::max(1L,rc.right),std::max(1L,rc.bottom));auto old=SelectObject(back,bitmap);drawProjectTabs(w,back);BitBlt(dc,0,0,rc.right,rc.bottom,back,0,0,SRCCOPY);SelectObject(back,old);DeleteObject(bitmap);DeleteDC(back);EndPaint(w,&ps);return 0;}
        if(m==WM_PRINTCLIENT){drawProjectTabs(w,HDC(wp));return 0;}
        if(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK){
            if(!workspaceCanSwitch())return 0;projectTabGeometry(w);POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            if(PtInRect(&projectOverflow,p)&&!projectHidden.empty()){
                if(m==WM_LBUTTONDOWN){int index=projectOverflowMenu(w);if(index>=0)workspaceSelect(size_t(index));}
                return 0;
            }
            for(const auto& hit:projectTabHits)if(PtInRect(&hit.bounds,p)){
                const bool close=PtInRect(&hit.close,p)!=0;
                if(close&&(m==WM_LBUTTONDBLCLK||!workspaceCanClose(hit.index)))return 0;
                projectTabsGesture={};
                projectTabsGesture.pressed=int(hit.index);
                projectTabsGesture.session=workspaceState(hit.index).sessionID;
                projectTabsGesture.start=p;
                projectTabsGesture.close=close;
                GetClientRect(w,&projectTabsGesture.client);
                SetFocus(w);SetCapture(w);return 0;
            }
            return 0;
        }
        if(m==WM_MOUSEMOVE){
            POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};auto& g=projectTabsGesture;
            if(g.pressed>=0&&!g.close){
                if(!g.dragging()&&std::abs(p.x-g.start.x)>GetSystemMetrics(SM_CXDRAG)&&!beginProjectTabDrag(w)){
                    cancelProjectTabGesture(w);return 0;
                }
                if(g.dragging()){
                    if(!projectTabGestureCurrent(g,w)){cancelProjectTabGesture(w);return 0;}
                    positionProjectTabDrag(g,p.x);
                }
            }
            TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,w,0};TrackMouseEvent(&track);InvalidateRect(w,nullptr,FALSE);return 0;
        }
        if(m==WM_LBUTTONUP){
            auto gesture=std::move(projectTabsGesture);
            const bool valid=GetCapture()==w&&projectTabGestureCurrent(gesture,w)&&workspaceCanSwitch();
            cancelProjectTabGesture(w);
            if(!valid)return 0;
            POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            const size_t source=size_t(gesture.pressed);
            if(gesture.dragging()){
                positionProjectTabDrag(gesture,p.x);
                if(gesture.slot!=gesture.originalSlot){
                    // Translate the visible insertion slot back to the full order.
                    const size_t before=gesture.slot<gesture.neighbors.size()
                        ?gesture.neighbors[gesture.slot].index
                        :gesture.neighbors.back().index+1;
                    workspaceReorder(source,before-(source<before?1:0));
                }
            }else if(gesture.close){
                projectTabGeometry(w);
                for(const auto& hit:projectTabHits)if(hit.index==source&&PtInRect(&hit.close,p)){workspaceClose(source);break;}
            }else workspaceSelect(source);
            return 0;
        }
        if(m==WM_CAPTURECHANGED||m==WM_CANCELMODE||(m==WM_KEYDOWN&&wp==VK_ESCAPE)){cancelProjectTabGesture(w);return 0;}
        if(m==WM_SIZE&&projectTabsGesture.pressed>=0&&!projectTabGestureCurrent(projectTabsGesture,w)){cancelProjectTabGesture(w);return 0;}
        if(m==WM_MOUSELEAVE||m==WM_SIZE){InvalidateRect(w,nullptr,FALSE);return 0;}
        if(m==WM_SETCURSOR){SetCursor(LoadCursor(nullptr,IDC_ARROW));return TRUE;}
    }catch(const std::exception& e){cancelProjectTabGesture(w);if(app.smoke)throw;error(e);}
    return DefSubclassProc(w,m,wp,lp);
}

static bool projectLayerDrop(POINT screen,const std::set<std::string>& ids,bool commitDrop){
    if(!workspaceCanSwitch())return false;
    int destination=workspaceHitScreen(screen);RECT newBounds{};GetWindowRect(ctl(New),&newBounds);bool create=PtInRect(&newBounds,screen)!=0;
    POINT local=screen;ScreenToClient(ctl(1000),&local);bool overflow=!projectHidden.empty()&&PtInRect(&projectOverflow,local);
    if(destination<0&&!create&&!overflow)return false;if(destination>=0&&size_t(destination)==workspaceActive)return false;
    if(!commitDrop)return true;
    if(overflow){destination=projectOverflowMenu(ctl(1000));if(destination<0||size_t(destination)==workspaceActive)return true;}
    Document source=app.doc,next;if(create){next.id=newID();next.width=source.width;next.height=source.height;}
    else next=workspaceState(size_t(destination)).doc;
    auto prepared=prepareProjectCopy(std::move(next),source,ids);if(!prepared||prepared->selection.ids.empty())return true;next=std::move(prepared->document);auto selection=std::move(prepared->selection);
    if(create){Document empty;empty.id=next.id;empty.width=next.width;empty.height=next.height;workspaceInstall(std::move(empty),{},false,false);}
    else if(!workspaceSelect(size_t(destination)))return true;
    app.maskTarget.clear();app.viewsMaskAlone=false;commit(std::move(next),std::move(selection));return true;
}

static std::wstring projectTabTooltip(){
    POINT point{};GetCursorPos(&point);ScreenToClient(ctl(1000),&point);projectTabGeometry(ctl(1000));
    if(projectTabsGesture.dragging())return {};
    for(const auto& hit:projectTabHits)if(PtInRect(&hit.bounds,point)){if(PtInRect(&hit.close,point))return tr(workspaceIdle(hit.index)?L"No project to close":L"Close Project");const auto& state=workspaceState(hit.index);return state.path.empty()?workspaceName(state):state.path.wstring();}
    return tr(L"More projects");
}
