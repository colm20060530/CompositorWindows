// IO/RecentProjects.swift + CompositorApp.swift Open Recent. Native menu IDs are
// session indices, never persisted shortcuts. Do not refresh a displayed popup:
// its immutable path snapshot must keep matching its command IDs.
constexpr int RecentProjectFirst=5000,RecentProjectClear=RecentProjectFirst+int(RecentProjects::limit);
constexpr UINT RecentProjectsRefresh=WM_APP+22;
static RecentProjects recentProjects;
static std::vector<fs::path> recentMenuPaths;
static bool recentProjectsLoadFailed=false,recentMenuTracking=false;
static uint64_t projectSaveGeneration=0;
static fs::path recentProjectsPath(){auto p=app.settingsPath;p+=L".recent-projects.json";return p;}
static bool recentProjectCommand(int id){return id>=RecentProjectFirst&&id<=RecentProjectClear;}
static bool recentCanStart(){return layerFooterEditable()&&!app.dragging;}
static void populateRecentMenu(HMENU menu){
    darkmenu::forget(menu);while(GetMenuItemCount(menu)>0)DeleteMenu(menu,0,MF_BYPOSITION);
    recentMenuPaths=recentProjects.visible();
    for(size_t i=0;i<recentMenuPaths.size();++i)AppendMenu(menu,MF_STRING,RecentProjectFirst+i,recentProjectLabel(recentMenuPaths[i],recentMenuPaths).c_str());
    if(!recentMenuPaths.empty())AppendMenu(menu,MF_SEPARATOR,0,nullptr);
    AppendMenu(menu,MF_STRING,RecentProjectClear,tr(L"Clear Menu"));darkmenu::apply(menu);
}
static HMENU recentProjectMenu(){auto file=GetSubMenu(editorMenu(),0);return file?GetSubMenu(file,2):nullptr;}
static void refreshRecentMenus(bool refreshPaths=true){
    if(recentMenuTracking)return;
    auto menu=recentProjectMenu();if(!menu)return;
    if(refreshPaths&&recentMenuPaths!=recentProjects.visible())populateRecentMenu(menu);
    bool allowed=recentCanStart();
    EnableMenuItem(GetSubMenu(editorMenu(),0),2,MF_BYPOSITION|(allowed?MF_ENABLED:MF_GRAYED));
    for(size_t i=0;i<recentMenuPaths.size();++i)EnableMenuItem(menu,RecentProjectFirst+UINT(i),MF_BYCOMMAND|(allowed?MF_ENABLED:MF_GRAYED));
    EnableMenuItem(menu,RecentProjectClear,MF_BYCOMMAND|(allowed&&!recentMenuPaths.empty()?MF_ENABLED:MF_GRAYED));
}
static bool persistRecentProjects(){return !recentProjectsLoadFailed&&recentProjects.save(recentProjectsPath());}
static void noteRecentProject(const fs::path& path){
    if(!recentProjects.note(path))return;
    if(!persistRecentProjects())app.notice=L"Project opened or saved; recent projects could not be saved.";
    refreshRecentMenus();
}
static bool openPath(const fs::path&,bool,std::optional<ImportSize> = {},std::optional<std::pair<double,double>> = {});
static void runRecentProjectCommand(int id){
    if(!recentCanStart())return;
    if(id==RecentProjectClear){
        if(recentMenuPaths.empty())return;
        recentProjects.paths.clear();app.notice=persistRecentProjects()?L"Recent projects cleared; project files were kept.":L"Recent projects cleared for this session; settings could not be saved.";
        refreshRecentMenus();title();return;
    }
    size_t index=size_t(id-RecentProjectFirst);if(index>=recentMenuPaths.size())return;
    auto path=recentMenuPaths[index];
    if(!RecentProjects::available(path)){app.notice=L"This recent project was moved or deleted.";refreshRecentMenus();title();return;}
    if(floatingPickerActive())closeFloatingColorPicker(false);
    openPath(path,false);
}
