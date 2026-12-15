#include "core.h"
#include "downsample_accel.h"
#include "canvas_thumbnail.h"
#include "canvas_bitmap.h"
#include "camera_raw_scope.h"
#include "text_render.h"
#include "layer_name_ops.h"
#include "layer_effects.h"
#include "gpu_composite.h"
#include "layer_groups.h"
#include "effect_list_ops.h"
#include "io.h"
#include "recent_projects.h"
#include "project_write.h"
#include "project_watch.h"
#include "localization.h"
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include "dark_combo.h"
#include <commdlg.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <shlobj.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <optional>
#include <functional>
#include <future>
#include <fstream>
#include <chrono>
#include <map>
#include <deque>
#include <uxtheme.h>
#pragma comment(lib,"uxtheme.lib")
#pragma comment(lib,"dwrite.lib")

using namespace comp;
using Microsoft::WRL::ComPtr;
namespace fs=std::filesystem;
constexpr UINT RenderReady=WM_APP+1;
constexpr UINT LayerFooterRefresh=WM_APP+21;
constexpr UINT WandComboFocus=WM_APP+25;
static bool waitingForProjectSave();
static bool externalProjectBusy();
struct ExternalProjectState;
#include "shortcuts.h"
#include "workspace_ops.h"
#include "navigation_ops.h"
#include "appearance_input.h"
#include "color_palette.h"
#include "picker_workflow.h"
#include "inspector_ops.h"
#include "brush_input.h"
#include "brush_curve.h"
#include "brush_controls.h"
#include "canvas_ops.h"
#include "new_canvas.h"
#include "image_ops.h"
#include "crop_ops.h"
#include "selection_edits.h"
#include "lasso_ops.h"
#include "color_selection.h"
#include "selection_outline.h"
#include "selection_mask_ops.h"
#include "mask_transfer.h"
#include "selection_copy_ops.h"
#include "selection_modify.h"
#include "clipboard_ops.h"
#include "windows_clipboard.h"
#include "ole_drop.h"
#include "pixel_move.h"
#include "pixel_move_preview.h"
#include "transform_handles.h"
#include "move_auto_select.h"
#include "transform_snap.h"
#include "guide_ops.h"
#include "selection_snap.h"
#include "levels_ops.h"
#include "curves_ops.h"
#include "hue_ops.h"
#include "tonal_ops.h"
#include "gradient_ops.h"
#include "selection_fill_ops.h"
#include "mask_canvas_ops.h"
#include "brush_canvas_ops.h"
#include "content_fill_ops.h"
#include "subject_ops.h"
#include "subject_refine.h"
#include "adjustment_ops.h"
#include "clone_ops.h"
#include "retouch_ops.h"
#include "shape_ops.h"
#include "interactive_preview.h"
#include "floating_preview.h"
#include "transform_cursor.h"
#include "distort_preview.h"
constexpr UINT OleDropReady=WM_APP+26;
static OleDropTarget* oleDropTarget=nullptr;
static std::deque<OleDropPayload> olePendingDrops;
// -3 New button, -2 overflow, >=0 tab index, -1 no highlighted target.
static int oleDropHighlight=-1;
struct RenderResult {std::optional<PixelRect> window;std::string cropWarning;std::optional<TextDraft> textDraft;std::optional<Layer> textLayer;uint64_t serial=0,previousSerial=0;std::shared_ptr<Image> image;std::string error;std::shared_ptr<const PixelMove> move;int dx=0,dy=0;PixelRect dirty;bool incremental=false,canvasPreview=false;uint64_t transformToken=0;std::optional<Placement> transform;SnapLines snapLines;std::optional<DistortQuad> corners;};
class Renderer {
    std::thread thread_;std::mutex mutex_;std::condition_variable wake_;bool stop_=false;
    struct Job {uint64_t serial;Document document;int maskIndex;std::shared_ptr<const PixelMove> move;int dx=0,dy=0;uint64_t transformToken=0;std::optional<Placement> transform;SnapLines snapLines;std::optional<ShapePreview> shape;std::string effectID;double zoom=1;std::shared_ptr<const FloatingTransform> floating;bool transformDragging=false;std::shared_ptr<const LayerHandleEdit> distortion;std::shared_ptr<const Document> affineBefore;std::optional<TextDraft> textDraft;std::optional<PixelRect> window;};
    std::shared_ptr<std::atomic<bool>> activeDistortCancel_;uint64_t activeDistortToken_=0;bool activeDistortRefine_=false;
    std::optional<Job> pending_;std::optional<RenderResult> result_;HWND target_;
public:
    explicit Renderer(HWND target):target_(target) {
        thread_=std::thread([this] {
            PreviewCompositor compositor;CompositeCache cache;PixelMovePreview preview;InteractiveLayerPreview interaction;FloatingTransformPreview floatingPreview;DistortPreview distortion;uint64_t previousSerial=0;
            for(;;) {
                std::unique_lock<std::mutex> lock(mutex_);wake_.wait(lock,[&]{return stop_||pending_.has_value();});if(stop_)return;
                auto job=std::move(*pending_);pending_.reset();auto distortionCancel=std::make_shared<std::atomic<bool>>(false);if(job.distortion){activeDistortCancel_=distortionCancel;activeDistortToken_=job.transformToken;activeDistortRefine_=!job.transformDragging;}lock.unlock();RenderResult r;r.serial=job.serial;
                r.previousSerial=previousSerial;r.move=job.move;r.dx=job.dx;r.dy=job.dy;
                r.transformToken=job.transformToken;r.transform=job.transform;r.snapLines=job.snapLines;if(job.distortion)r.corners=job.distortion->corners;
                try {
                    if(job.window){
                        try{r.image=std::make_shared<Image>(compositeWindow(job.document,*job.window,job.maskIndex));r.window=job.window;r.canvasPreview=true;}catch(const std::exception& e){r.cropWarning=e.what();}
                    }
                    else if(job.textDraft){
                        auto layout=makeTextLayout(job.textDraft->style);auto image=renderText(job.textDraft->style,layout);auto layer=textDraftLayer(job.document,*job.textDraft,image);r.textDraft=job.textDraft;r.textLayer=layer;auto target=layer;if(target.effects)target=dragLayerEffects(target,job.document.revision);r.image=interaction.render(job.document,target,job.textDraft->layerID.empty(),1);if(r.image){r.incremental=true;r.canvasPreview=true;r.dirty=interaction.dirty;}else job.document=applyTextDraft(job.document,*job.textDraft,image);floatingPreview.reset();
                    }
                    else if(job.distortion){
                        job.document=distortion.render(*job.distortion,job.zoom,job.transformDragging,distortionCancel.get());floatingPreview.reset();
                        if(job.distortion->kind!=HandleTargetKind::Group&&job.maskIndex<0){auto target=job.document.layers[job.document.active];if(job.distortion->floating&&target.effects)target=dragLayerEffects(target,job.document.revision);double scale=1;r.image=interaction.render(job.distortion->floating?job.distortion->floating->original:job.distortion->before,target,false,scale);if(r.image){r.incremental=true;r.canvasPreview=true;r.dirty=interaction.dirty;}}else interaction.reset();
                    }
                    else if(job.floating&&job.transform){
                        job.document=floatingPreview.render(job.floating,*job.transform,job.transformDragging);
                        auto target=job.document.layers[job.document.active];if(target.effects)target=dragLayerEffects(target,job.document.revision);
                        r.image=interaction.render(job.floating->original,target,false,1,floatingPreview.changed);
                        if(r.image){r.incremental=true;r.canvasPreview=true;r.dirty=interaction.dirty;}
                    }
                    else if(job.affineBefore&&job.maskIndex<0){
                        floatingPreview.reset();auto target=job.document.layers[job.document.active];redrawShape(target);target=dragLayerEffects(target,job.document.revision);r.image=interaction.render(*job.affineBefore,target,false,1);if(r.image){r.incremental=true;r.canvasPreview=true;r.dirty=interaction.dirty;}else job.document.layers[job.document.active]=std::move(target);
                    }
                    else if(job.shape){floatingPreview.reset();auto layer=shapeLayer(job.shape->draft,job.shape->color,job.shape->lineWidth,job.shape->limit);if(layer){layer->sampling=LayerSampling::Smooth;auto fast=interaction.render(job.document,*layer,true,interactiveScale(job.zoom));if(fast){r.image=std::move(fast);r.incremental=true;r.canvasPreview=true;r.dirty=interaction.dirty;}else insertLayer(job.document,std::move(*layer));}}
                    else if(!job.effectID.empty()&&job.maskIndex<0){int index=layerIndex(job.document,job.effectID);if(index>=0){auto target=previewLayerEffects(job.document.layers[index],job.document.revision,interactiveScale(job.zoom),1536);r.image=interaction.render(job.document,target,false,interactiveScale(job.zoom));if(r.image){r.incremental=true;r.canvasPreview=true;r.dirty=interaction.dirty;}if(!r.image)job.document.layers[index]=std::move(target);}}
                    else {interaction.reset();floatingPreview.reset();}
                    if(!job.distortion)distortion.reset();if(job.transformToken&&!job.distortion)for(auto& layer:job.document.layers)redrawShape(layer);
                    if(job.move&&job.maskIndex<0){auto frame=preview.render(job.move,job.dx,job.dy);r.image=std::move(frame.image);r.dirty=frame.dirty;r.incremental=frame.incremental;}
                    else if(!r.image){preview.reset();if(job.move)job.document=movedPixels(*job.move,job.dx,job.dy);r.image=std::make_shared<Image>(job.maskIndex>=0?maskPreview(job.document,job.maskIndex):compositor.render(job.document,cache));}
                    previousSerial=job.serial;
                }catch(const std::exception& e){cache=CompositeCache{};preview.reset();previousSerial=0;r.error=e.what();}
                lock.lock();if(stop_)return;if(activeDistortCancel_==distortionCancel){activeDistortCancel_.reset();activeDistortToken_=0;}if(job.distortion&&distortionCancel->load()){previousSerial=0;continue;}result_=std::move(r);lock.unlock();PostMessage(target_,RenderReady,0,0);
            }
        });
    }
    ~Renderer() {{std::lock_guard<std::mutex> lock(mutex_);stop_=true;if(activeDistortCancel_)activeDistortCancel_->store(true);pending_.reset();}wake_.notify_one();thread_.join();}
    void submit(uint64_t n,const Document& d,int maskIndex=-1,std::shared_ptr<const PixelMove> move={},int dx=0,int dy=0,uint64_t transformToken=0,std::optional<Placement> transform={},SnapLines snapLines={},std::optional<ShapePreview> shape={},std::string effectID={},double zoom=1,std::shared_ptr<const FloatingTransform> floating={},bool transformDragging=false,std::shared_ptr<const LayerHandleEdit> distortion={},std::shared_ptr<const Document> affineBefore={},std::optional<TextDraft> textDraft={},std::optional<PixelRect> window={}) {{std::lock_guard<std::mutex> lock(mutex_);if(activeDistortCancel_&&(!distortion||activeDistortToken_!=transformToken||activeDistortRefine_))activeDistortCancel_->store(true);pending_=Job{n,d,maskIndex,std::move(move),dx,dy,transformToken,transform,snapLines,std::move(shape),std::move(effectID),zoom,std::move(floating),transformDragging,std::move(distortion),std::move(affineBefore),std::move(textDraft),window};}wake_.notify_one();}
    std::optional<RenderResult> take() {std::lock_guard<std::mutex> lock(mutex_);auto r=std::move(result_);result_.reset();return r;}
    void cancelPending(){std::lock_guard<std::mutex> lock(mutex_);pending_.reset();result_.reset();if(activeDistortCancel_)activeDistortCancel_->store(true);}
};
struct DuplicateHandleUI {LayerSelection selection;std::string maskTarget;bool viewsMaskAlone=false;std::set<std::string> collapsed;};
struct EditorSessionState {
    TextStyle textDefaults;std::optional<TextDraft> typeDraft;
    std::string sessionID=newID();bool initialEmpty=true;unsigned untitled=1;int listTop=0;
    ShapeKind shapeKind=ShapeKind::Rectangle;double shapeCornerRadius=0,shapeLineWidth=4;std::optional<ShapeDraft> shapeDraft;
    GradientSettings gradientSettings;std::optional<Layer> gradientPreviewLayer;std::string gradientLayerID;
    Document doc;History history;fs::path path;
    uint64_t savedRevision=0;
    std::shared_ptr<ExternalProjectState> external;
    std::shared_ptr<ProjectWrite> writing;bool saveAgain=false;std::string saveError;
    std::optional<Document> brushBefore,opacityBefore,visibilityBefore;bool swipeVisible=true;int swipeRow=-1;POINT swipePoint{};
    std::optional<StrokeCoverage> strokeCoverage;BrushEffectsCache brushEffectsCache;BrushCurveState brushCurveState;OpacityDigits opacityDigits;double brushOpacity=1;bool maskGridChanged=false,imageGridChanged=false,imageGridExpanded=false;PixelRect maskPaintBounds,imagePaintBounds;
    std::optional<Blend> blendPreview;std::string blendLayer;bool blendTracking=false;
    std::string maskTarget;bool maskPaintWhite=false,viewsMaskAlone=false;
    ClipboardCache copied;
    std::shared_ptr<const PixelMove> pixelMove;int pixelMoveX=0,pixelMoveY=0;double pixelStartX=0,pixelStartY=0;POINT pixelPointer{};bool pixelMoveBusy=false;
    std::shared_ptr<const PixelMove> displayedMove;int displayedMoveX=0,displayedMoveY=0;
    std::optional<LayerHandleEdit> handleEdit;std::optional<DuplicateHandleUI> duplicateHandleUI,floatingHandleUI;bool showsTransformControls=true,locksTransformRatio=true,transformAutoSelect=false;uint64_t transformToken=0,displayedTransformToken=0;std::optional<Placement> displayedTransform;std::optional<DistortQuad> displayedCorners;
    SnapPreferences snapPreference;SnapLines snapLines,displayedSnapLines;
    std::shared_ptr<const LayerAdjustment> adjustmentPreview;
    std::shared_ptr<const LayerEffects> effectsPreview;
    std::optional<EffectSelection> effectSelection;std::vector<EffectListItem> listItems;
    bool rawLivePreview=false,rawFastCanvas=false;std::shared_ptr<Image> levelsPreview;std::string levelsLayer;std::optional<LevelsRecall> lastLevels;std::optional<CurvesRecall> lastCurves;std::optional<HueRecall> lastHue;std::optional<Layer> levelsSource;std::array<std::optional<ToneRecall>,14> lastTone;
    bool showsRulers=false,showsGuides=true,locksGuides=false;std::optional<GuideEdit> guideEdit;POINT guideStart{};bool guidePointerMoved=false;
    bool showsGrid=false;LayoutGrid layoutGrid;GridAppearance gridAppearance;
    std::set<std::string> collapsedGroups;std::vector<LayerEntry> rows;LayerSelection selection;
    std::optional<Document> moveBefore;Layer dragBox;
    bool updating=false,dragging=false,panning=false,dragChanged=false;int tool=MoveTool;
    bool autoFit=true;
    double zoom=.6,panX=0,panY=0,downX=0,downY=0,lastX=0,lastY=0;
    POINT panStart{};double panInitialX=0,panInitialY=0;int brushDiameter=40;COLORREF color=RGB(40,126,225),backgroundColor=RGB(255,255,255);
    bool samplingColor=false,showsSampleRing=true;POINT samplePoint{};COLORREF sampleOriginal=0;
    std::shared_ptr<Image> sampleImage;
    BrushFollower brushInput;double brushSmoothing=0,brushHardness=1;
    bool brushFinishing=false;std::chrono::steady_clock::time_point brushFrameTime{};
    POINT brushPointer{};bool brushHover=false;uint64_t lastCursorPaint=0;std::optional<BrushTipDrag> brushTipDrag;
    std::optional<BrushCircle> previousBrushCircle;ComPtr<ID2D1StrokeStyle> brushWhiteDash,brushBlackDash;
    std::optional<BrushEndpoint> lastBrushEndpoint,brushEndpointBefore;
    std::string lastBrushDocument;
    std::shared_ptr<Image> display;std::optional<PixelRect> displayWindow;
    std::wstring notice=L"Ready";
};
struct App : EditorSessionState {
    HWND window=nullptr,canvas=nullptr,list=nullptr,tooltip=nullptr,hover=nullptr;HFONT font=nullptr;HBRUSH panelBrush=nullptr,fieldBrush=nullptr;
    bool canvasOnly=false,showsPixelGrid=true;HMENU canvasOnlyMenu=nullptr;WINDOWPLACEMENT workspacePlacement{sizeof(WINDOWPLACEMENT)};LONG_PTR workspaceStyle=0,workspaceExStyle=0;std::vector<std::pair<HWND,bool>> workspaceChrome;
    int panelWidth=252;bool resizingPanel=false;POINT resizeStart{};int resizeWidth=252;
    HINSTANCE instance=nullptr;
    uint64_t nextRevision=1,renderSerial=0,displaySerial=0,renderFloor=0,lastPaintTime=0;
    std::unique_ptr<ClipboardChannel> clipboard;
    HWND levelsWindow=nullptr;
    ComPtr<IDWriteFactory> textFactory;ComPtr<IDWriteTextFormat> rulerText;
    CommonColors commonColors{};bool commonColorsLoadFailed=false;ShortcutOverrides shortcuts;bool shortcutsLoadFailed=false;
    ImportSize importSize=ImportSize::FitCanvas;
    bool windowMaximized=false;
    float dpi=1;ComPtr<ID2D1Factory> factory;ComPtr<ID2D1HwndRenderTarget> target;CanvasBitmap bitmap;
    std::unique_ptr<Renderer> renderer;std::vector<HWND> children;
    bool smoke=false,smokeDevelopOnly=false,smokeSubjectOnly=false,smokeCropOnly=false,smokeLayoutOnly=false,smokeLayerScrollOnly=false,smokeSaveOnly=false,smokeTabsOnly=false,smokeVirtualRawOnly=false,smokePSDCropOnly=false,smokeLargeCanvasOnly=false,smokeExternalOnly=false,smokeRawOnly=false,smokeImportOnly=false,smokeImportFirstOnly=false,smokeBrushOnly=false,smokeBrushFollowOnly=false,smokeFreshMaskOnly=false,smokeTypeOnly=false,smokeDistortOnly=false,smokeContextOnly=false,smokeStatusOnly=false;fs::path smokePath,settingsPath;int smokeTicks=0,smokeDeleteChoice=0,startupHeaderChecks=0;std::map<int,std::wstring> labels;
    Layer* active(){return doc.active>=0&&doc.active<int(doc.layers.size())?&doc.layers[doc.active]:nullptr;}
    int u(double n)const{return int(std::lround(n*dpi));}
} app;
struct LayerRenameUI {HWND editor=nullptr;std::string document,owner;uint64_t revision=0;bool composing=false;} layerRename;
namespace chrome {static void saveWidth();}
static HMENU editorMenu(){return app.canvasOnly&&app.canvasOnlyMenu?app.canvasOnlyMenu:GetMenu(app.window);}
static bool effectiveRulers(){return app.showsRulers&&!app.canvasOnly;}
#include "dark_menu.h"
#include "scroll_menu.h"
static void error(const std::exception& e){MessageBox(app.window,translatedError(e.what()).c_str(),L"Compositor Windows",MB_OK|MB_ICONERROR);}
static const wchar_t* fontName(){return language()==Language::SimplifiedChinese?L"Microsoft YaHei UI":L"Segoe UI";}
static void darkFrame(HWND window){
    if(auto dwm=LoadLibraryEx(L"dwmapi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)){using SetAttribute=HRESULT(WINAPI*)(HWND,DWORD,LPCVOID,DWORD);auto attribute=reinterpret_cast<SetAttribute>(GetProcAddress(dwm,"DwmSetWindowAttribute"));if(attribute){BOOL dark=TRUE;attribute(window,20,&dark,sizeof(dark));COLORREF caption=RGB(40,40,40);attribute(window,35,&caption,sizeof(caption));}FreeLibrary(dwm);}
}
static void hideWorkspaceChrome();
static void refreshWorkspaceMenus();
static void toggleCanvasOnly();
static void togglePalette();
static void drawPixelGrid(ID2D1RenderTarget*,ID2D1SolidColorBrush*,RECT);
static void changeLanguage(Language value);
static void command(int id);
static void beginLayerRename(int row=-1);
static void finishLayerRename(bool keep,bool focusList);
static void layoutLayerRename();
static void refreshLayerFooter();
static void refreshRecentMenus(bool refreshPaths);
static void refreshProjectTabs();
static std::wstring projectSaveStatus();
static bool finishProjectWriting();
static std::wstring workspaceName(const EditorSessionState&);
static bool workspaceCanSwitch();
static bool pasteWorkspaceLayers();
static bool workspaceHasCopiedLayers();
static bool projectLayerDrop(POINT screen,const std::set<std::string>& ids,bool commitDrop);
static bool finishGradient(bool cancel=false);
static void refreshGradient();
static bool gradientCursor(POINT point);
static void finishDrag();
static Placement shownHandlePlacement();
static void finishHandleEdit(bool cancel=false);
static void refreshHandleControls();
static void refreshInspector(bool force=false);
static void previewOpacity(double position,int notification);
static void refreshGuideMenus();
static bool selectingColors();
static bool floatingPickerActive();
static bool floatingPickerCursor();
static void closeFloatingColorPicker(bool focus);
static void openFloatingColorPicker(bool background);
static void advanceBrush(double);
static void brushAt(double,double,double,double);
static void finishBrushCurve();
static void finishColorSampling(bool cancel=false);
static void finishOpacity();
static void finishVisibility(bool cancel=false);
static void layout();
static void refreshClipboardMenus();
static void refreshTools();
static bool finishTextEdit(bool cancel=false);
static void refreshTypeControls();
static void typeInputGeometry();
static void themeControl(HWND h);
static void updateTooltips();
static void refreshShortcutMenus(HMENU);
static void refreshBrushPointer();
static bool typeCursor(POINT point);
static bool navigationCursor();
static bool navigationKey(MSG&);
static std::optional<LRESULT> navigationPanelMessage(HWND,UINT,WPARAM,LPARAM,bool);
static bool navigationPanning();
static void refreshNavigation();
static void setNavigationZoom(double value,std::optional<POINT> anchor=std::nullopt);
static bool refreshClonePointer();
static bool handleCursor(POINT point);
static bool cropCursor(POINT point);
static bool beginGuideAt(POINT point);
static bool guideCursor(POINT point);
static void cancelGuideDrag();
static void finishBrushTip(bool cancel,bool restorePointer);
static std::wstring text(HWND h){int n=GetWindowTextLength(h);std::wstring s(size_t(n)+1,wchar_t{});GetWindowText(h,s.data(),n+1);s.resize(n);return s;}
static HWND ctl(int id){return GetDlgItem(id==ReturnComposite?app.canvas:app.window,id);}
static void set(int id,const std::wstring& s){SetWindowText(ctl(id),s.c_str());}
static void setIfChanged(int id,const std::wstring& s){if(text(ctl(id))!=s)SetWindowText(ctl(id),s.c_str());}
static std::wstring number(double v){wchar_t b[64];swprintf_s(b,L"%.2f",v);return b;}
static double value(int id){auto s=text(ctl(id));size_t n=0;double v=std::stod(s,&n);if(n!=s.size()||!std::isfinite(v))throw std::runtime_error("Enter a valid number in every transform field.");return v;}
// Disabled STATIC text gets a light embossed offset on classic Windows themes.
static bool inspectorCaption(int id){
    return id==1004||(id>=1006&&id<=1010)||id==TransformScaleLabel||id==TransformSamplingLabel;
}
static HWND child(const wchar_t* cls,const wchar_t* caption,int id,DWORD style=0){
    if(_wcsicmp(cls,L"STATIC")==0&&inspectorCaption(id))style=(style&~SS_TYPEMASK)|SS_OWNERDRAW;
    if(_wcsicmp(cls,L"BUTTON")==0)style=(style&~BS_TYPEMASK)|BS_OWNERDRAW;
    HWND h=CreateWindowEx(0,cls,tr(caption),WS_CHILD|WS_VISIBLE|style,0,0,10,10,app.window,HMENU(INT_PTR(id)),app.instance,nullptr);
    if(_wcsicmp(cls,L"EDIT")!=0&&id!=BlendSelect&&id!=LayerList&&id!=Status)app.labels[id]=caption;
    if(!h)throw std::runtime_error("Cannot create Windows control.");SendMessage(h,WM_SETFONT,WPARAM(app.font),TRUE);app.children.push_back(h);themeControl(h);return h;
}
static void place(int id,int x,int y,int w,int h){HWND control=ctl(id);if(!control)return;int px=app.u(x),py=app.u(y),pw=app.u(w),ph=app.u(h);RECT actual{};GetWindowRect(control,&actual);POINT pos{actual.left,actual.top};ScreenToClient(GetParent(control),&pos);wchar_t cls[32]{};GetClassName(control,cls,32);bool combo=lstrcmpi(cls,L"ComboBox")==0;static std::map<HWND,int> comboHeight;auto found=comboHeight.find(control);bool heightSame=combo?(found!=comboHeight.end()&&found->second==ph):(actual.bottom-actual.top==ph);if(pos.x==px&&pos.y==py&&actual.right-actual.left==pw&&heightSame)return;MoveWindow(control,px,py,pw,ph,TRUE);if(combo)comboHeight[control]=ph;}
static Document displayDocument(){Document d=app.handleEdit?app.handleEdit->preview():app.doc;if(app.blendPreview&&app.active()&&app.active()->id==app.blendLayer)d.layers[d.active].blend=*app.blendPreview;if(app.effectsPreview)for(auto& l:d.layers)if(l.id==app.levelsLayer)l.effects=app.effectsPreview;if(app.adjustmentPreview)for(auto& l:d.layers)if(l.id==app.levelsLayer)l.adjustment=app.adjustmentPreview;if(app.levelsPreview)for(auto& l:d.layers)if(l.id==app.levelsLayer){if(app.levelsSource)l=*app.levelsSource;l.image=app.levelsPreview;}if(app.gradientPreviewLayer)for(auto& l:d.layers)if(l.id==app.gradientLayerID)l=*app.gradientPreviewLayer;return d;}
static bool maskSelected();
static int maskAloneIndex(){return app.viewsMaskAlone&&maskSelected()?app.doc.active:-1;}
static Image displayedPixels(){int i=maskAloneIndex();return i>=0?maskPreview(app.doc,i):composite(app.doc);}
static std::optional<PixelRect> cropRenderWindow();
static void requestRender(bool progressive=false){if(!app.renderer)return;bool rawComposite=app.rawLivePreview&&app.levelsPreview&&app.active()&&app.active()==&app.doc.layers.back()&&app.active()->id==app.levelsLayer&&app.active()->parentID.empty()&&app.active()->maskSourceID.empty()&&!app.active()->effects&&app.active()->blend==Blend::Normal&&uint64_t(app.doc.width)*app.doc.height<=8000000;double renderZoom=app.zoom;if(rawComposite&&app.rawFastCanvas){double cap=std::min(1.,384./std::max(app.doc.width,app.doc.height));renderZoom=std::min(renderZoom,std::ldexp(1.,int(std::floor(std::log2(cap)))));}++app.renderSerial;if(!progressive)app.renderFloor=app.renderSerial;app.renderer->submit(app.renderSerial,displayDocument(),maskAloneIndex(),app.pixelMove,app.pixelMoveX,app.pixelMoveY,app.handleEdit?app.handleEdit->token:0,app.handleEdit?std::optional<Placement>(app.handleEdit->draft):std::nullopt,app.snapLines,app.shapeDraft?std::optional<ShapePreview>(ShapePreview{*app.shapeDraft,{GetRValue(app.color)/255.,GetGValue(app.color)/255.,GetBValue(app.color)/255.},app.shapeLineWidth,std::clamp(int(std::ceil((std::max(app.shapeDraft->width,app.shapeDraft->height)+app.shapeLineWidth)*app.zoom)),1,2048)}):std::nullopt,(app.effectsPreview||rawComposite)?app.levelsLayer:std::string{},renderZoom,app.handleEdit?app.handleEdit->floating:nullptr,app.handleEdit&&app.handleEdit->drag.has_value(),app.handleEdit&&app.handleEdit->corners?std::make_shared<LayerHandleEdit>(*app.handleEdit):nullptr,app.handleEdit&&!app.handleEdit->floating&&!app.handleEdit->corners&&app.handleEdit->kind!=HandleTargetKind::Group?std::make_shared<Document>(app.handleEdit->before):app.moveBefore&&app.doc.active>=0&&!app.doc.layers[app.doc.active].isGroup&&app.selection.ids.size()<=1?std::make_shared<Document>(*app.moveBefore):nullptr,app.typeDraft,cropRenderWindow());}
static bool multipleLayers(){normalizeSelection(app.doc,app.selection);return app.selection.ids.size()>1;}
static bool singleLayerCommand(int id){switch(id){
    case Visibility:case LayerUp:case LayerDown:
    case RemoveSubjectBackground:case ContentAwareFill:case CameraRaw:case BloomGlow:case Dither:case GaussianBlur:case MotionBlur:case TonalContrast:case Vignette:case LensCorrection:case Grain:case AddNoise:case ExposureAdjust:case GradientMap:case BlackWhite:case ColorBalance:case HueSaturation:case Curves:case Levels:case Fill:case FillBackground:case Invert:case Brighten:case Darken:case ClearSelectedPixels:
    case AddLayerMask:case RevealSelectionMask:case HideSelectionMask:case AddRevealMask:case AddHideMask:case SelectMask:case SelectPixels:case ToggleMask:case ToggleMaskLink:case DeleteMask:case ToggleClipping:return true;
    default:return false;}}
static bool maskIndependent(){return maskSelected()&&!app.active()->isGroup&&!app.active()->maskLinked;}
static std::optional<Layer> activePlacement(){if(!app.active())return {};if(app.handleEdit){Layer l=*app.active();static_cast<Placement&>(l)=app.handleEdit->draft;return l;}if(multipleLayers())return selectionTransformBox(app.doc,app.selection.ids);if(maskIndependent())return maskTransform(*app.active());if(app.active()->isGroup)return groupTransformBox(app.doc,app.doc.active);return *app.active();}
static void cancelBlend(){bool preview=app.blendPreview.has_value();app.blendPreview.reset();app.blendTracking=false;app.blendLayer.clear();if(app.active())SendMessage(ctl(BlendSelect),CB_SETCURSEL,int(app.active()->blend),0);if(preview)requestRender();}
static void previewBlend(int index){if(app.handleEdit)return;if(index<0||index>=BlendCount||!app.blendTracking||!app.active()||app.active()->isGroup||app.active()->id!=app.blendLayer)return;if(app.blendPreview==Blend(index))return;app.blendPreview=Blend(index);requestRender(true);}
static bool maskSelected(){return !multipleLayers()&&app.active()&&app.active()->mask&&app.maskTarget==app.active()->id;}
static bool effectSelected(){return validEffectSelection(app.doc,app.effectSelection)&&!multipleLayers()&&!maskSelected();}
static int layerListRow(int item){return item>=0&&item<int(app.listItems.size())?app.listItems[item].layerRow:-1;}
static bool effectListRow(int item){return item>=0&&item<int(app.listItems.size())&&app.listItems[item].effect.has_value();}
static int layerListItem(int row){return effectListBodyIndex(app.listItems,row);}
static RECT layerListBodyRect(HWND w,int row){RECT r{};int item=layerListItem(row);if(item>=0)SendMessage(w,LB_GETITEMRECT,item,LPARAM(&r));return r;}
static RECT layerListBlockRect(HWND w,int row){auto r=layerListBodyRect(w,row);int item=layerListItem(row);while(item>=0&&item+1<int(app.listItems.size())&&app.listItems[item+1].layerRow==row){RECT e{};SendMessage(w,LB_GETITEMRECT,++item,LPARAM(&e));r.bottom=e.bottom;}return r;}
static const wchar_t* pendingTransformHint(){return app.handleEdit&&app.handleEdit->floating?L"Floating selection is a pending transform. Enter applies; Esc cancels.":L"Finish the transform with Enter, or cancel with Esc, before editing.";}
static std::wstring sourceCapacityText(){return std::wstring(tr(L"Source raster: "))+number(documentSourcePixels(app.doc)/1000000.)+L" / "+number(MaxSourcePixels/1000000.)+L" MP";}
static void title(){
    std::wstring name=workspaceName(app);
    std::wstring s=(app.doc.revision!=app.savedRevision?L"* ":L"")+name+tr(L" — Compositor Windows 1.0.1");SetWindowText(app.window,s.c_str());
    refreshProjectTabs();
    std::wstring target;
    if(effectSelected())target=L"   |   "+std::wstring(tr(L"Effect: "))+tr(effectTitle(app.effectSelection->kind));
    else if(multipleLayers())target=L"   |   "+std::to_wstring(app.selection.ids.size())+tr(L" layers selected");
    else if(maskSelected())target=L"   |   "+std::wstring(tr(app.maskPaintWhite?L"Mask: white reveals · ":L"Mask: black hides · "))+app.active()->name;
    else if(app.active()&&app.active()->isGroup)target=L"   |   "+std::wstring(tr(L"Folder: "))+app.active()->name;
    else if(app.typeDraft)target=L"   |   "+std::wstring(tr(L"Editing text"));
    else if(app.active()&&app.tool!=TypeTool&&app.tool!=HandTool&&app.tool!=ZoomTool&&app.tool!=MoveTool&&app.tool!=EyedropperTool&&app.tool!=CropTool&&app.tool!=MarqueeTool&&app.tool!=LassoTool&&app.tool!=WandTool)target=L"   |   "+std::wstring(tr(app.tool==EraseTool?L"Erase target: ":L"Paint target: "))+app.active()->name;
    if(maskAloneIndex()>=0)target=L"   |   "+std::wstring(tr(L"Viewing layer mask: "))+app.active()->name+target;
    if(app.handleEdit)target=L"   |   "+std::wstring(tr(L"Pending transform (Enter / Esc)"))+target;
    else if(app.doc.pixelSelection){
        std::wstring keys=shortcutLabel(shortcutChord(*shortcutDefinition(PixelDeselect),app.shortcuts));
        auto deleteKey=shortcutLabel(shortcutChord(*shortcutDefinition(DeleteLayer),app.shortcuts));
        if(!deleteKey.empty())keys+=(keys.empty()?L"":L" / ")+deleteKey;
        target=L"   |   "+std::wstring(tr(app.doc.pixelSelection->empty()?L"Empty selection":L"Selection active"))+
            L" ("+tr(L"Deselect")+(keys.empty()?L"":L": "+keys)+L")"+target;
        if(app.doc.pixelSelection->feather>0)target+=L" · "+std::wstring(tr(L"Feather"))+L" "+number(app.doc.pixelSelection->feather)+L" px";
    }
    if(documentSourcePixels(app.doc)>64000000)target+=L"   |   "+sourceCapacityText();
    auto shownNotice=std::wstring(tr(app.notice.c_str()));auto savingStatus=projectSaveStatus();if(!savingStatus.empty()){if(app.notice==L"Ready"||app.notice==L"Project saved (previous version retained on overwrite)")shownNotice=savingStatus;else target+=L"   |   "+savingStatus;}
    set(Status,((app.tool==HealingTool||app.tool==SmearTool)&&app.active()?std::wstring(tr(L"Target: "))+app.active()->name+L"   |   ":L"")+shownNotice+L"   |   "+std::to_wstring(app.doc.width)+L" × "+std::to_wstring(app.doc.height)+L"   |   "+std::to_wstring(int(std::lround(app.zoom*100)))+L"%   |   "+std::to_wstring(app.doc.layers.size())+tr(L" layers")+target);refreshLayerFooter();
}
#include "edit_permissions_ui.h"
#include "layer_footer_ui.h"
static void refreshLayerMenus(){
    restoreTransformPermissions();
    auto l=app.active();EnableMenuItem(editorMenu(),RenameLayer,MF_BYCOMMAND|(l&&layerFooterEditable()?MF_ENABLED:MF_GRAYED));auto enable=[&](int id,bool yes){EnableMenuItem(editorMenu(),id,MF_BYCOMMAND|(yes?MF_ENABLED:MF_GRAYED));};
    for(int id=EffectStroke;id<=ClearLayerEffects;++id)enable(id,l&&canStyleLayer(*l)&&!multipleLayers()&&(id!=ClearLayerEffects||l->effects&&!l->effects->empty()));
    for(int id:{Fill,Invert})enable(id,l&&(maskSelected()?l->maskEnabled:!l->isGroup&&!l->adjustment));
    for(int id:{Brighten,Darken})enable(id,l&&!l->isGroup&&!l->adjustment&&!maskSelected());
    for(int id:{ExposureAdjust,GradientMap,BlackWhite,ColorBalance,Grain,AddNoise,LensCorrection,GaussianBlur,MotionBlur,TonalContrast,Dither,BloomGlow,CameraRaw})enable(id,canApplyLevels(app.doc,maskSelected(),multipleLayers()));enable(Vignette,canApplyTone(app.doc,ToneKind::Vignette,maskSelected(),multipleLayers()));
    for(int id:{NewGrainAdjustment,NewNoiseAdjustment,NewGaussianAdjustment,NewMotionAdjustment,NewLevelsAdjustment,NewCurvesAdjustment,NewHueAdjustment,NewExposureAdjustment,NewInvertAdjustment,NewBlackWhiteAdjustment,NewColorBalanceAdjustment,NewGradientMapAdjustment})enable(id,app.doc.layers.size()<256);enable(EditAdjustment,l&&l->adjustment&&l->adjustment->editable()&&!multipleLayers());
    enable(ContentAwareFill,canContentFill(app.doc,maskSelected(),multipleLayers()));
    enable(SelectSubject,!app.doc.layers.empty());enable(RemoveSubjectBackground,!multipleLayers()&&!maskSelected()&&canRemoveSubjectBackground(app.doc));
    enable(Levels,canApplyLevels(app.doc,maskSelected(),multipleLayers()));enable(Curves,canApplyLevels(app.doc,maskSelected(),multipleLayers()));enable(HueSaturation,canApplyLevels(app.doc,maskSelected(),multipleLayers()));
    for(int id:{AddLayerMask,AddRevealMask,AddHideMask})enable(id,l&&!l->mask&&!multipleLayers());EnableWindow(ctl(AddLayerMask),l&&!l->mask&&!multipleLayers());
    for(int id:{RevealSelectionMask,HideSelectionMask})enable(id,l&&!l->mask&&!multipleLayers());
    enable(LoadLayerSelection,l&&!l->isGroup&&bool(l->image));enable(LoadMaskSelection,l&&bool(l->mask));
    refreshWorkspaceMenus();
    enable(ShowMaskAlone,l&&l->mask&&!multipleLayers());enable(ReturnComposite,maskAloneIndex()>=0);
    CheckMenuItem(editorMenu(),ShowMaskAlone,MF_BYCOMMAND|(maskAloneIndex()>=0?MF_CHECKED:MF_UNCHECKED));
    enable(LayerViaCopy,l&&!l->isGroup&&!multipleLayers()&&app.doc.pixelSelection&&!app.doc.pixelSelection->empty()&&(maskSelected()?bool(l->mask):bool(l->image)));
    enable(ToggleMaskLink,l&&l->mask&&!l->isGroup&&!l->adjustment);CheckMenuItem(editorMenu(),ToggleMaskLink,MF_BYCOMMAND|(l&&l->mask&&l->maskLinked?MF_CHECKED:MF_UNCHECKED));
    enable(MergeLayers,canMergeLayers(app.doc,app.selection.ids));
    darkmenu::label(editorMenu(),MergeLayers,tr(multipleLayers()?L"Merge selected layers\tCtrl+E":l&&l->isGroup?L"Merge group\tCtrl+E":L"Merge down\tCtrl+E"));
    enable(ToggleClipping,canToggleClipping(app.doc,app.doc.active));
    darkmenu::label(editorMenu(),ToggleClipping,tr(l&&!l->maskSourceID.empty()?L"Release clipping mask\tCtrl+Alt+G":L"Create clipping mask\tCtrl+Alt+G"));
    for(int id:{ToggleMask,DeleteMask,SelectMask})enable(id,l&&bool(l->mask));enable(SelectPixels,l!=nullptr);
    for(int id:{FlipX,FlipY,Rotate})enable(id,activePlacement().has_value());enable(TransformControls,canHandleTransform(app.doc,maskSelected(),app.selection.ids));
    for(int id:{Ungroup,ToggleGroup})enable(id,l&&l->isGroup);
    for(int id:{Duplicate,DeleteLayer,Visibility})enable(id,l!=nullptr);
    enable(MoveOut,l&&!l->parentID.empty());bool available=false,up=false,down=false;
    if(l)for(int i=0;i<int(app.doc.layers.size());++i){const auto& target=app.doc.layers[i];available|=target.isGroup&&target.id!=l->id&&!descendantOf(app.doc,i,l->id);if(target.parentID==l->parentID){up|=i>app.doc.active;down|=i<app.doc.active;}}
    enable(MoveInto,available);enable(LayerUp,up);enable(LayerDown,down);
    darkmenu::label(editorMenu(),GroupActive,tr(multipleLayers()?L"Group selected layers\tCtrl+G":L"Group active layer\tCtrl+G"));
    darkmenu::label(editorMenu(),Duplicate,tr(multipleLayers()?L"Duplicate selected layers\tCtrl+J":L"&Duplicate\tCtrl+J"));
    darkmenu::label(editorMenu(),DeleteLayer,tr(effectSelected()?L"Delete selected effect\tDelete":multipleLayers()?L"Delete selected layers\tDelete":L"&Delete\tDelete"));
    if(multipleLayers())for(int id=New;id<=MergeLayers;++id)if(singleLayerCommand(id))enable(id,false);refreshLayerFooter();refreshShortcutMenus(editorMenu());refreshClipboardMenus();refreshTransformPermissions();refreshRecentMenus(false);
}
// Native lists can draw synchronously on RESETCONTENT / ADDSTRING. Suppress
// these intermediate rows and restore only the control's own visible style.
struct LayerListRefresh {
    HWND window;bool visible;
    explicit LayerListRefresh(HWND w):window(w),visible((GetWindowLongPtr(w,GWL_STYLE)&WS_VISIBLE)!=0){if(visible)SendMessage(window,WM_SETREDRAW,FALSE,0);}
    ~LayerListRefresh(){if(visible){SendMessage(window,WM_SETREDRAW,TRUE,0);RedrawWindow(window,nullptr,nullptr,RDW_INVALIDATE|RDW_FRAME);}}
};
static void sync(){
    if(layerRename.editor&&(layerRename.document!=app.doc.id||layerRename.revision!=app.doc.revision||!app.active()||layerRename.owner!=app.active()->id))finishLayerRename(false,false);
    restoreTransformPermissions();
    if(maskSelected()&&floatingPickerActive())closeFloatingColorPicker(false);
    normalizeSelection(app.doc,app.selection);if(!validEffectSelection(app.doc,app.effectSelection)||multipleLayers()||maskSelected())app.effectSelection.reset();if(multipleLayers())app.maskTarget.clear();
    if(!maskSelected())app.maskTarget.clear();
    if(app.viewsMaskAlone&&!maskSelected()){app.viewsMaskAlone=false;requestRender();}
    if(ctl(ReturnComposite)){bool visible=maskAloneIndex()>=0;ShowWindow(ctl(ReturnComposite),visible?SW_SHOW:SW_HIDE);if(visible)SetWindowPos(ctl(ReturnComposite),HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);}
    app.updating=true;{
    LayerListRefresh refresh(app.list);int top=int(SendMessage(app.list,LB_GETTOPINDEX,0,0));std::vector<std::string> previousOwners;for(const auto& item:app.listItems)if(!item.effect)previousOwners.push_back(item.layerID);std::optional<EffectListItem> topItem;if(top>=0&&top<int(app.listItems.size()))topItem=app.listItems[top];
    if(app.active())for(auto it=app.collapsedGroups.begin();it!=app.collapsedGroups.end();){if(descendantOf(app.doc,app.doc.active,*it))it=app.collapsedGroups.erase(it);else ++it;}
    auto rows=layerEntries(app.doc,true,app.collapsedGroups);auto items=effectListItems(app.doc,rows);bool rebuild=items.size()!=app.listItems.size()||SendMessage(app.list,LB_GETCOUNT,0,0)!=LRESULT(items.size());
    for(size_t i=0;i<items.size()&&!rebuild;++i){const auto& item=items[i];const auto& previous=app.listItems[i];auto label=item.effect?std::wstring(tr(effectTitle(*item.effect))):app.doc.layers[rows[item.layerRow].index].name;LRESULT length=SendMessage(app.list,LB_GETTEXTLEN,i,0);std::wstring existing(length>=0?size_t(length)+1:1,wchar_t{});if(length>=0)SendMessage(app.list,LB_GETTEXT,i,LPARAM(existing.data()));existing.resize(length>=0?size_t(length):0);
        rebuild=item.layerID!=previous.layerID||item.effect!=previous.effect||existing!=label||SendMessage(app.list,LB_GETITEMHEIGHT,i,0)!=app.u(item.effect?24:60);
    }
    app.rows=std::move(rows);app.listItems=std::move(items);
    // Selection-only updates must not reset the native list's click tracking.
    // Rebuild only when identities, captions, native count or DPI heights change.
    if(rebuild){SendMessage(app.list,LB_RESETCONTENT,0,0);for(size_t i=0;i<app.listItems.size();++i){const auto& item=app.listItems[i];auto label=item.effect?std::wstring(tr(effectTitle(*item.effect))):app.doc.layers[app.rows[item.layerRow].index].name;SendMessage(app.list,LB_ADDSTRING,0,LPARAM(label.c_str()));SendMessage(app.list,LB_SETITEMHEIGHT,i,app.u(item.effect?24:60));}}
    int selectedItem=-1;for(int i=0;i<int(app.listItems.size());++i){const auto& item=app.listItems[i];if(app.rows[item.layerRow].index==app.doc.active&&((effectSelected()&&item.effect&&*item.effect==app.effectSelection->kind)||(!effectSelected()&&!item.effect)))selectedItem=i;}
    if(SendMessage(app.list,LB_GETCURSEL,0,0)!=selectedItem)SendMessage(app.list,LB_SETCURSEL,selectedItem,0);
    std::vector<std::string> nextOwners;for(const auto& item:app.listItems)if(!item.effect)nextOwners.push_back(item.layerID);
    if(topItem&&previousOwners==nextOwners){int fallback=-1;for(int i=0;i<int(app.listItems.size());++i)if(app.listItems[i].layerID==topItem->layerID){if(fallback<0)fallback=i;if(app.listItems[i].effect==topItem->effect){fallback=i;break;}}if(fallback>=0)top=fallback;}
    if(top>=0)SendMessage(app.list,LB_SETTOPINDEX,top,0);
    }
    auto l=app.active();for(int id:{Name,PosX,PosY,SizeW,SizeH,Angle,Apply,BlendSelect,Opacity,Duplicate,DeleteLayer,LayerUp,LayerDown,Visibility})EnableWindow(ctl(id),l!=nullptr);
    auto placement=activePlacement();for(int id:{PosX,PosY,SizeW,SizeH,Angle})EnableWindow(ctl(id),placement.has_value());EnableWindow(ctl(BlendSelect),l&&!l->isGroup);EnableWindow(ctl(Apply),placement.has_value());
    for(int id:{Fill,Invert,Brighten,Darken})EnableMenuItem(editorMenu(),id,MF_BYCOMMAND|(l&&!l->isGroup?MF_ENABLED:MF_GRAYED));
    for(int id:{FlipX,FlipY,Rotate})EnableMenuItem(editorMenu(),id,MF_BYCOMMAND|(placement?MF_ENABLED:MF_GRAYED));
    for(int id:{Ungroup,ToggleGroup})EnableMenuItem(editorMenu(),id,MF_BYCOMMAND|(l&&l->isGroup?MF_ENABLED:MF_GRAYED));
    EnableMenuItem(editorMenu(),MoveOut,MF_BYCOMMAND|(l&&!l->parentID.empty()?MF_ENABLED:MF_GRAYED));
    if(l){set(Name,l->name);set(PosX,number(l->x));set(PosY,number(l->y));set(SizeW,number(l->width));set(SizeH,number(l->height));set(Angle,number(l->rotation));SendMessage(ctl(BlendSelect),CB_SETCURSEL,int(l->blend),0);
        int position=int(l->opacity*100);if(SendMessage(ctl(Opacity),TBM_GETPOS,0,0)!=position){SendMessage(ctl(Opacity),TBM_SETPOS,FALSE,position);InvalidateRect(ctl(Opacity),nullptr,FALSE);}}
    if(placement){set(PosX,number(placement->x));set(PosY,number(placement->y));set(SizeW,number(placement->width));set(SizeH,number(placement->height));set(Angle,number(placement->rotation));}
    else {if(!l)set(Name,L"");for(int id:{PosX,PosY,SizeW,SizeH,Angle})set(id,L"");}
    set(1004,tr(L"Opacity"));
    for(int id:{MoveTool,BrushTool,EraseTool,EyedropperTool})SendMessage(ctl(id),BM_SETCHECK,app.tool==id?BST_CHECKED:BST_UNCHECKED,0);
    EnableMenuItem(editorMenu(),Undo,MF_BYCOMMAND|(app.history.canUndo()?MF_ENABLED:MF_GRAYED));EnableMenuItem(editorMenu(),Redo,MF_BYCOMMAND|(app.history.canRedo()?MF_ENABLED:MF_GRAYED));
    if(multipleLayers())for(int id:{Name,BlendSelect,Opacity,LayerUp,LayerDown,Visibility})EnableWindow(ctl(id),FALSE);
    set(DeleteLayer,tr(effectSelected()?L"Delete effect":L"Delete"));
    app.updating=false;refreshLayerMenus();refreshTools();title();InvalidateRect(app.canvas,nullptr,FALSE);
}
// Keep nested menu actions scoped to their own transaction, including modal callbacks.
static int currentEditCommand=0;
struct EditCommandScope {
    int previous=currentEditCommand;
    explicit EditCommandScope(int id){currentEditCommand=id;}
    ~EditCommandScope(){currentEditCommand=previous;}
};
static int committedAction(const Document& next){
    if(currentEditCommand&&currentEditCommand!=CommandPalette&&currentEditCommand!=Undo&&
       currentEditCommand!=Redo&&shortcutDefinition(currentEditCommand))return currentEditCommand;
    if(next.layers.size()>app.doc.layers.size())return NewLayer;
    if(next.layers.size()<app.doc.layers.size())return DeleteLayer;
    if(next.guides!=app.doc.guides)return ShowGuides;
    if(next.pixelSelection!=app.doc.pixelSelection)return MarqueeTool;
    if(next.active>=0&&next.active==app.doc.active){
        const auto& before=app.doc.layers[next.active];
        const auto& after=next.layers[next.active];
        if(after.opacity!=before.opacity)return Opacity;
        if(after.visible!=before.visible)return Visibility;
        if(after.name!=before.name)return RenameLayer;
        if(after.text!=before.text)return EditText;
        if(after.effects!=before.effects)return LayerEffectsMenu;
        if(!samePlacement(before,after))return TransformControls;
        if(after.mask!=before.mask||after.image!=before.image)return app.tool;
    }
    return 0;
}
static void commit(Document next,LayerSelection selection={}){app.initialEmpty=false;redrawShapes(next);for(auto& l:next.layers)if(l.text&&!liveText(l))l.text.reset();validate(next);app.history.push(app.doc,next,committedAction(next));next.revision=app.nextRevision++;reuseMaskImageReductions(app.doc,next);app.doc=std::move(next);app.selection=std::move(selection);app.notice=L"Ready";sync();requestRender();}
static void chooseLayerRow(int row,bool control=false,bool shift=false,bool context=false){
    if(app.typeDraft){std::string id=row>=0&&row<int(app.rows.size())?app.doc.layers[app.rows[row].index].id:std::string{};if(!finishTextEdit())return;row=-1;for(size_t i=0;i<app.rows.size();++i)if(app.doc.layers[app.rows[i].index].id==id){row=int(i);break;}}
    if(!finishGradient())return;
    if(app.handleEdit&&!control&&!shift&&!context&&!maskSelected()&&app.selection.ids.size()<=1&&row>=0&&row<int(app.rows.size())&&app.doc.layers[app.rows[row].index].id==app.active()->id)return;
    std::string clickedID;if(app.handleEdit&&app.handleEdit->floating&&row>=0&&row<int(app.rows.size())){clickedID=app.doc.layers[app.rows[row].index].id;if(clickedID==app.handleEdit->floating->temporaryID)clickedID=app.handleEdit->floating->sourceID;}
    finishHandleEdit();
    if(!clickedID.empty()){row=-1;for(size_t i=0;i<app.rows.size();++i)if(app.doc.layers[app.rows[i].index].id==clickedID){row=int(i);break;}}
    app.effectSelection.reset();cancelBlend();finishVisibility();finishOpacity();finishDrag();selectLayerRow(app.doc,app.selection,app.rows,row,control,shift,context);app.maskTarget.clear();sync();
}
static void edit(const std::function<void(Layer&)>& fn){if(app.handleEdit)return;cancelBlend();finishVisibility();finishOpacity();finishDrag();if(multipleLayers()||!app.active())return;Document next=app.doc;fn(next.layers[next.active]);commit(std::move(next));}
static void applyPlacement(Document& d,const Layer& before,const Layer& after){if(multipleLayers())transformSelection(d,app.selection.ids,before,after);else if(maskIndependent())setMaskPlacement(d.layers[d.active],after);else if(d.layers[d.active].isGroup)transformGroup(d,before,after);else setLayerPlacement(d.layers[d.active],after);}
static void editPlacement(const std::function<void(Layer&)>& fn){cancelBlend();finishVisibility();finishOpacity();finishDrag();auto before=activePlacement();if(!before)return;Layer after=*before;fn(after);Document next=app.doc;applyPlacement(next,*before,after);auto selection=app.selection;commit(std::move(next),std::move(selection));}
// BlendModePicker.swift: preview belongs to a layer, commit once, cancel without history.
static void chooseBlend(int index){if(app.handleEdit)return;bool valid=!app.blendTracking||(app.active()&&app.active()->id==app.blendLayer);cancelBlend();if(valid&&app.active()&&!app.active()->isGroup&&index>=0&&index<BlendCount&&app.active()->blend!=Blend(index))edit([&](Layer& l){l.blend=Blend(index);});}
static void cycleBlend(int step){if(app.active())chooseBlend((int(app.active()->blend)+step+BlendCount)%BlendCount);}
static LRESULT CALLBACK BlendListProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    if(m==WM_MOUSEMOVE&&app.blendTracking){DWORD hit=DWORD(SendMessage(w,LB_ITEMFROMPOINT,0,lp));if(!HIWORD(hit))previewBlend(LOWORD(hit));}
    if(m==WM_NCDESTROY)RemoveWindowSubclass(w,BlendListProc,1);
    return DefSubclassProc(w,m,wp,lp);
}
static void beginBlend(){if(app.handleEdit)return;finishOpacity();finishDrag();cancelBlend();if(multipleLayers()||!app.active())return;app.blendLayer=app.active()->id;app.blendTracking=true;COMBOBOXINFO info{sizeof(info)};if(GetComboBoxInfo(ctl(BlendSelect),&info))SetWindowSubclass(info.hwndList,BlendListProc,1,0);}
static void fit(){app.autoFit=true;RECT r;GetClientRect(app.canvas,&r);double inset=effectiveRulers()?app.u(18):0;app.zoom=fitZoom(r.right-inset,r.bottom-inset,app.doc.width,app.doc.height,app.dpi);app.panX=app.panY=0;refreshNavigation();title();if(app.rawLivePreview&&app.levelsPreview)requestRender(true);InvalidateRect(app.canvas,nullptr,FALSE);}
static void canvasOrigin(double& x,double& y){RECT r;GetClientRect(app.canvas,&r);double inset=effectiveRulers()?app.u(18):0;x=inset+(r.right-inset-app.doc.width*app.zoom)/2+app.panX;y=inset+(r.bottom-inset-app.doc.height*app.zoom)/2+app.panY;}
static void documentPoint(int x,int y,double& dx,double& dy){double ox,oy;canvasOrigin(ox,oy);dx=(x-ox)/app.zoom;dy=(y-oy)/app.zoom;}
static void setNavigationZoom(double value,std::optional<POINT> anchor){
    if(!std::isfinite(value))return;RECT r;GetClientRect(app.canvas,&r);int inset=effectiveRulers()?app.u(18):0;POINT point=anchor.value_or(POINT{(r.right+inset)/2,(r.bottom+inset)/2});
    double dx,dy;documentPoint(point.x,point.y,dx,dy);app.autoFit=false;app.zoom=navigationZoom(value);double ox,oy;canvasOrigin(ox,oy);app.panX+=point.x-(ox+dx*app.zoom);app.panY+=point.y-(oy+dy*app.zoom);refreshNavigation();title();if(app.rawLivePreview&&app.levelsPreview)requestRender(true);InvalidateRect(app.canvas,nullptr,FALSE);
}
static void zoomAt(double factor,int x,int y){setNavigationZoom(app.zoom*factor,POINT{x,y});}
#include "dialog_layout.h"
struct Fields {HWND window=nullptr;std::vector<std::wstring> labels,values;std::vector<HWND> edits;bool done=false,ok=false;};
static LRESULT CALLBACK FieldsProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    auto f=reinterpret_cast<Fields*>(GetWindowLongPtr(w,GWLP_USERDATA));
    if(m==WM_NCCREATE){f=static_cast<Fields*>(reinterpret_cast<CREATESTRUCT*>(lp)->lpCreateParams);SetWindowLongPtr(w,GWLP_USERDATA,LONG_PTR(f));}
    if(!f)return DefWindowProc(w,m,wp,lp);
    if(m==WM_CREATE){
        for(size_t i=0;i<f->labels.size();++i){
            auto label=CreateWindow(L"STATIC",tr(f->labels[i].c_str()),WS_CHILD|WS_VISIBLE,app.u(20),app.u(22+40*int(i)),app.u(95),app.u(24),w,nullptr,app.instance,nullptr);SendMessage(label,WM_SETFONT,WPARAM(app.font),TRUE);
            auto e=CreateWindowEx(WS_EX_CLIENTEDGE,L"EDIT",f->values[i].c_str(),WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_AUTOHSCROLL,app.u(120),app.u(18+40*int(i)),app.u(170),app.u(28),w,HMENU(INT_PTR(10+i)),app.instance,nullptr);SendMessage(e,WM_SETFONT,WPARAM(app.font),TRUE);f->edits.push_back(e);
        }
        auto ok=CreateWindow(L"BUTTON",tr(L"OK"),WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_DEFPUSHBUTTON,app.u(120),app.u(26+40*int(f->labels.size())),app.u(80),app.u(30),w,HMENU(IDOK),app.instance,nullptr);
        auto cancel=CreateWindow(L"BUTTON",tr(L"Cancel"),WS_CHILD|WS_VISIBLE|WS_TABSTOP,app.u(210),app.u(26+40*int(f->labels.size())),app.u(80),app.u(30),w,HMENU(IDCANCEL),app.instance,nullptr);SendMessage(ok,WM_SETFONT,WPARAM(app.font),TRUE);SendMessage(cancel,WM_SETFONT,WPARAM(app.font),TRUE);dialogButtonFooter(w,app.dpi,290,26+40*int(f->labels.size()),30,80);return 0;
    }
    if(m==WM_COMMAND&&(LOWORD(wp)==IDOK||LOWORD(wp)==IDCANCEL)){f->ok=LOWORD(wp)==IDOK;if(f->ok)for(size_t i=0;i<f->edits.size();++i)f->values[i]=text(f->edits[i]);f->done=true;return 0;}
    if(m==WM_CLOSE){f->done=true;return 0;}return DefWindowProc(w,m,wp,lp);
}
static bool fields(const wchar_t* caption,Fields& f){
    RECT r;GetWindowRect(app.window,&r);f.window=CreateWindowEx(WS_EX_DLGMODALFRAME,L"CompositorFields",tr(caption),WS_CAPTION|WS_SYSMENU,(r.left+r.right-app.u(330))/2,(r.top+r.bottom-app.u(240))/2,app.u(330),app.u(112+40*int(f.labels.size())),app.window,nullptr,app.instance,&f);
    if(!f.window)throw std::runtime_error("Cannot open dialog.");EnableWindow(app.window,FALSE);ShowWindow(f.window,SW_SHOW);SetFocus(f.edits[0]);SendMessage(f.edits[0],EM_SETSEL,0,-1);
    MSG msg;while(!f.done&&GetMessage(&msg,nullptr,0,0)>0){if(!IsDialogMessage(f.window,&msg)){TranslateMessage(&msg);DispatchMessage(&msg);}}
    EnableWindow(app.window,TRUE);DestroyWindow(f.window);SetActiveWindow(app.window);return f.ok;
}
#include "shortcut_ui.h"
#include "color_picker_ui.h"
#include "color_workflow_ui.h"
#include "brush_controls_ui.h"
#include "canvas_ui.h"
#include "quiet_task_ui.h"
#include "export_ui.h"
#include "image_ui.h"
#include "crop_ui.h"
#include "pixel_selection_ui.h"
#include "lasso_ui.h"
namespace chrome {static void drawButton(const DRAWITEMSTRUCT&);static void drawOpacity(HWND,HDC);static void fillRect(HDC,RECT,COLORREF);}
#include "color_selection_ui.h"
#include "selection_task_ui.h"
#include "selection_mask_ui.h"
#include "selection_modify_ui.h"
#include "clipboard_ui.h"
#include "new_canvas_ui.h"
#include "pixel_move_ui.h"
#include "transform_handles_ui.h"
#include "inspector_ui.h"
#include "guide_ui.h"
#include "grid_ui.h"
#include "levels_ui.h"
#include "effects_ui.h"
#include "content_fill_ui.h"
#include "subject_ui.h"
#include "jpeg_ui.h"
#include "gradient_ui.h"
#include "clone_ui.h"
#include "retouch_ui.h"
#include "shape_ui.h"
#include "navigation_ui.h"
#include "type_ui.h"
static bool layerFooterEditable(){return !externalProjectBusy()&&!waitingForProjectSave()&&!layerRename.editor&&!app.handleEdit&&!app.levelsWindow&&!app.pixelMoveBusy&&!app.pixelMove&&!rangeEdit&&!retouch&&!app.brushBefore&&!app.shapeDraft&&!crop.rect&&!gradient&&!activeQuietTask;}
static void refreshInteractiveSnap(){refreshCrop();if(crop.drag)moveCropDrag(crop.pointer);if(marquee.drag)updateMarquee(marquee.drag->pointer);if(app.handleEdit&&app.handleEdit->drag)updateHandleDrag(app.handleEdit->pointer);else if(app.moveBefore)updateLegacyMove(app.lastX,app.lastY);}
#include "raw_develop_ui.h"
static fs::path dialog(bool save,bool png=false,bool imagesOnly=false,std::vector<fs::path>* files=nullptr){
    wchar_t file[32768]={};if(save)wcscpy_s(file,(std::wstring(tr(L"Untitled"))+(png?L".png":L".comp")).c_str());
    OPENFILENAME o={sizeof(o)};o.hwndOwner=app.window;o.lpstrFile=file;o.nMaxFile=32768;o.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
    if(!save){o.Flags|=OFN_FILEMUSTEXIST;if(files)o.Flags|=OFN_ALLOWMULTISELECT;}else if(png)o.Flags|=OFN_OVERWRITEPROMPT;
    std::wstring filter;auto addFilter=[&](const wchar_t* label,const wchar_t* pattern){filter+=tr(label);filter.push_back(wchar_t{});filter+=pattern;filter.push_back(wchar_t{});};
    if(save)addFilter(png?L"PNG image":L"Compositor project folder",png?L"*.png":L"*.comp");
    else {std::wstring patterns=std::wstring(L"*.png;*.jpg;*.jpeg;*.bmp;*.tif;*.tiff;*.heic;*.heif;*.svg;*.psd;*.psb;")+RawFilePattern+(imagesOnly?L"":L";*.json");addFilter(imagesOnly?L"Images":L"Images and project manifests",patterns.c_str());addFilter(L"All files",L"*.*");}
    filter.push_back(wchar_t{});o.lpstrFilter=filter.c_str();
    o.lpstrDefExt=save?(png?L"png":L"comp"):nullptr;o.lpstrTitle=tr(save?(png?L"Export flattened PNG":L"Save a new .comp project folder"):imagesOnly?L"Import image as a layer":L"Open image, or manifest.json inside a .comp folder");
    if(save?GetSaveFileName(&o):GetOpenFileName(&o)){if(files){auto part=file+wcslen(file)+1;if(*part){for(;*part;part+=wcslen(part)+1)files->push_back(fs::path(file)/part);}else files->push_back(fs::path(file));}return fs::path(file);}return {};
}
#include "import_ui.h"
#include "recent_projects_ui.h"
static bool workspacePathConflict(const fs::path&);
static bool save(bool as,bool wait=true);
static bool confirmDiscard();
#include "svg_import.h"
#include "psd_import.h"
#include "psd_conversion_ui.h"
#include "../tests/psd_fixture.h"
#include "../tests/psd_text_fixture.h"
#include "../tests/psd_vector_fixture.h"
#include "project_workspace_ui.h"
static void externalSaveBegan(EditorSessionState&);
static void externalSaveFinished(EditorSessionState&,const std::optional<ProjectDigest>&);
static std::wstring externalProjectStatus();
#include "project_save_ui.h"
#include "project_preview_ui.h"
#include "project_external_ui.h"
static std::optional<Image> developImportRaw(const fs::path& path,uint64_t remainingPixels,
    std::shared_ptr<const std::vector<uint8_t>> encoded={}){
    const auto session=app.sessionID;
    const auto id=app.doc.id;
    const auto revision=app.doc.revision;
    auto result=showRawDevelop(path,std::move(encoded));
    if(app.sessionID!=session||app.doc.id!=id||app.doc.revision!=revision)
        throw std::runtime_error("Document changed during image operation.");
    if(result&&result->pixels.size()>remainingPixels)
        throw std::runtime_error("Source images exceed this computer's document pixel budget.");
    return result;
}
static std::optional<Image> decodeImportImage(const fs::path& path,const std::function<void(QuietTask&)>& started={},std::optional<std::pair<int,int>> svgFitting={},uint64_t remainingPixels=MaxSourcePixels){
    if(isRaw(path))return developImportRaw(path,remainingPixels);
    return runQuietTask<Image>([path,svgFitting,remainingPixels](const std::atomic<bool>* cancel){
        HRESULT initialized=CoInitializeEx(nullptr,COINIT_MULTITHREADED);if(FAILED(initialized))throw std::runtime_error("Cannot initialize image decoder.");
        struct COMScope{~COMScope(){CoUninitialize();}} scope;return isSVG(path)?loadSVG(path,svgFitting,remainingPixels,cancel):loadImage(path,cancel,remainingPixels);
    },started);
}
static std::optional<PSDReadResult> decodePhotoshop(const fs::path& path,bool asLayer,const std::function<void(QuietTask&)>& started={}){
    uint64_t remaining=asLayer?remainingSourcePixels(app.doc):MaxSourcePixels;
    return runQuietTask<PSDReadResult>([path,remaining](const std::atomic<bool>* cancel){return loadPSDWithConversions(path,remaining,cancel);},started);
}
static bool openPath(const fs::path& path,bool asLayer,std::optional<ImportSize> importMode,std::optional<std::pair<double,double>> point){
    if(!workspaceCanSwitch())return false;
    bool isProject=fs::is_directory(path)||_wcsicmp(path.filename().c_str(),L"manifest.json")==0;
    if(!asLayer){auto existing=workspacePathIndex(path);if(existing>=0){if(!workspaceSelect(size_t(existing)))return false;noteRecentProject(path);title();return true;}}
    if(!finishGradient())return false;
    finishHandleEdit();
    cancelBlend();finishVisibility();finishOpacity();finishDrag();
    Document next;bool project=isProject,psdAdjustmentsImported=false,psdConverted=false;std::optional<ProjectDigest> openedDigest;
    if(project&&asLayer)throw std::runtime_error("Use Open for a project, or Import for an image.");
    if(project){auto observed=readProjectDisk(path);next=std::move(*observed.document);openedDigest=observed.digest;}
    else if(isPSD(path)){
        auto decoded=decodePhotoshop(path,asLayer);if(!decoded)return false;if(!showPSDConversions(*decoded,path))return false;psdConverted=!decoded->conversions.empty();
        psdAdjustmentsImported=std::any_of(decoded->document.layers.begin(),decoded->document.layers.end(),[](const Layer& l){return bool(l.adjustment);});
        if(asLayer){next=insertPSD(app.doc,std::move(decoded->document),path.stem().wstring(),point);commit(std::move(next));app.notice=psdConverted?L"PSD imported with approved conversions; appearance or editability may differ.":psdAdjustmentsImported?L"PSD imported with editable adjustments; appearance may differ from Photoshop.":point?L"PSD imported as a layer group at the drop position.":L"PSD imported as a layer group at original coordinates.";title();return true;}
        next=std::move(decoded->document);
    }else {
        std::optional<std::pair<int,int>> svgFitting;if(asLayer&&importMode.value_or(app.importSize)==ImportSize::FitCanvas)svgFitting={{app.doc.width,app.doc.height}};
        auto decoded=decodeImportImage(path,{},svgFitting,asLayer?remainingSourcePixels(app.doc):MaxSourcePixels);if(!decoded)return false;auto image=std::make_shared<Image>(std::move(*decoded));
        if(asLayer){
            next=app.doc;auto layer=importedImageLayer(std::move(image),path.stem().wstring(),next.width,next.height,importMode.value_or(app.importSize),point);
            insertLayer(next,std::move(layer));commit(std::move(next));
            if(importMode){app.importSize=*importMode;if(!saveImportSize(importSizePath(),app.importSize)){app.notice=L"Image imported; import size could not be saved for next time.";title();}}
            return true;
        }
        Layer l;l.id=newID();l.name=path.stem().wstring();l.image=image;l.width=image->width;l.height=image->height;
        next.id=newID();next.width=image->width;next.height=image->height;next.layers.push_back(std::move(l));next.active=0;
    }
    workspaceInstall(std::move(next),project?(fs::is_directory(path)?path:path.parent_path()):fs::path(),project,true);
    if(psdConverted)app.notice=L"PSD imported with approved conversions; appearance or editability may differ.";else if(psdAdjustmentsImported)app.notice=L"PSD imported with editable adjustments; appearance may differ from Photoshop.";
    if(project){noteRecentProject(app.path);watchOpenedProject(app,*openedDigest);}title();return true;
}
// EditorSession.importImages groups all successful files into one history edit.
// Decode into a private document: failed or declined files never alter it.
struct ImportBatchResult {std::vector<std::wstring> failures;size_t imported=0;bool canceled=false;};
static ImportBatchResult importBatch(const std::vector<fs::path>& paths,ImportSize mode,std::optional<std::pair<double,double>> point={}){
    ImportBatchResult result;if(paths.empty()||!workspaceCanSwitch())return result;if(!finishGradient())return result;finishHandleEdit();cancelBlend();finishVisibility();finishOpacity();finishDrag();
    const auto original=app.doc;Document staged=original;bool imageImported=false,converted=false;
    for(const auto& path:paths){
        try{
            if(app.doc.id!=original.id||app.doc.revision!=original.revision)throw std::runtime_error("Document changed during image operation.");
            if(fs::is_directory(path)||_wcsicmp(path.filename().c_str(),L"manifest.json")==0)throw std::runtime_error("Use Open for a project, or Import for an image.");
            Document candidate=staged;
            if(isPSD(path)){
                uint64_t remaining=remainingSourcePixels(staged);
                auto decoded=runQuietTask<PSDReadResult>([path,remaining](const std::atomic<bool>* cancel){return loadPSDWithConversions(path,remaining,cancel);});if(!decoded){result.canceled=true;break;}
                if(!showPSDConversions(*decoded,path))continue;bool wasConverted=!decoded->conversions.empty();candidate=insertPSD(candidate,std::move(decoded->document),path.stem().wstring(),point);converted|=wasConverted;
            }else{
                std::optional<std::pair<int,int>> fitting;if(mode==ImportSize::FitCanvas)fitting={{staged.width,staged.height}};
                auto decoded=decodeImportImage(path,{},fitting,remainingSourcePixels(staged));if(!decoded){result.canceled=true;break;}
                auto layer=importedImageLayer(std::make_shared<Image>(std::move(*decoded)),path.stem().wstring(),candidate.width,candidate.height,mode,point);insertLayer(candidate,std::move(layer));validate(candidate);imageImported=true;
            }
            staged=std::move(candidate);++result.imported;
        }catch(const std::exception& e){result.failures.push_back(path.filename().wstring()+L": "+translatedError(e.what()));}
    }
    if(result.imported){if(app.doc.id!=original.id||app.doc.revision!=original.revision)throw std::runtime_error("Document changed during image operation.");commit(std::move(staged));if(imageImported){app.importSize=mode;if(!saveImportSize(importSizePath(),mode))app.notice=L"Image imported; import size could not be saved for next time.";}if(converted&&app.notice==L"Ready")app.notice=L"PSD imported with approved conversions; appearance or editability may differ.";title();}
    return result;
}
static void showImportFailures(const ImportBatchResult& result){if(result.failures.empty())return;std::wstring message=tr(L"Some files could not be imported:");for(const auto& failure:result.failures)message+=L"\n\n"+failure;MessageBox(app.window,message.c_str(),tr(L"Import images"),MB_OK|MB_ICONWARNING);}
// ProjectWorkspace.receive / ProjectTabs.NewProjectDropTarget (upstream MIT):
// file drops on New create independent tabs; existing-tab drops retain the
// destination even when a project package in the same drop opens another tab.
static ImportBatchResult workspaceDropFiles(const std::vector<fs::path>& files,POINT screen,bool shift){
    ImportBatchResult result;if(files.empty()||!workspaceCanSwitch())return result;
    RECT newRect{};GetWindowRect(ctl(New),&newRect);bool newTarget=IsWindowVisible(ctl(New))&&PtInRect(&newRect,screen);
    int target=newTarget?-1:workspaceHitScreen(screen);POINT tabPoint=screen;ScreenToClient(ctl(1000),&tabPoint);
    if(!newTarget&&target<0&&!projectHidden.empty()&&PtInRect(&projectOverflow,tabPoint)){
        target=projectOverflowMenu(ctl(1000));if(target<0)return result;
    }
    if(target>=0&&!workspaceSelect(size_t(target)))return result;
    bool importTarget=!newTarget&&(target>=0||(!shift&&(!app.initialEmpty||!app.doc.layers.empty())));
    auto destination=app.sessionID;std::optional<std::pair<double,double>> location;
    if(importTarget&&target<0){POINT canvasPoint=screen;ScreenToClient(app.canvas,&canvasPoint);RECT area{};GetClientRect(app.canvas,&area);if(PtInRect(&area,canvasPoint)&&app.zoom>0){double x,y;documentPoint(canvasPoint.x,canvasPoint.y,x,y);location=std::make_pair(x,y);}}
    auto isProject=[](const fs::path& file){return fs::is_directory(file)||_wcsicmp(file.filename().c_str(),L"manifest.json")==0;};
    auto selectDestination=[&]{for(size_t i=0;i<projectTabs.size();++i)if(workspaceState(i).sessionID==destination)return workspaceSelect(i);return false;};
    for(size_t i=0;i<files.size();){
        if(importTarget&&!isProject(files[i])){
            size_t end=i+1;while(end<files.size()&&!isProject(files[end]))++end;if(!selectDestination())break;
            auto batch=importBatch(std::vector<fs::path>(files.begin()+i,files.begin()+end),app.importSize,location);
            result.imported+=batch.imported;result.failures.insert(result.failures.end(),batch.failures.begin(),batch.failures.end());if(batch.canceled){result.canceled=true;break;}i=end;continue;
        }
        auto file=files[i++];try{if(openPath(file,false,{},{}))++result.imported;}catch(const std::exception& e){result.failures.push_back(file.filename().wstring()+L": "+translatedError(e.what()));}
    }
    return result;
}
static bool oleCanDrop(POINT screen){RECT bounds{};return olePendingDrops.empty()&&app.window&&IsWindowEnabled(app.window)&&GetWindowRect(app.window,&bounds)&&PtInRect(&bounds,screen)&&workspaceCanSwitch();}
static void oleDropFeedback(POINT screen,bool active){
    int value=-1;if(active){RECT area{};GetWindowRect(ctl(New),&area);if(IsWindowVisible(ctl(New))&&PtInRect(&area,screen))value=-3;else{value=workspaceHitScreen(screen);POINT local=screen;ScreenToClient(ctl(1000),&local);if(value<0&&!projectHidden.empty()&&PtInRect(&projectOverflow,local))value=-2;}}
    if(value==oleDropHighlight)return;oleDropHighlight=value;InvalidateRect(ctl(New),nullptr,FALSE);InvalidateRect(ctl(1000),nullptr,FALSE);
}
static bool installOleDrop(){
    auto target=new OleDropTarget(oleCanDrop,oleDropFeedback,[](OleDropPayload&& payload){try{olePendingDrops.push_back(std::move(payload));if(!PostMessage(app.window,OleDropReady,0,0)){olePendingDrops.pop_back();return false;}return true;}catch(...){return false;}});
    HRESULT hr=RegisterDragDrop(app.window,target);if(FAILED(hr)){target->Release();return false;}oleDropTarget=target;return true;
}
struct DroppedImageDestination {bool create=false;std::string session;ImportSize mode=ImportSize::FitCanvas;std::optional<std::pair<double,double>> point;};
static std::optional<DroppedImageDestination> droppedImageDestination(POINT screen,bool shift){
    if(!workspaceCanSwitch())return {};RECT newRect{};GetWindowRect(ctl(New),&newRect);bool create=IsWindowVisible(ctl(New))&&PtInRect(&newRect,screen);
    int target=create?-1:workspaceHitScreen(screen);POINT tab=screen;ScreenToClient(ctl(1000),&tab);if(!create&&target<0&&!projectHidden.empty()&&PtInRect(&projectOverflow,tab)){target=projectOverflowMenu(ctl(1000));if(target<0)return {};}
    bool insert=!create&&(target>=0||(!shift&&(!app.initialEmpty||!app.doc.layers.empty())));DroppedImageDestination result;result.create=!insert;result.mode=app.importSize;if(!insert)return result;
    result.session=target>=0?workspaceState(size_t(target)).sessionID:app.sessionID;
    if(target<0){POINT local=screen;ScreenToClient(app.canvas,&local);RECT area{};GetClientRect(app.canvas,&area);if(PtInRect(&area,local)&&app.zoom>0){double x,y;documentPoint(local.x,local.y,x,y);result.point=std::make_pair(x,y);}}
    return result;
}
static bool workspaceDropImage(Image image,const DroppedImageDestination& target,const std::wstring& name=tr(L"Dropped image")){
    if(!workspaceCanSwitch())return false;auto pixels=std::make_shared<Image>(std::move(image));
    if(target.create){Document next;next.id=newID();next.width=pixels->width;next.height=pixels->height;Layer layer;layer.id=newID();layer.name=name;layer.width=pixels->width;layer.height=pixels->height;layer.image=std::move(pixels);next.layers.push_back(std::move(layer));next.active=0;workspaceInstall(std::move(next),{},false,true);return true;}
    size_t index=projectTabs.size();for(size_t i=0;i<projectTabs.size();++i)if(workspaceState(i).sessionID==target.session){index=i;break;}if(index==projectTabs.size()||!workspaceSelect(index))return false;
    Document next=app.doc;auto layer=importedImageLayer(std::move(pixels),name,next.width,next.height,target.mode,target.point);insertLayer(next,std::move(layer));commit(std::move(next));return true;
}
struct VirtualDecodedImage {
    std::wstring name;
    std::shared_ptr<Image> image;
    std::shared_ptr<PSDReadResult> photoshop;
    std::shared_ptr<const std::vector<uint8_t>> raw;
    std::string failure;
};
static std::vector<VirtualDecodedImage> decodeVirtualDrop(std::vector<VirtualDropFile>& files,const std::atomic<bool>* cancel,const ClipboardPacket* fallback=nullptr,std::optional<std::pair<int,int>> svgFitting={}){
    HRESULT co=CoInitializeEx(nullptr,COINIT_MULTITHREADED);if(FAILED(co))throw std::runtime_error("Cannot initialize image decoder.");struct Scope{~Scope(){CoUninitialize();}} scope;std::vector<VirtualDecodedImage> out;out.reserve(files.size());uint64_t pixels=0;
    for(auto& file:files){selectionOperationCanceled(cancel);VirtualDecodedImage item;item.name=file.name;item.failure=file.failure;if(item.failure.empty())try{
        fs::path path(file.name);auto ext=path.extension().wstring();bool layered=_wcsicmp(ext.c_str(),L".psd")==0||_wcsicmp(ext.c_str(),L".psb")==0||(file.bytes.size()>=4&&!std::memcmp(file.bytes.data(),"8BPS",4));
        if(isRaw(path))item.raw=std::make_shared<const std::vector<uint8_t>>(std::move(file.bytes));
        else if(layered){auto psd=std::make_shared<PSDReadResult>(decodePSDWithConversions(file.bytes.data(),file.bytes.size(),MaxSourcePixels-pixels,cancel));uint64_t used=0;for(const auto& layer:psd->document.layers){if(layer.image)used+=layer.image->pixels.size();if(layer.mask)used+=layer.mask->pixels.size();}if(used>MaxSourcePixels-pixels)throw std::runtime_error("Virtual images exceed the batch pixel budget.");pixels+=used;item.photoshop=std::move(psd);}
        else {auto image=std::make_shared<Image>(isSVG(path)?decodeSVGBytes(file.bytes.data(),file.bytes.size(),svgFitting,MaxSourcePixels-pixels,cancel):decodeImageBytes(file.bytes,cancel,MaxSourcePixels-pixels));if(image->pixels.size()>MaxSourcePixels-pixels)throw std::runtime_error("Virtual images exceed the batch pixel budget.");pixels+=image->pixels.size();item.image=std::move(image);}
    }catch(const std::exception& e){selectionOperationCanceled(cancel);item.failure=e.what();}
        if(fallback&&files.size()==1&&!item.failure.empty()&&(file.failure.empty()||file.failure=="Could not read a virtual dropped file.")){fs::path path(file.name);auto ext=path.extension().wstring();bool protectedFile=_wcsicmp(ext.c_str(),L".psd")==0||_wcsicmp(ext.c_str(),L".psb")==0||isRaw(path)||isSVG(path)||(file.bytes.size()>=4&&!std::memcmp(file.bytes.data(),"8BPS",4));if(!protectedFile)try{selectionOperationCanceled(cancel);auto image=decodeClipboardPacket(*fallback);selectionOperationCanceled(cancel);if(image&&image->pixels.size()<=MaxSourcePixels){item.image=std::make_shared<Image>(std::move(*image));item.failure.clear();}}catch(const std::exception&){selectionOperationCanceled(cancel);}}
        out.push_back(std::move(item));}return out;
}
static ImportBatchResult importVirtualDrop(std::vector<VirtualDropFile> files,const DroppedImageDestination& target,ClipboardPacket fallback={}){
    ImportBatchResult result;if(files.empty()||!workspaceCanSwitch())return result;std::optional<std::pair<int,int>> fitting;
    if(!target.create){size_t index=projectTabs.size();for(size_t i=0;i<projectTabs.size();++i)if(workspaceState(i).sessionID==target.session){index=i;break;}if(index==projectTabs.size())return result;if(target.mode==ImportSize::FitCanvas){const auto& doc=workspaceState(index).doc;fitting={{doc.width,doc.height}};}}
    auto source=std::make_shared<std::vector<VirtualDropFile>>(std::move(files));auto alternative=std::make_shared<ClipboardPacket>(std::move(fallback));auto decoded=runQuietTask<std::vector<VirtualDecodedImage>>([source,alternative,fitting](const std::atomic<bool>* cancel){return decodeVirtualDrop(*source,cancel,alternative.get(),fitting);});if(!decoded){result.canceled=true;return result;}
    source.reset();
    alternative.reset();
    if(!target.create){
        size_t index=0;
        while(index<projectTabs.size()&&workspaceState(index).sessionID!=target.session)++index;
        if(index==projectTabs.size()||!workspaceSelect(index))return result;
    }
    const auto originalID=app.doc.id;
    const auto originalRevision=app.doc.revision;
    auto requireDestination=[&]{
        if(!target.create&&(app.sessionID!=target.session||app.doc.id!=originalID||app.doc.revision!=originalRevision))
            throw std::runtime_error("Document changed during image operation.");
    };
    Document staged;
    if(!target.create)staged=app.doc;
    bool converted=false;
    auto markConverted=[&]{
        app.notice=L"PSD imported with approved conversions; appearance or editability may differ.";
        title();
    };
    auto failure=[&](const VirtualDecodedImage& item,const std::string& message){
        result.failures.push_back(item.name+L": "+translatedError(message.c_str()));
    };
    for(auto& item:*decoded){
        if(!item.failure.empty()){failure(item,item.failure);continue;}
        try{
            requireDestination();
            const fs::path path(item.name);
            auto name=path.stem().wstring();
            if(name.empty())name=tr(L"Dropped image");
            if(item.raw){
                auto image=developImportRaw(path,target.create?MaxSourcePixels:remainingSourcePixels(staged),std::move(item.raw));
                // Like file-based RAW import, cancel stops the batch. Assets already approved still commit together.
                if(!image){result.canceled=true;break;}
                item.image=std::make_shared<Image>(std::move(*image));
            }
            if(item.photoshop&&!showPSDConversions(*item.photoshop,path))continue;
            requireDestination();
            if(target.create){
                if(item.photoshop){
                    const auto installedID=item.photoshop->document.id;
                    workspaceInstall(std::move(item.photoshop->document),{},false,true);
                    if(app.doc.id!=installedID)throw std::runtime_error("Document changed during image operation.");
                    if(!item.photoshop->conversions.empty())markConverted();
                }else if(!workspaceDropImage(std::move(*item.image),target,name))continue;
            }else{
                Document next=staged;
                if(item.photoshop){
                    next=insertPSD(next,std::move(item.photoshop->document),name,target.point);
                    converted|=!item.photoshop->conversions.empty();
                }else{
                    auto layer=importedImageLayer(std::move(item.image),name,next.width,next.height,target.mode,target.point);
                    insertLayer(next,std::move(layer));
                    validate(next);
                }
                staged=std::move(next);
            }
            ++result.imported;
        }catch(const std::exception& e){failure(item,e.what());}
    }
    if(!target.create&&result.imported){
        requireDestination();
        commit(std::move(staged));
        if(converted)markConverted();
    }
    return result;
}
static void processOleDrop(OleDropPayload payload){
    if(!workspaceCanSwitch())return;if(!payload.failure.empty())throw std::runtime_error(payload.failure);
    if(!payload.files.empty()){showImportFailures(workspaceDropFiles(payload.files,payload.point,payload.shift));return;}
    auto destination=droppedImageDestination(payload.point,payload.shift);if(!destination)return;if(!payload.virtualFiles.empty()){showImportFailures(importVirtualDrop(std::move(payload.virtualFiles),*destination,std::move(payload.image)));return;}auto packet=std::make_shared<ClipboardPacket>(std::move(payload.image));auto decoded=runQuietTask<Image>([packet](const std::atomic<bool>* cancel){
        HRESULT co=CoInitializeEx(nullptr,COINIT_MULTITHREADED);if(FAILED(co))throw std::runtime_error("Cannot initialize image decoder.");struct Scope{~Scope(){CoUninitialize();}} scope;selectionOperationCanceled(cancel);auto value=decodeClipboardPacket(*packet);selectionOperationCanceled(cancel);if(!value)throw std::runtime_error("Invalid dropped image data.");return std::move(*value);
    });if(decoded)workspaceDropImage(std::move(*decoded),*destination);
}
static void importCommand(const std::function<void(IFileOpenDialog*,IFileDialogCustomize*)>& inspect={}){auto choice=importDialog(inspect);if(choice.paths.size()==1)openPath(choice.paths[0],true,choice.mode);else if(!choice.paths.empty())showImportFailures(importBatch(choice.paths,choice.mode));}
static void typeOpacityDigit(int digit,double now=GetTickCount64()/1000.){
    if(app.handleEdit)return;
    if(app.dragging||app.panning||navigationTool()||app.tool==EyedropperTool)return;
    if(app.tool==GradientTool){app.gradientSettings.opacity=(digit?digit*10:100)/100.;refreshGradient();return;}
    int percent=app.opacityDigits.type(digit,now);if(percent<0)return;
    if(app.tool!=MoveTool){app.brushOpacity=percent/100.;set(BrushOpacity,std::to_wstring(percent));refreshRetouchControls();refreshBrushPointer();title();return;}
    cancelBlend();finishOpacity();normalizeSelection(app.doc,app.selection);Document next=app.doc;
    if(setSelectedOpacity(next,app.selection.ids,percent/100.))commit(std::move(next),app.selection);
}
static void finishVisibility(bool cancel){
    if(!app.visibilityBefore)return;Document before=std::move(*app.visibilityBefore);app.visibilityBefore.reset();app.swipeRow=-1;
    KillTimer(app.list,94);if(GetCapture()==app.list)ReleaseCapture();
    if(cancel){app.doc=std::move(before);requestRender();}else app.history.push(before,app.doc,Visibility);
    sync();
}
static void swipeVisibilityRow(int row){
    if(!app.visibilityBefore||row<0||row>=int(app.rows.size()))return;
    int first=app.swipeRow<0?row:app.swipeRow;
    bool changed=false;for(int i=std::min(first,row);i<=std::max(first,row);++i){auto& layer=app.doc.layers[app.rows[i].index];if(layer.visible!=app.swipeVisible){layer.visible=app.swipeVisible;changed=true;}}
    app.swipeRow=row;if(changed){app.rows=layerEntries(app.doc,true,app.collapsedGroups);InvalidateRect(app.list,nullptr,FALSE);requestRender(true);title();}
}
static void beginVisibility(int row){
    finishHandleEdit();
    cancelBlend();finishVisibility();finishOpacity();finishDrag();if(row<0||row>=int(app.rows.size()))return;
    app.swipeVisible=!app.doc.layers[app.rows[row].index].visible;app.visibilityBefore=app.doc;app.doc.revision=app.nextRevision++;reuseMaskImageReductions(*app.visibilityBefore,app.doc);
    app.swipeRow=-1;SetFocus(app.list);SetCapture(app.list);swipeVisibilityRow(row);SetTimer(app.list,94,80,nullptr);
}
static void command(int id){
    EditCommandScope action(id);
    if(psdConversionWindow){if(id==Exit)PostMessage(app.window,WM_CLOSE,0,0);return;}
    if(externalProjectBusy()){if(id==Exit)externalDeferredClose=true;return;}
    if(waitingForProjectSave()){if(id==Exit)projectSaveDeferredClose=true;return;}
    if(recentProjectCommand(id)){runRecentProjectCommand(id);return;}
    if(id==CloseProject){workspaceClose(workspaceActive);return;}
    if(id==PreviewSavedProject){if(!activeQuietTask&&workspaceCanSwitch())showSavedProjectPreview();return;}
    if((id==New||id==Open||id==Import)&&!workspaceCanSwitch())return;
    if(layerRename.editor){if(id==RenameLayer)return;finishLayerRename(true,false);}
    if(activeQuietTask){if(id==Exit){activeQuietTask->close=true;activeQuietTask->cancel.store(true);}return;}
    if(typeCommand(id))return;
    if((id==LayerEffectsMenu||id==NewAdjustmentMenu)&&!layerFooterEditable())return;
    if(floatingPickerActive()){switch(id){case EffectStroke:case EffectShadow:case EffectOverlay:case EffectInnerShadow:case EffectOuterGlow:case EffectInnerGlow:case ClearLayerEffects:case NewGrainAdjustment:case NewNoiseAdjustment:case NewGaussianAdjustment:case NewMotionAdjustment:case NewExposureAdjustment:case NewInvertAdjustment:case NewBlackWhiteAdjustment:case NewColorBalanceAdjustment:case NewGradientMapAdjustment:case NewLevelsAdjustment:case NewCurvesAdjustment:case NewHueAdjustment:case EditAdjustment:case New:case Open:case Import:case Save:case SaveAs:case Export:case ExportJPEG:case KeyboardShortcuts:case GridSettings:case CanvasSize:case ImageSize:case TrimCanvas:case ColorRange:case Levels:case Curves:case HueSaturation:case ExposureAdjust:case GradientMap:case BlackWhite:case ColorBalance:case Grain:case AddNoise:case Vignette:case LensCorrection:case GaussianBlur:case MotionBlur:case TonalContrast:case Dither:case CameraRaw:case BloomGlow:case ContentAwareFill:case About:case LanguageChinese:case LanguageEnglish:closeFloatingColorPicker(false);break;default:break;}}
    if(id==CommandPalette){togglePalette();return;}
    if(id==CanvasOnly){toggleCanvasOnly();return;}
    if(id==ShowPixelGrid){if(app.pixelMoveBusy)return;app.showsPixelGrid=!app.showsPixelGrid;chrome::saveWidth();refreshWorkspaceMenus();InvalidateRect(app.canvas,nullptr,FALSE);return;}
    if(app.levelsWindow){if(id==Fit)fit();else if(id==Actual)setNavigationZoom(1);else if(id==ZoomIn||id==ZoomOut){double target=keyboardZoomTarget(app.zoom,id==ZoomIn?1:-1);if(target!=app.zoom)setNavigationZoom(target);}return;}
    if(app.pixelMove||app.pixelMoveBusy)return;
    if(retouch){if(id==Undo)finishRetouch(true);return;}
    if(id==CycleShape){cycleShape();return;}
    if(app.shapeDraft){cancelShape();if(id==Undo||id==Redo)return;}
    if(id==ShapeFill){openFloatingColorPicker(false);return;}
    if(id==CycleToolMode){cycleToolMode();return;}
    if(gradientCommand(id))return;if(cloneCommand(id))return;
    if(gradient&&id==Undo){finishGradient(true);return;}
    if(gradient&&id!=GradientTool&&id!=Color&&id!=BackgroundColor&&id!=SwapColors&&id!=DefaultColors&&id!=Fit&&id!=Actual&&id!=ZoomIn&&id!=ZoomOut&&id!=LanguageChinese&&id!=LanguageEnglish&&!(id>=OpacityDigit0&&id<=OpacityDigit9)&&!finishGradient())return;
    if(id==TransformCancel){finishHandleEdit(true);SetFocus(app.canvas);return;}
    if(id==TransformRatio){if(app.handleEdit&&app.handleEdit->corners)return;app.locksTransformRatio=!app.locksTransformRatio;refreshHandleControls();if(app.handleEdit&&app.handleEdit->drag)updateHandleDrag(app.handleEdit->pointer);SetFocus(app.canvas);return;}
    if(id==ShowTransformControls){app.showsTransformControls=!app.showsTransformControls;chrome::saveWidth();refreshHandleControls();InvalidateRect(app.canvas,nullptr,FALSE);return;}
    if(id==ToggleAutoSelect){app.transformAutoSelect=!app.transformAutoSelect;chrome::saveWidth();refreshAutoSelectControl();SetFocus(app.canvas);return;}
    if(id==CropSnapping)id=ToggleTransformSnap;
    if(id==ToggleTransformSnap||id==SnapToLayers||id==SnapToBounds||id==SnapToGuides||id==SnapToGrid){bool& flag=id==ToggleTransformSnap?app.snapPreference.enabled:id==SnapToLayers?app.snapPreference.layers:id==SnapToBounds?app.snapPreference.bounds:id==SnapToGuides?app.snapPreference.guides:app.snapPreference.grid;flag=!flag;chrome::saveWidth();clearSnapLines();refreshSnapMenus();refreshInteractiveSnap();requestRender();SetFocus(app.canvas);return;}
    if(id==ShowGrid){app.showsGrid=!app.showsGrid;chrome::saveWidth();clearSnapLines();refreshSnapMenus();refreshInteractiveSnap();requestRender();SetFocus(app.canvas);return;}
    if(id==ShowRulers||id==ShowGuides||id==LockGuides){cancelGuideDrag();if(id==ShowRulers){app.showsRulers=!app.showsRulers;if(app.autoFit)fit();}else if(id==ShowGuides)app.showsGuides=!app.showsGuides;else app.locksGuides=!app.locksGuides;chrome::saveWidth();clearSnapLines();refreshGuideMenus();refreshInteractiveSnap();requestRender();SetFocus(app.canvas);return;}
    cancelGuideDrag();
    if(id==GridSettings){finishHandleEdit();finishDrag();if(marquee.drag||marquee.lassoDraft||crop.rect||rangeEdit)return;showGridSheet();SetFocus(app.canvas);return;}
    if(id==ClearGuides){finishHandleEdit();finishDrag();if(!app.doc.guides.empty()){auto next=app.doc;next.guides.clear();commit(std::move(next),app.selection);}SetFocus(app.canvas);return;}
    if(app.handleEdit&&transformRestrictedCommand(id)){app.notice=pendingTransformHint();title();return;}
    if(app.handleEdit){
        if(app.handleEdit->drag&&id!=Apply)return;
        if(id==TransformControls)return;
        if(app.handleEdit->floating&&(id==FlipX||id==FlipY||id==Rotate)){
            auto p=app.handleEdit->draft;if(id==Rotate)p.rotation=std::remainder(p.rotation+90.,360.);else{if(id==FlipX)p.flipX=!p.flipX;else p.flipY=!p.flipY;p.rotation=-p.rotation;}
            auto candidate=*app.handleEdit;candidate.draft=p;candidate.preview();app.handleEdit->draft=p;refreshHandleControls();requestRender(true);return;
        }
        if(id==Apply){applyHandleFields();return;}
        if(id==Undo){finishHandleEdit(true);return;}
        if(id!=Fit&&id!=Actual&&id!=ZoomIn&&id!=ZoomOut&&id!=LanguageChinese&&id!=LanguageEnglish)finishHandleEdit();
    }
    if(id==CopyClipboard||id==CutClipboard||id==PasteClipboard){if(clipboardTextFocus()){SendMessage(GetFocus(),id==CopyClipboard?WM_COPY:id==CutClipboard?WM_CUT:WM_PASTE,0,0);return;}}
    if((id==CopyClipboard||id==CutClipboard||id==PasteClipboard||id==CopyMergedClipboard)&&(app.brushBefore||marquee.drag||marquee.lassoDraft||crop.rect))return;
    if((id==ExpandSelection||id==ContractSelection||id==FeatherSelection)&&(marquee.lassoDraft||marquee.drag||app.brushBefore))return;
    if(rangeEdit&&id!=Fit&&id!=Actual&&id!=ZoomIn&&id!=ZoomOut)return;
    if(app.brushBefore&&(id==Color||id==BackgroundColor||id==SwapColors||id==DefaultColors||id==SmallerBrush||id==LargerBrush||id==SofterBrush||id==HarderBrush))return;
    finishColorSampling();
    if((app.tool==CropTool||pixelSelectionTool())&&(id>=OpacityDigit0&&id<=OpacityDigit9||app.tool==CropTool&&id>=NudgeLeft&&id<=NudgeDown10))return;
    if(id>=OpacityDigit0&&id<=OpacityDigit9){finishVisibility();typeOpacityDigit(id-OpacityDigit0);return;}
    if(id==LassoTool&&app.tool==LassoTool&&marquee.lassoDraft){SetFocus(app.canvas);return;}
    cancelBlend();finishVisibility();finishOpacity();finishDrag();cancelMarquee();
    if(multipleLayers()&&singleLayerCommand(id)){app.notice=L"Select one layer for this operation.";title();return;}
    if(maskSelected()&&(id==Brighten||id==Darken))return;
    if(maskSelected()&&!app.active()->maskEnabled&&(id==Fill||id==Invert))return;
    if(app.active()&&app.active()->isGroup&&!maskSelected()&&(id==Fill||id==Invert||id==Brighten||id==Darken))return;
    switch(id){
    case LayerEffectsMenu:case NewAdjustmentMenu:showLayerFooterMenu(id);break;
    case EffectStroke:case EffectShadow:case EffectOverlay:case EffectInnerShadow:case EffectOuterGlow:case EffectInnerGlow:cancelCrop();showEffectsSheet(EffectKind(id-EffectStroke));break;
    case ClearLayerEffects:if(app.active()&&canStyleLayer(*app.active())&&!multipleLayers()&&app.active()->effects){auto next=app.doc;next.layers[next.active].effects.reset();commit(std::move(next),app.selection);}break;
    case NewGrainAdjustment:case NewNoiseAdjustment:case NewGaussianAdjustment:case NewMotionAdjustment:case NewExposureAdjustment:case NewInvertAdjustment:case NewBlackWhiteAdjustment:case NewColorBalanceAdjustment:case NewGradientMapAdjustment:case NewLevelsAdjustment:case NewCurvesAdjustment:case NewHueAdjustment:{if(app.doc.layers.size()>=256)break;Document next=app.doc;auto kind=id==NewLevelsAdjustment?AdjustmentKind::Levels:id==NewCurvesAdjustment?AdjustmentKind::Curves:id==NewHueAdjustment?AdjustmentKind::Hue:id==NewExposureAdjustment?AdjustmentKind::Exposure:id==NewInvertAdjustment?AdjustmentKind::Invert:id==NewBlackWhiteAdjustment?AdjustmentKind::BlackWhite:id==NewColorBalanceAdjustment?AdjustmentKind::ColorBalance:id==NewGradientMapAdjustment?AdjustmentKind::GradientMap:id==NewGrainAdjustment?AdjustmentKind::Grain:id==NewNoiseAdjustment?AdjustmentKind::AddNoise:id==NewGaussianAdjustment?AdjustmentKind::GaussianBlur:AdjustmentKind::MotionBlur;auto layer=adjustmentLayer(next,kind);layer.name=tr(adjustmentTitle(kind));if(kind==AdjustmentKind::GradientMap){auto value=std::make_shared<LayerAdjustment>(*layer.adjustment);value->tone.shadows={{GetRValue(app.color)/255.,GetGValue(app.color)/255.,GetBValue(app.color)/255.}};value->tone.highlights={{GetRValue(app.backgroundColor)/255.,GetGValue(app.backgroundColor)/255.,GetBValue(app.backgroundColor)/255.}};layer.adjustment=value;}if(kind==AdjustmentKind::Grain||kind==AdjustmentKind::AddNoise){auto value=std::make_shared<LayerAdjustment>(*layer.adjustment);value->tone.seed=uint32_t(std::stoul(newID().substr(0,8),nullptr,16));layer.adjustment=value;}insertLayer(next,std::move(layer));app.collapsedGroups.erase(next.layers[next.active].parentID);commit(std::move(next));if(kind!=AdjustmentKind::Invert)command(EditAdjustment);break;}
    case EditAdjustment:if(app.active()&&app.active()->adjustment&&app.active()->adjustment->editable()&&!multipleLayers()){auto kind=app.active()->adjustment->kind;cancelCrop();showLevelsSheet({},kind==AdjustmentKind::Curves,kind==AdjustmentKind::Hue,adjustmentTone(kind),true);}break;
    case ContentAwareFill:showContentFillSheet();SetFocus(app.canvas);break;
    case SelectSubject:selectSubjectCommand();break;
    case RemoveSubjectBackground:showSubjectSheet();SetFocus(app.canvas);break;
    case CopyClipboard:case CutClipboard:case CopyMergedClipboard:copyClipboardCommand(id==CutClipboard,id==CopyMergedClipboard);break;
    case PasteClipboard:pasteClipboardCommand();break;
    case ExpandSelection:case ContractSelection:case FeatherSelection:promptSelectionAmount(id);break;
    case LoadLayerSelection:case LoadMaskSelection:loadSourceSelection(app.doc.active,id==LoadMaskSelection);break;
    case RevealSelectionMask:case HideSelectionMask:selectionMaskCommand(id==RevealSelectionMask);break;
    case ColorRange:beginRange();break;
    case WandContiguous:wandChoice(id);SetFocus(app.canvas);break;
    case PixelSelectAll:commitPixelSelection(marqueeSelection({0,0,app.doc.width,app.doc.height},MarqueeShape::Rectangle,false,app.doc.width,app.doc.height));break;
    case PixelDeselect:commitPixelSelection({});SetFocus(app.canvas);break;
    case PixelInverse:commitPixelSelection(inversePixelSelection(app.doc.pixelSelection,app.doc.width,app.doc.height));break;
    case MarqueeAntialias:marquee.antialiased=!marquee.antialiased;refreshMarquee();SetFocus(app.canvas);break;
    case Levels:cancelCrop();showLevelsSheet();break;
    case Curves:cancelCrop();showLevelsSheet({},true);break;
    case CameraRaw:case BloomGlow:case Dither:case GaussianBlur:case MotionBlur:case TonalContrast:case Vignette:case LensCorrection:case Grain:case AddNoise:case ExposureAdjust:case GradientMap:case BlackWhite:case ColorBalance:cancelCrop();showLevelsSheet({},false,false,id==CameraRaw?ToneKind::CameraRaw:id==BloomGlow?ToneKind::BloomGlow:id==Dither?ToneKind::Dither:id==GaussianBlur?ToneKind::GaussianBlur:id==MotionBlur?ToneKind::MotionBlur:id==TonalContrast?ToneKind::TonalContrast:id==Vignette?ToneKind::Vignette:id==LensCorrection?ToneKind::LensCorrection:id==Grain?ToneKind::Grain:id==AddNoise?ToneKind::AddNoise:id==ExposureAdjust?ToneKind::Exposure:id==GradientMap?ToneKind::GradientMap:id==BlackWhite?ToneKind::BlackWhite:ToneKind::ColorBalance);break;
    case HueSaturation:cancelCrop();showLevelsSheet({},false,true);break;
    case FillBackground:selectedPixelCommand(SelectionPixelEdit::Fill,true);break;
    case ClearSelectedPixels:if(app.doc.pixelSelection)selectedPixelCommand(maskSelected()?SelectionPixelEdit::Fill:SelectionPixelEdit::Clear,maskSelected());break;
    case CropApply:applyCrop();break;
    case CropCancel:cancelCrop();SetFocus(app.canvas);break;
    case KeyboardShortcuts:showShortcuts();break;
    case CanvasSize:if(auto options=showCanvasSize())applyCanvasSize(*options);break;
    case ImageSize:imageSizeCommand();break;
    case TrimCanvas:trimCommand();break;
    case CanvasClockwise:case CanvasCounterclockwise:case CanvasFlipHorizontal:case CanvasFlipVertical:{
        Document next=app.doc;auto selection=app.selection;
        if(id==CanvasClockwise||id==CanvasCounterclockwise)rotateCanvas(next,id==CanvasClockwise);else flipCanvas(next,id==CanvasFlipHorizontal);
        app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();commit(std::move(next),std::move(selection));
        if(id==CanvasClockwise||id==CanvasCounterclockwise)fit();refreshBrushPointer();break;}
    case TransformControls:beginPersistentTransform();break;
    case SwapColors:swapPaletteColors(app.color,app.backgroundColor,maskSelected(),app.maskPaintWhite);refreshGradient();refreshTools();title();break;
    case DefaultColors:resetPaletteColors(app.color,app.backgroundColor,maskSelected(),app.maskPaintWhite);refreshGradient();refreshTools();title();break;
    case ToggleSampleRing:app.showsSampleRing=!app.showsSampleRing;refreshTools();InvalidateRect(app.canvas,nullptr,FALSE);break;
    case SmallerBrush:case LargerBrush:app.brushDiameter=stepBrushDiameter(app.brushDiameter,id==LargerBrush);set(BrushSize,std::to_wstring(app.brushDiameter));refreshBrushPointer();break;
    case SofterBrush:case HarderBrush:app.brushHardness=stepBrushHardness(app.brushHardness,id==HarderBrush);set(BrushHardness,std::to_wstring(int(std::lround(app.brushHardness*100))));refreshBrushPointer();break;
    case PreviousBlend:case NextBlend:cycleBlend(id==PreviousBlend?-1:1);break;
    case NudgeLeft:case NudgeRight:case NudgeUp:case NudgeDown:case NudgeLeft10:case NudgeRight10:case NudgeUp10:case NudgeDown10:
        if(pixelSelectionTool()){nudgePixelSelection(id);break;}editPlacement([&](Layer& l){int n=id>=NudgeLeft10?10:1;if(id==NudgeLeft||id==NudgeLeft10)l.x-=n;if(id==NudgeRight||id==NudgeRight10)l.x+=n;if(id==NudgeUp||id==NudgeUp10)l.y-=n;if(id==NudgeDown||id==NudgeDown10)l.y+=n;});break;
    case New:{auto result=showNewCanvas();if(!result)break;
        if(result->action!=NewCanvasAction::Create){command(result->action==NewCanvasAction::Open?Open:Import);break;}
        auto options=result->options;auto next=runQuietTask<Document>([options](const std::atomic<bool>* cancel){return newCanvasDocument(options,cancel);});if(!next)break;
        next->layers[0].name=tr(options.background==NewCanvasBackground::Transparent?L"Layer 1":L"Background");workspaceInstall(std::move(*next),{},false,false);break;}
    case Open:{std::vector<fs::path> files;dialog(false,false,false,&files);for(const auto& p:files)openPath(p,false);break;}
    case Import:importCommand();break;
    case Save:save(false,false);break;case SaveAs:save(true,false);break;
    case ExportJPEG:jpegExportCommand();break;
    case Export:{auto p=dialog(true,true);if(p.empty())break;if(exportPNGBackground(p)){app.notice=L"PNG exported; project edits are saved separately";title();}break;}
    case Exit:SendMessage(app.window,WM_CLOSE,0,0);break;
    case Undo:if(app.history.undo(app.doc)){app.selection={};sync();requestRender();}break;case Redo:if(app.history.redo(app.doc)){app.selection={};sync();requestRender();}break;
    case RenameLayer:beginLayerRename();break;
    case NewLayer:{Document next=app.doc;Layer l;l.id=newID();l.name=tr(L"Layer ")+std::to_wstring(next.layers.size()+1);l.width=next.width;l.height=next.height;insertLayer(next,std::move(l));commit(std::move(next));break;}
    case NewPaintLayer:{Document next=app.doc;Layer l;l.id=newID();l.name=tr(L"Paint layer ")+std::to_wstring(next.layers.size()+1);l.width=next.width;l.height=next.height;insertLayer(next,std::move(l));app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();switchCloneTip(BrushTool);app.tool=BrushTool;commit(std::move(next));SetFocus(app.canvas);break;}
    case Duplicate:{if(!app.active())break;Document next=app.doc;std::map<std::string,std::string> copied;
        auto selection=duplicateSelectedLayers(next,app.selection.ids,tr(L" copy"),&copied);if(selection.ids.empty())break;
        for(const auto& entry:copied)if(app.collapsedGroups.count(entry.first))app.collapsedGroups.insert(entry.second);
        commit(std::move(next),std::move(selection));break;}
    case DeleteLayer:{
        if(effectSelected()){auto selected=*app.effectSelection;Document next=app.doc;if(setSingleEffect(next,selected.layerID,selected.kind,{})){app.effectSelection.reset();commit(std::move(next),app.selection);}break;}
        if(!app.active())break;bool bake=false;
        if(!clippingDependentsOfSelectionDeletion(app.doc,app.selection.ids).empty()){
            TASKDIALOG_BUTTON buttons[]={{101,tr(L"Bake and delete")},{103,tr(L"Remove links and delete")},{IDCANCEL,tr(L"Cancel")}};
            TASKDIALOGCONFIG dialog{sizeof(dialog)};dialog.hwndParent=app.window;dialog.dwFlags=TDF_ALLOW_DIALOG_CANCELLATION;dialog.pszWindowTitle=L"Compositor Windows";
            dialog.pszMainInstruction=tr(multipleLayers()?L"These layers supply clipping masks":L"This layer supplies a clipping mask");dialog.pszContent=tr(L"Bake keeps the current clipping coverage in dependent pixels. Removing links reveals their pixels. Either choice can be undone.");dialog.cButtons=3;dialog.pButtons=buttons;dialog.nDefaultButton=IDCANCEL;
            if(app.smoke&&app.smokeDeleteChoice){dialog.lpCallbackData=app.smokeDeleteChoice;dialog.pfCallback=[](HWND w,UINT notification,WPARAM,LPARAM,LONG_PTR choice)->HRESULT{if(notification==TDN_CREATED)PostMessage(w,TDM_CLICK_BUTTON,WPARAM(choice),0);return S_OK;};}
            int choice=IDCANCEL;HRESULT result=TaskDialogIndirect(&dialog,&choice,nullptr,nullptr);if(FAILED(result))throw std::runtime_error("Could not open clipping delete dialog.");if(choice==IDCANCEL)break;bake=choice==101;
        }
        Document next=app.doc;if(deleteSelectedLayers(next,app.selection.ids,bake))commit(std::move(next));break;}
    case MergeLayers:{Document next=app.doc;if(mergeLayers(next,app.selection.ids)){app.maskTarget.clear();commit(std::move(next));}break;}
    case ToggleClipping:{Document next=app.doc;if(toggleClipping(next,next.active))commit(std::move(next));break;}
    case LayerUp:case LayerDown:{if(!app.active())break;Document next=app.doc;if(!moveSibling(next,id==LayerUp?1:-1))break;commit(std::move(next));break;}
    case Visibility:edit([](Layer& l){l.visible=!l.visible;});break;
    case AddLayerMask:if(app.active()&&!app.active()->mask){bool revealing=!(GetKeyState(VK_MENU)&0x8000);if(app.doc.pixelSelection)selectionMaskCommand(revealing);else{app.maskTarget=app.active()->id;edit([&](Layer& l){addMask(l,revealing);});}}break;
    case AddRevealMask:case AddHideMask:if(app.active()&&!app.active()->mask){app.maskTarget=app.active()->id;edit([&](Layer& l){addMask(l,id==AddRevealMask);});}break;
    case ToggleMaskLink:if(app.active()&&app.active()->mask&&!app.active()->isGroup&&!app.active()->adjustment)edit([](Layer& l){l.maskLinked=!l.maskLinked;});break;
    case ToggleMask:if(app.active()&&app.active()->mask)edit([](Layer& l){l.maskEnabled=!l.maskEnabled;});break;
    case DeleteMask:if(app.active()&&app.active()->mask){app.maskTarget.clear();edit([](Layer& l){l.mask.reset();l.maskEnabled=true;l.maskLinked=true;l.maskPlacement.reset();});}break;
    case SelectMask:case SelectPixels:app.effectSelection.reset();app.maskTarget=id==SelectMask&&app.active()&&app.active()->mask?app.active()->id:std::string();sync();break;
    case ShowMaskAlone:if(!multipleLayers()&&app.active()&&app.active()->mask){bool showing=maskAloneIndex()>=0;app.maskTarget=app.active()->id;app.viewsMaskAlone=!showing;sync();requestRender();SetFocus(app.canvas);}break;
    case ReturnComposite:if(app.viewsMaskAlone){app.viewsMaskAlone=false;sync();requestRender();SetFocus(app.canvas);}break;
    case LayerViaCopy:copySelectionLayer();break;
    case NewGroup:case GroupActive:{Document next=app.doc;std::wstring name;int n=0;do{name=tr(L"Folder ")+std::to_wstring(++n);}while(std::any_of(next.layers.begin(),next.layers.end(),[&](const Layer& l){return l.name==name;}));if(id==GroupActive&&multipleLayers())groupSelectedLayers(next,app.selection.ids,name);else addGroup(next,name,id==GroupActive);commit(std::move(next));break;}
    case Ungroup:{if(!app.active()||!app.active()->isGroup)break;Document next=app.doc;ungroup(next);commit(std::move(next));break;}
    case ToggleGroup:{if(!app.active()||!app.active()->isGroup)break;auto group=app.active()->id;if(!app.collapsedGroups.erase(group))app.collapsedGroups.insert(group);sync();break;}
    case MoveOut:{if(!app.active()||app.active()->parentID.empty())break;Document next=app.doc;const auto parent=next.layers[layerIndex(next,app.active()->parentID)];if(placeLayer(next,next.active,parent.parentID,parent.id))commit(std::move(next));break;}
    case MoveInto:{if(!app.active())break;HMENU popup=CreatePopupMenu();bool any=false;for(const auto& e:layerEntries(app.doc,true)){const auto& group=app.doc.layers[e.index];if(!group.isGroup||group.id==app.active()->id||descendantOf(app.doc,e.index,app.active()->id))continue;auto label=std::wstring(size_t(e.depth)*2,L' ')+group.name;AppendMenu(popup,MF_STRING|(group.id==app.active()->parentID?MF_CHECKED:0),2000+e.index,label.c_str());any=true;}if(!any)AppendMenu(popup,MF_STRING|MF_GRAYED,0,tr(L"No available folder"));POINT pt;GetCursorPos(&pt);int selected=TrackPopupMenu(popup,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,app.window,nullptr);darkmenu::forget(popup);DestroyMenu(popup);if(selected>=2000&&selected<2000+int(app.doc.layers.size())){auto parent=app.doc.layers[selected-2000].id;if(parent!=app.active()->parentID){Document next=app.doc;if(placeLayer(next,next.active,parent))commit(std::move(next));}}break;}
    case FlipX:case FlipY:if(multipleLayers()){if(activePlacement()){Document next=app.doc;flipSelection(next,app.selection.ids,id==FlipX);auto selection=app.selection;commit(std::move(next),std::move(selection));}}else if(app.active()&&app.active()->isGroup){if(activePlacement()){Document next=app.doc;flipGroup(next,id==FlipX);commit(std::move(next));}}else edit([&](Layer& l){Placement p=l;if(id==FlipX)p.flipX=!p.flipX;else p.flipY=!p.flipY;p.rotation=-p.rotation;setLayerPlacement(l,p);});break;
    case Rotate:editPlacement([](Layer& l){l.rotation=std::fmod(l.rotation+90,360.);});break;
    case Fill:selectedPixelCommand(SelectionPixelEdit::Fill);break;
    case Invert:selectedPixelCommand(SelectionPixelEdit::Invert);break;
    case Brighten:if(!maskSelected())selectedPixelCommand(SelectionPixelEdit::Exposure,false,.25);break;
    case Darken:if(!maskSelected())selectedPixelCommand(SelectionPixelEdit::Exposure,false,-.25);break;
    case HandTool:case ZoomTool:case ShapeTool:case HealingTool:case SmearTool:case CloneTool:case GradientTool:case TypeTool:case MoveTool:case BrushTool:case EraseTool:case EyedropperTool:case CropTool:case MarqueeTool:case LassoTool:case WandTool:
        // An explicit tool selection starts fresh, even clicking the selected
        // brush again. Shift must not bridge to a previous activation's stroke.
        {bool leavingCrop=app.tool==CropTool;cancelCrop();switchCloneTip(id);app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();app.tool=id;app.notice=app.tool==TypeTool?L"Type: Ctrl+Enter finishes; Esc cancels. Drag a box for paragraph text.":app.tool==HandTool?L"Drag to pan. Space temporarily pans with any tool.":app.tool==ZoomTool?L"Click to zoom in; Alt-click out; drag left or right to zoom.":app.tool==ShapeTool?shapeNotice():retouchTool()?retouchNotice():L"Ready";sync();if(id==CropTool)changeCropRatio();else if(leavingCrop||app.displayWindow)requestRender();SetFocus(app.canvas);break;}
    case Color:case BackgroundColor:{bool background=id==BackgroundColor;if(maskSelected()){chooseMaskColor(background);refreshGradient();break;}openFloatingColorPicker(background);break;}
    case Apply:{if(!app.active())break;auto name=text(ctl(Name));{Document next=app.doc;auto box=activePlacement();if(box){auto after=*box;auto typed=[&](int control,double oldValue){return text(ctl(control))==number(oldValue)?oldValue:value(control);};after.x=typed(PosX,box->x);after.y=typed(PosY,box->y);after.width=typed(SizeW,box->width);after.height=typed(SizeH,box->height);after.rotation=typed(Angle,box->rotation);applyPlacement(next,*box,after);}if(!multipleLayers())renameLayerName(next,next.layers[next.active].id,name);auto selection=app.selection;commit(std::move(next),std::move(selection));break;}}
    case Fit:fit();break;case Actual:setNavigationZoom(1);break;
    case ZoomIn:case ZoomOut:{double target=keyboardZoomTarget(app.zoom,id==ZoomIn?1:-1);if(target!=app.zoom)setNavigationZoom(target);break;}
    case About:MessageBox(app.window,tr(L"Compositor Windows 1.0.1 — Windows\n\nUnofficial Windows port based on robbietilton/Compositor.\nOriginal project: Copyright 2026 Wonder Assembly LLC (MIT).\n\nMSVC + Win32 + Direct2D + Windows Imaging Component.\n24 blend modes, image layers, painting, transforms, undo,\n.comp raster projects and flattened PNG/JPEG export.\n\nPSD/PSB imports RGB and grayscale layers. 16-bit samples convert to 8-bit.\nRAW develops before import; complex PSD support is limited.\nDirect3D 11 composites eligible layers. Other edits use the CPU.\nLibRaw 0.21 (CDDL); Adobe DNG temperature model.\nRAW sources/licenses: CompositorWindows-data/raw/raw-source.zip\nSee README.zh-CN.md for compatibility and limitations."),tr(L"About Compositor Windows"),MB_OK);break;
    case LanguageEnglish:changeLanguage(Language::English);break;case LanguageChinese:changeLanguage(Language::SimplifiedChinese);break;
    }
}
// Active only in the dedicated timed-input regression fixture.
static bool brushFollowMeasuring=false;
static uint64_t brushFollowPaintSequence=0;
static POINT brushFollowPaintPoint{};
static std::chrono::steady_clock::time_point brushFollowPaintTime{};
static void paintCanvas(){
    ensureCropPreview();
    PAINTSTRUCT ps;BeginPaint(app.canvas,&ps);RECT r;GetClientRect(app.canvas,&r);
    bool fresh=!app.target;
    if(fresh){auto props=D2D1::RenderTargetProperties();props.dpiX=props.dpiY=96;HRESULT h=app.factory->CreateHwndRenderTarget(props,D2D1::HwndRenderTargetProperties(app.canvas,D2D1::SizeU(r.right,r.bottom),D2D1_PRESENT_OPTIONS_RETAIN_CONTENTS),&app.target);if(FAILED(h)){FillRect(ps.hdc,&r,HBRUSH(GetStockObject(DKGRAY_BRUSH)));EndPaint(app.canvas,&ps);return;}}
    auto t=app.target.Get();t->BeginDraw();t->SetTransform(D2D1::Matrix3x2F::Identity());auto dirty=fresh?r:ps.rcPaint;
    t->PushAxisAlignedClip(D2D1::RectF(float(dirty.left),float(dirty.top),float(dirty.right),float(dirty.bottom)),D2D1_ANTIALIAS_MODE_ALIASED);
    t->Clear(D2D1::ColorF(app.canvasOnly?0:0x25292f));ComPtr<ID2D1SolidColorBrush> brush;t->CreateSolidColorBrush(D2D1::ColorF(0),&brush);
    float rulerInset=effectiveRulers()?float(app.u(18)):0;t->PushAxisAlignedClip(D2D1::RectF(rulerInset,rulerInset,float(r.right),float(r.bottom)),D2D1_ANTIALIAS_MODE_ALIASED);
    if(brush){
        double ox,oy;canvasOrigin(ox,oy);float x=float(ox),y=float(oy),w=float(app.doc.width*app.zoom),h=float(app.doc.height*app.zoom);auto imageBounds=D2D1::RectF(x,y,x+w,y+h);if(app.displayWindow){auto a=*app.displayWindow;imageBounds=D2D1::RectF(float(ox+a.left*app.zoom),float(oy+a.top*app.zoom),float(ox+a.right*app.zoom),float(oy+a.bottom*app.zoom));}if(app.tool==CropTool){auto a=visibleCrop();double left=std::min(0.,a.x),top=std::min(0.,a.y),right=std::max(double(app.doc.width),a.right()),bottom=std::max(double(app.doc.height),a.bottom());x=float(ox+left*app.zoom);y=float(oy+top*app.zoom);w=float((right-left)*app.zoom);h=float((bottom-top)*app.zoom);}auto bounds=D2D1::RectF(x,y,x+w,y+h);
        brush->SetColor(D2D1::ColorF(0x171a1f));t->FillRectangle(D2D1::RectF(x+5,y+7,x+w+5,y+h+7),brush.Get());
        t->PushAxisAlignedClip(bounds,D2D1_ANTIALIAS_MODE_ALIASED);brush->SetColor(D2D1::ColorF(0xe0e3e7));t->FillRectangle(bounds,brush.Get());
        int tile=app.u(12);int left=std::max({0,int(dirty.left),int(std::floor(x))}),top=std::max({0,int(dirty.top),int(std::floor(y))}),right=std::min({int(r.right),int(dirty.right),int(std::ceil(x+w))}),bottom=std::min({int(r.bottom),int(dirty.bottom),int(std::ceil(y+h))});
        brush->SetColor(D2D1::ColorF(0xc6ccd3));for(int yy=(top/tile)*tile;yy<bottom;yy+=tile)for(int xx=(left/tile)*tile;xx<right;xx+=tile)if(((xx/tile)+(yy/tile))%2==0)t->FillRectangle(D2D1::RectF(float(xx),float(yy),float(xx+tile),float(yy+tile)),brush.Get());
        if(app.display){
            const auto viewport=D2D1::RectF(rulerInset,rulerInset,float(r.right),float(r.bottom));
            const auto repaint=D2D1::RectF(float(dirty.left),float(dirty.top),float(dirty.right),float(dirty.bottom));
            const auto sampling=app.zoom>=4?D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR:D2D1_BITMAP_INTERPOLATION_MODE_LINEAR;
            if(!app.bitmap.draw(t,*app.display,imageBounds,viewport,repaint,sampling)&&app.notice!=L"Cannot display all canvas pixels."){
                app.notice=L"Cannot display all canvas pixels.";
                title();
            }
        }
        t->PopAxisAlignedClip();brush->SetColor(D2D1::ColorF(0x59616d));t->DrawRectangle(bounds,brush.Get(),1);
        if(auto l=activePlacement();l&&!app.typeDraft&&app.tool!=CropTool&&!transformOverlayVisible()){
            float cx=float(ox+(l->x+l->width/2)*app.zoom),cy=float(oy+(l->y+l->height/2)*app.zoom);
            t->SetTransform(D2D1::Matrix3x2F::Rotation(float(l->rotation),D2D1::Point2F(cx,cy)));brush->SetColor(D2D1::ColorF(0x65adff));t->DrawRectangle(D2D1::RectF(float(ox+l->x*app.zoom),float(oy+l->y*app.zoom),float(ox+(l->x+l->width)*app.zoom),float(oy+(l->y+l->height)*app.zoom)),brush.Get(),1.5f);t->SetTransform(D2D1::Matrix3x2F::Identity());
        }
    }
    if(brush){drawLayoutGrid(t,brush.Get());drawPixelGrid(t,brush.Get(),dirty);drawUserGuides(t,brush.Get(),r);drawSnapLines(t,brush.Get());drawTransformHandles(t,brush.Get());drawPixelSelection(t,brush.Get());drawLassoDraft(t,brush.Get());drawCrop(t,brush.Get(),r);drawClonePreview(t);drawBrushCircle(t,brush.Get());drawSampleRing(t,brush.Get());drawGradient(t,brush.Get());drawCloneSource(t,brush.Get());drawTypeOverlay(t,brush.Get());}t->PopAxisAlignedClip();if(brush)drawRulers(t,brush.Get(),r);t->PopAxisAlignedClip();
    if(t->EndDraw()==D2DERR_RECREATE_TARGET){app.bitmap.Reset();app.target.Reset();InvalidateRect(app.canvas,nullptr,FALSE);}EndPaint(app.canvas,&ps);if(brushFollowMeasuring){brushFollowPaintPoint=app.brushPointer;brushFollowPaintTime=std::chrono::steady_clock::now();++brushFollowPaintSequence;}
}
static void finishOpacity(){
    if(!app.opacityBefore)return;
    Document before=std::move(*app.opacityBefore);app.opacityBefore.reset();
    if(app.doc.layers[app.doc.active].opacity!=before.layers[before.active].opacity)app.history.push(before,app.doc,Opacity);
    else app.doc.revision=before.revision;
    sync();
}
static void previewOpacity(double position,int notification){
    if(app.handleEdit)return;
    if(multipleLayers())return;
    if(!app.active())return;double opacity=std::clamp(position,0.,100.)/100.;
    bool changed=std::abs(app.active()->opacity-opacity)>.0001;
    if(changed){
        bool first=!app.opacityBefore;if(first){app.opacityBefore=app.doc;app.doc.revision=app.nextRevision++;}
        app.active()->opacity=opacity;requestRender(!first);title();
    }
    inspector.updating=true;SendMessage(ctl(Opacity),TBM_SETPOS,FALSE,int(std::lround(position)));InvalidateRect(ctl(Opacity),nullptr,FALSE);if(GetFocus()!=ctl(LayerOpacityPercent))set(LayerOpacityPercent,number(position));inspector.updating=false;
    if(notification!=TB_THUMBTRACK)finishOpacity();
}
static bool cancelBrushStroke();
static void finishDrag(){
    if(app.shapeDraft){cancelShape();return;}
    if(finishRetouch())return;
    finishBrushTip(false);
    finishColorSampling();
    KillTimer(app.canvas,96);app.brushFinishing=false;
    if(!app.dragging&&!app.panning&&!app.brushBefore&&!app.moveBefore)return;
    if(app.moveBefore){clearSnapLines();if(app.dragChanged)app.history.push(*app.moveBefore,app.doc,MoveTool);else app.doc=std::move(*app.moveBefore);app.moveBefore.reset();}
    if(app.brushBefore){
        try{if(auto end=app.brushInput.finish()){brushAt(app.lastX,app.lastY,end->x,end->y);app.lastX=end->x;app.lastY=end->y;}finishBrushCurve();}
        catch(...){cancelBrushStroke();throw;}
        if(app.dragChanged){if(maskSelected()){
            try {auto finished=finishMaskPainting(*app.active(),app.maskPaintBounds);app.doc.layers[app.doc.active]=std::move(finished);reuseMaskImageReductions(*app.brushBefore,app.doc);requestRender();}
            catch(...){endBrushReductionCache();app.doc=std::move(*app.brushBefore);app.brushBefore.reset();app.strokeCoverage.reset();app.brushEffectsCache={};app.brushCurveState.reset();clonePrepared.reset();app.lastBrushEndpoint=app.brushEndpointBefore;app.brushEndpointBefore.reset();app.dragging=app.brushFinishing=app.dragChanged=false;if(GetCapture()==app.canvas)ReleaseCapture();sync();requestRender();throw;}
        }else if(app.imageGridExpanded){try{app.doc.layers[app.doc.active]=finishImagePainting(*app.active(),app.imagePaintBounds,app.brushBefore->layers[app.brushBefore->active]);requestRender();}catch(...){endBrushReductionCache();app.doc=std::move(*app.brushBefore);app.brushBefore.reset();app.strokeCoverage.reset();app.brushEffectsCache={};app.brushCurveState.reset();app.imageGridExpanded=app.imageGridChanged=false;app.lastBrushEndpoint=app.brushEndpointBefore;app.brushEndpointBefore.reset();app.dragging=app.brushFinishing=app.dragChanged=false;if(GetCapture()==app.canvas)ReleaseCapture();sync();requestRender();throw;}}
        if(app.tool==CloneTool&&app.active())app.doc.layers[app.doc.active]=spatialblur::trimmed(*app.active(),app.brushBefore->layers[app.brushBefore->active],nullptr);app.history.push(*app.brushBefore,app.doc,app.tool);app.lastBrushEndpoint=BrushEndpoint{{app.lastX,app.lastY},app.active()->id,maskSelected()};app.lastBrushDocument=app.doc.id;}
        else {app.doc=std::move(*app.brushBefore);if(app.tool==CloneTool)requestRender();}app.brushBefore.reset();
    }endBrushReductionCache();app.strokeCoverage.reset();app.brushEffectsCache={};app.brushCurveState.reset();clonePrepared.reset();app.brushEndpointBefore.reset();app.imageGridExpanded=app.imageGridChanged=false;
    app.dragging=app.panning=false;if(GetCapture()==app.canvas)ReleaseCapture();sync();UpdateWindow(app.canvas);
}
static void advanceBrush(double seconds){
    if(!app.brushBefore||(!app.dragging&&!app.brushFinishing))return;
    if(auto p=app.brushInput.advance(seconds,app.brushFinishing)){
        brushAt(app.lastX,app.lastY,p->x,p->y);app.lastX=p->x;app.lastY=p->y;
    }
    if(app.brushFinishing&&!app.brushInput.finish())finishDrag();
}
static void brushFrame(){
    auto now=std::chrono::steady_clock::now();double seconds=std::chrono::duration<double>(now-app.brushFrameTime).count();
    app.brushFrameTime=now;advanceBrush(seconds);
}
static bool visibleImageBrushTarget(){
    if(app.tool!=BrushTool||maskSelected()||!app.active()||app.active()->isGroup||app.active()->adjustment)return true;
    for(const auto& e:layerEntries(app.doc))if(e.index==app.doc.active){if(e.visible)return true;break;}
    app.notice=L"Select a visible pixel layer to paint.";title();return false;
}
static void brushPrepare(double x,double y){
    if(!app.brushBefore){
        // Detach once for the entire stroke. The worker and undo history retain only
        // immutable pre-stroke pixels; no worker gets the mutable painting image.
        Document next=app.doc;Layer baseline=*app.active();bool equivalentUniformPatch=false;app.imageGridExpanded=app.imageGridChanged=false;if(app.tool==CloneTool){if(!clonePrepared)throw std::runtime_error("Clone sample is not ready.");next.layers[next.active]=clonePrepared->layer;baseline=next.layers[next.active];}if(maskSelected()){double r=app.brushDiameter/2.;SelectionBox area{int(std::floor(x-r)),int(std::floor(y-r)),int(std::ceil(x+r)),int(std::ceil(y+r))};auto prepared=prepareLazyMaskPainting(app.doc,area);equivalentUniformPatch=prepared.equivalentUniformPatch;baseline=next.layers[next.active]=std::move(prepared.layer);app.maskPaintBounds=prepared.originalBounds;next.layers[next.active].mask=std::make_shared<GrayImage>(*baseline.mask);}else {auto& layer=next.layers[next.active];if(app.tool==BrushTool&&!layer.image)layer.image=std::make_shared<Image>(std::max(1,int(std::lround(layer.width))),std::max(1,int(std::lround(layer.height))));else makeEditable(layer);if(app.tool==BrushTool)app.imagePaintBounds={0,0,layer.image->width,layer.image->height};}validate(next);
        app.maskGridChanged=maskSelected()&&!equivalentUniformPatch&&(app.active()->mask->width!=next.layers[next.active].mask->width||app.active()->mask->height!=next.layers[next.active].mask->height||!sameTransform(maskTransform(*app.active()),maskTransform(next.layers[next.active])));
        if(!app.display||app.displaySerial!=app.renderSerial||app.display->width!=app.doc.width||app.display->height!=app.doc.height){app.display=std::make_shared<Image>(displayedPixels());app.bitmap.Reset();}
        app.renderer->cancelPending();app.renderFloor=++app.renderSerial;
        // Reuse the already displayed immutable effect image before editing the
        // detached raster. The first changed dab then only updates its patch.
        if(app.tool==BrushTool&&!maskSelected()&&baseline.image&&baseline.effects&&baseline.effects->visible()){
            if(updateBrushEffects(app.brushEffectsCache,baseline,{0,0,baseline.image->width,baseline.image->height},app.doc.revision)){
                app.brushEffectsCache.source=next.layers[next.active].image;
                app.brushEffectsCache.revision=app.nextRevision;
            }
        }
        app.strokeCoverage.emplace(baseline,app.brushOpacity,app.brushHardness);app.strokeCoverage->selection=app.doc.pixelSelection;app.strokeCoverage->canvasWidth=app.doc.width;app.strokeCoverage->canvasHeight=app.doc.height;app.strokeCoverage->fixedMaskGrid=maskSelected();app.strokeCoverage->clipsCanvas=true;
        if(app.tool==CloneTool)applyCloneSample(*app.strokeCoverage,clonePrepared);
        beginBrushReductionCache(*app.active(),next.layers[next.active],maskSelected(),app.doc.revision,maskSelected()?app.doc.revision:app.nextRevision);
        app.brushBefore=app.doc;app.doc=std::move(next);
    }
 }
static void brushEnsureArea(const std::vector<BrushSegment>& segments){
    bool mask=maskSelected();if((mask?(app.tool!=BrushTool&&app.tool!=EraseTool):app.tool!=BrushTool)||!app.strokeCoverage||segments.empty())return;
    double left=1e30,top=1e30,right=-1e30,bottom=-1e30,r=app.brushDiameter/2.;
    for(auto& segment:segments)for(auto p:{segment.a,segment.b}){left=std::min(left,p.x-r);top=std::min(top,p.y-r);right=std::max(right,p.x+r);bottom=std::max(bottom,p.y+r);}
    left=std::max(0.,left);top=std::max(0.,top);right=std::min(double(app.doc.width),right);bottom=std::min(double(app.doc.height),bottom);if(right<=left||bottom<=top)return;
    auto& layer=*app.active();auto mapping=mask?maskTransform(layer):layer;int w=mask?layer.mask->width:layer.image->width,h=mask?layer.mask->height:layer.image->height;auto need=gradientAreaBounds(mapping,w,h,left,top,right,bottom);--need.left;--need.top;++need.right;++need.bottom;
    // At extreme downscales the whole canvas can exceed the representable
    // virtual grid even though this small brush region is perfectly valid.
    try{need=pixelmove::intersection(need,gradientBounds(mapping,w,h,app.doc.width,app.doc.height));}catch(const std::runtime_error&){}
    if(mask){if(need.left>=0&&need.top>=0&&need.right<=w&&need.bottom<=h)return;auto revision=app.brushBefore?app.brushBefore->revision:app.doc.revision;updateBrushReductionRegions(layer,true,app.strokeCoverage->dirtyBands,revision);auto old=layer.mask;auto bounds=app.maskPaintBounds;if(growMaskPainting(app.doc,layer,*app.strokeCoverage,app.maskPaintBounds,need)){relocateBrushMaskReduction(old,layer.mask,app.maskPaintBounds.left-bounds.left,app.maskPaintBounds.top-bounds.top,revision,app.strokeCoverage->maskOutside);app.maskGridChanged=true;}return;}
    Layer before=layer;auto oldBounds=app.imagePaintBounds;
    if(growImagePainting(app.doc,layer,*app.strokeCoverage,app.imagePaintBounds,need)){
        int dx=app.imagePaintBounds.left-oldBounds.left,dy=app.imagePaintBounds.top-oldBounds.top;
        growBrushEffects(app.brushEffectsCache,before,layer,dx,dy);app.imageGridExpanded=true;app.imageGridChanged=true;
    }
}
static PixelRect brushApply(double x0,double y0,double x1,double y1){
    auto& l=*app.active();bool mask=maskSelected();auto changed=mask?strokeMask(l,x0,y0,x1,y1,app.brushDiameter/2.,app.maskPaintWhite?255:0,&*app.strokeCoverage):stroke(l,x0,y0,x1,y1,app.brushDiameter/2.,solid(GetRValue(app.color),GetGValue(app.color),GetBValue(app.color)),app.tool==EraseTool,&*app.strokeCoverage);
    if(!changed.empty()){if(mask)app.maskPaintBounds=pixelmove::unite(app.maskPaintBounds,changed);else if(app.imageGridExpanded)app.imagePaintBounds=pixelmove::unite(app.imagePaintBounds,changed);if(!app.dragChanged){app.doc.revision=app.nextRevision++;app.dragChanged=true;title();}}return changed;
}
static void brushRefresh(PixelRect changed,uint8_t background){
    if(changed.empty())return;auto& l=*app.active();bool mask=maskSelected();
    // During a mask stroke image assets stay immutable. Reuse the entering
    // document revision for image-reduction caches; the mask's own content
    // version still invalidates its reduced coverage after every edit.
    std::optional<Document> maskFrame;if(mask&&app.brushBefore){maskFrame=app.doc;maskFrame->revision=app.brushBefore->revision;}const Document& paintDocument=maskFrame?*maskFrame:app.doc;
    auto updateReductions=[&](bool gray){if(app.strokeCoverage&&!app.strokeCoverage->dirtyBands.empty())updateBrushReductionRegions(l,gray,app.strokeCoverage->dirtyBands,gray?paintDocument.revision:app.doc.revision);else if(gray)updateBrushMaskDownsample(l.mask,changed,paintDocument.revision);else updateBrushDownsample(l.image,changed,app.doc.revision);};
    if(mask&&!app.maskGridChanged)updateReductions(true);
    if(!mask&&!app.imageGridChanged&&(!l.effects||!l.effects->visible()))updateReductions(false);
    bool imageGridChanged=app.imageGridChanged,maskGridChanged=app.maskGridChanged;
    if(app.maskGridChanged){int index=maskAloneIndex();app.display=std::make_shared<Image>(index>=0?maskPreview(paintDocument,index):composite(paintDocument));app.bitmap.Reset();app.maskGridChanged=false;}
    if(imageGridChanged){app.bitmap.Reset();app.imageGridChanged=false;}
    auto region=adjustmentDirtyRegion(app.doc,canvasRegion(l,changed,app.doc.width,app.doc.height,mask));if(mask&&(l.maskPlacement||maskAloneIndex()>=0)&&background!=maskBackground(*l.mask))region={0,0,app.doc.width,app.doc.height};
    // After a grid translation, changed can include a restored tail expressed
    // in the old grid. Recompose once into the existing canvas buffer instead
    // of computing a complete image and then compositing it a second time.
    if(imageGridChanged)region={0,0,app.doc.width,app.doc.height};
    if(maskAloneIndex()>=0)maskPreviewRegion(paintDocument,paintDocument.active,*app.display,region);else if(!mask&&updateBrushEffects(app.brushEffectsCache,l,changed,app.doc.revision)){auto preview=app.doc;preview.layers[preview.active]=app.brushEffectsCache.proxy;compositeRegion(preview,*app.display,region);}else compositeRegion(paintDocument,*app.display,region);app.displaySerial=app.renderSerial;
    app.bitmap.update(*app.display,region);
    if(maskGridChanged||imageGridChanged||!app.bitmap)InvalidateRect(app.canvas,nullptr,FALSE);
    else if(!region.empty()){double ox,oy;canvasOrigin(ox,oy);RECT dirty{LONG(std::floor(ox+region.left*app.zoom))-2,LONG(std::floor(oy+region.top*app.zoom))-2,LONG(std::ceil(ox+region.right*app.zoom))+2,LONG(std::ceil(oy+region.bottom*app.zoom))+2};InvalidateRect(app.canvas,&dirty,FALSE);}
    if(app.strokeCoverage)app.strokeCoverage->dirtyBands.clear();
    uint64_t now=GetTickCount64();if(now-app.lastPaintTime>=16){UpdateWindow(app.canvas);app.lastPaintTime=now;}
}
static uint8_t brushCurrentBackground(){auto& l=*app.active();return maskSelected()&&(l.maskPlacement||maskAloneIndex()>=0)?maskBackground(*l.mask):0;}
static void brushAt(double x0,double y0,double x1,double y1){
    if(!app.brushBefore){brushPrepare(x0,y0);app.brushCurveState.reset();app.brushCurveState.append({x0,y0});auto background=brushCurrentBackground();brushEnsureArea({{{x0,y0},{x0,y0}}});brushRefresh(brushApply(x0,y0,x0,y0),background);}
    auto& curve=app.brushCurveState;if(curve.samples.empty())curve.append({x0,y0});auto last=curve.samples.back();
    if(last.x==x1&&last.y==y1)return;
    auto background=brushCurrentBackground();PixelRect changed{};if(curve.samples.size()>=2)changed=app.strokeCoverage->restoreTail(*app.active(),maskSelected());
    if(!curve.append({x1,y1})){brushRefresh(changed,background);return;}
    auto settled=curve.settled();auto n=curve.samples.size();auto from=curve.samples[n-2],to=curve.samples[n-1];auto needed=settled;needed.push_back({from,to});bool mask=maskSelected();auto oldBounds=mask?app.maskPaintBounds:app.imagePaintBounds;brushEnsureArea(needed);
    if(!changed.empty()&&(mask||app.tool==BrushTool)){auto bounds=mask?app.maskPaintBounds:app.imagePaintBounds;int dx=bounds.left-oldBounds.left,dy=bounds.top-oldBounds.top;changed={changed.left+dx,changed.top+dy,changed.right+dx,changed.bottom+dy};}
    for(auto seg:settled)changed=pixelmove::unite(changed,brushApply(seg.a.x,seg.a.y,seg.b.x,seg.b.y));
    app.strokeCoverage->beginTail();changed=pixelmove::unite(changed,brushApply(from.x,from.y,to.x,to.y));app.strokeCoverage->capturingTail=false;brushRefresh(changed,background);
}
static void finishBrushCurve(){
    auto& curve=app.brushCurveState;if(!app.strokeCoverage||curve.samples.size()<2)return;auto background=brushCurrentBackground();
    bool mask=maskSelected();auto changed=app.strokeCoverage->restoreTail(*app.active(),mask);auto final=curve.final();auto oldBounds=mask?app.maskPaintBounds:app.imagePaintBounds;brushEnsureArea(final);if(!changed.empty()&&(mask||app.tool==BrushTool)){auto bounds=mask?app.maskPaintBounds:app.imagePaintBounds;int dx=bounds.left-oldBounds.left,dy=bounds.top-oldBounds.top;changed={changed.left+dx,changed.top+dy,changed.right+dx,changed.bottom+dy};}for(auto seg:final)changed=pixelmove::unite(changed,brushApply(seg.a.x,seg.a.y,seg.b.x,seg.b.y));brushRefresh(changed,background);curve.reset();
}
static bool cancelBrushStroke(){
    if(!app.brushBefore||retouch)return false;endBrushReductionCache();KillTimer(app.canvas,96);app.brushFinishing=false;app.doc=std::move(*app.brushBefore);app.brushBefore.reset();app.strokeCoverage.reset();app.brushEffectsCache={};app.brushCurveState.reset();clonePrepared.reset();app.imageGridExpanded=app.imageGridChanged=false;app.lastBrushEndpoint=app.brushEndpointBefore;app.brushEndpointBefore.reset();app.dragChanged=false;app.dragging=false;if(GetCapture()==app.canvas)ReleaseCapture();app.display.reset();app.bitmap.Reset();sync();requestRender();return true;
}
static LRESULT CALLBACK CanvasProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    try{
        if(app.smoke&&(app.pixelMove||retouch||retouchPending||app.brushBefore)&&(m==WM_CAPTURECHANGED||m==WM_KILLFOCUS||m==WM_CANCELMODE||m==WM_LBUTTONUP)){
            wchar_t otherClass[128]{},foregroundClass[128]{};GetClassName(HWND(m==WM_KILLFOCUS?wp:lp),otherClass,128);GetClassName(GetForegroundWindow(),foregroundClass,128);
            std::ofstream trace(app.smokePath.wstring()+L".input-events.txt",std::ios::app);trace<<"tool="<<app.tool<<" event="<<m<<" wp="<<wp<<" lp="<<lp<<" other="<<utf8(otherClass)<<" foreground="<<utf8(foregroundClass)<<" capture="<<GetCapture()<<" canvas="<<app.canvas<<" retouch="<<bool(retouch)<<" pending="<<bool(retouchPending)<<" pixel="<<bool(app.pixelMove)<<"\n";
        }
        if(retouch&&(m==WM_CAPTURECHANGED||m==WM_CANCELMODE||m==WM_KILLFOCUS||m==WM_LBUTTONUP))retouchLastInputEvent=m;
        if(retouchBusyInput(m,wp,lp))return 0;
        switch(m){
        case WM_NOTIFY:case WM_COMMAND:case WM_DRAWITEM:case WM_CTLCOLORBTN:return SendMessage(app.window,m,wp,lp);
        case WM_ERASEBKGND:return 1;
        case WM_PAINT:paintCanvas();return 0;
        case WM_TIMER:if(wp==TypeCaretTimer){typeUI.caretOn=!typeUI.caretOn;InvalidateRect(w,nullptr,FALSE);return 0;}if(wp==MarqueeScrollTimer){stepMarqueeAutoscroll();return 0;}if(wp==98){gradientTick();return 0;}if(wp==95){InvalidateRect(w,nullptr,FALSE);return 0;}if(wp==96){brushFrame();return 0;}break;
        case WM_SIZE:if(app.target){auto size=app.target->GetPixelSize();if(size.width!=LOWORD(lp)||size.height!=HIWORD(lp))app.target->Resize(D2D1::SizeU(LOWORD(lp),HIWORD(lp)));}InvalidateRect(w,nullptr,FALSE);return 0;
        case WM_SETCURSOR:{POINT p{};GetCursorPos(&p);ScreenToClient(w,&p);if(navigation.gesture!=NavigationUI::None&&navigationCursor())return TRUE;if(!crop.drag&&(app.guideEdit||rulerRegion(p)!=RulerRegion::None)&&guideCursor(p))return TRUE;if(navigationCursor()||floatingPickerCursor()||typeCursor(p)||gradientCursor(p)||handleCursor(p)||cropCursor(p))return TRUE;SetCursor(currentBrushCircle()?nullptr:LoadCursor(nullptr,app.tool==MoveTool?IDC_SIZEALL:IDC_CROSS));return TRUE;}
        case WM_MOUSELEAVE:if(marquee.lassoDraft){marquee.lassoDraft->cursor.reset();InvalidateRect(w,nullptr,FALSE);}app.brushHover=false;refreshBrushPointer();return 0;
        case WM_RBUTTONDOWN:if(rangeEdit)return 0;if(app.brushFinishing)finishDrag();beginBrushTip({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},(GetKeyState(VK_SHIFT)&0x8000)!=0);return 0;
        case WM_RBUTTONUP:if(app.brushTipDrag){updateBrushTip({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},(GetKeyState(VK_SHIFT)&0x8000)!=0);finishBrushTip(false,true);}return 0;
        case WM_MBUTTONDOWN:beginNavigation({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},true);return 0;
        case WM_LBUTTONDOWN:{if(app.effectSelection){app.effectSelection.reset();sync();}if(rulerRegion({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)})!=RulerRegion::None){beginGuideAt({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(beginNavigation({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;if(app.brushTipDrag)return 0;trackBrushPointer({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});if(app.brushFinishing)finishDrag();finishVisibility();finishOpacity();SetFocus(w);if(rangeEdit){sampleRange({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(floatingPickerActive()){beginColorSampling({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(typeMouseDown({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;if(cloneMouseDown({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;if(palettePicking()){beginColorSampling({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(retouchMouseDown({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;if(app.tool==ShapeTool){beginShape({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(app.tool==GradientTool){beginGradient({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(beginHandleDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;if(beginPixelDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;if(app.tool==WandTool){beginWand({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(app.tool==LassoTool){beginLasso({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(app.tool==MarqueeTool){beginMarquee({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(app.doc.pixelSelection&&app.doc.pixelSelection->empty()&&(app.tool==BrushTool||app.tool==EraseTool)){app.notice=L"Empty selection: deselect to paint.";title();return 0;}if(app.tool==CropTool){beginCropDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(multipleLayers()&&app.tool!=MoveTool){app.notice=L"Select one layer for this operation.";title();return 0;}if(!app.active())return 0;if(app.active()->adjustment&&!maskSelected()&&app.tool!=MoveTool){app.notice=L"Edit the adjustment settings or paint its mask.";title();return 0;}if(!visibleImageBrushTarget())return 0;if(maskSelected()&&app.tool!=MoveTool){bool visible=false;for(const auto& e:layerEntries(app.doc))if(e.index==app.doc.active)visible=e.visible;if(!app.active()->maskEnabled||!visible||app.tool!=BrushTool){app.notice=L"Use the brush on a visible, enabled mask. X swaps black / white.";title();return 0;}}if(app.tool==MoveTool||(app.active()->isGroup&&!maskSelected())){auto box=activePlacement();if(app.tool!=MoveTool||!box){app.notice=L"Select a child layer to paint, or a folder with visible pixels to transform.";title();return 0;}app.moveBefore=app.doc;app.dragBox=*box;}app.dragging=true;app.dragChanged=false;documentPoint(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),app.downX,app.downY);app.lastX=app.downX;app.lastY=app.downY;SetCapture(w);
            if(app.tool!=MoveTool){
                app.brushOpacity=brushOpacityFromField();set(BrushOpacity,std::to_wstring(int(std::lround(app.brushOpacity*100))));int radius=GetDlgItemInt(app.window,BrushSize,nullptr,FALSE);app.brushDiameter=std::clamp(radius,1,2000);
                app.brushSmoothing=std::clamp(int(GetDlgItemInt(app.window,BrushSmoothing,nullptr,FALSE)),0,100);set(BrushSmoothing,std::to_wstring(int(app.brushSmoothing)));
                app.brushHardness=brushHardnessFromField();set(BrushHardness,std::to_wstring(int(std::lround(app.brushHardness*100))));
                refreshBrushPointer();
                bool shift=(GetKeyState(VK_SHIFT)&0x8000)!=0;BrushPoint click{app.downX,app.downY},from=click;
                app.brushEndpointBefore=app.lastBrushEndpoint;
                if(shift&&app.lastBrushDocument==app.doc.id)if(auto prior=shiftBrushStart(app.lastBrushEndpoint,app.active()->id,maskSelected()))from=*prior;
                app.brushInput.begin(from,click,shift,app.tool==CloneTool?0:app.brushSmoothing,app.zoom/app.dpi);app.lastX=from.x;app.lastY=from.y;
                brushAt(from.x,from.y,from.x,from.y);
                if(from.x!=click.x||from.y!=click.y)if(auto p=app.brushInput.smooth(click)){brushAt(from.x,from.y,p->x,p->y);app.lastX=p->x;app.lastY=p->y;}
                if(app.tool!=CloneTool&&app.brushSmoothing>0){app.brushFrameTime=std::chrono::steady_clock::now();if(!SetTimer(w,96,16,nullptr))throw std::runtime_error("Cannot start brush smoothing timer.");}
            }return 0;}
        case WM_MOUSEMOVE:{
            if(!navigationPanning()&&typeMouseMove({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;
            if(moveNavigation({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;
            if(app.shapeDraft){if(wp&MK_LBUTTON)updateShape({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(gradient&&gradient->handle>=0){if(wp&MK_LBUTTON)moveGradient({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(app.guideEdit){if(wp&MK_LBUTTON)updateGuideDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(GetCapture()!=w&&rulerRegion({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)})!=RulerRegion::None){app.brushHover=false;refreshBrushPointer();guideCursor({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(app.handleEdit&&app.handleEdit->drag){POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};if(wp&MK_LBUTTON){double x,y;documentPoint(p.x,p.y,x,y);updateHandleDrag({x,y});}trackBrushPointer(p);handleCursor(p);return 0;}
            if(app.pixelMove){if(wp&MK_LBUTTON)updatePixelDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(marquee.lassoDraft&&!app.panning){moveLasso({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(marquee.drag){if(wp&MK_LBUTTON){updateMarquee({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});updateMarqueeAutoscroll();}return 0;}
            if(crop.drag){POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};if(wp&MK_LBUTTON)moveCropDrag(p);cropCursor(p);return 0;}
            if(app.brushTipDrag){updateBrushTip({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},(GetKeyState(VK_SHIFT)&0x8000)!=0);return 0;}
            trackBrushPointer({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});
            if(app.samplingColor){sampleColorPoint({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(app.panning){app.panX=app.panInitialX+GET_X_LPARAM(lp)-app.panStart.x;app.panY=app.panInitialY+GET_Y_LPARAM(lp)-app.panStart.y;InvalidateRect(w,nullptr,FALSE);return 0;}
            if(retouchMouseMove({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;
            if(!app.dragging||!app.active())return 0;double dx,dy;documentPoint(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),dx,dy);
            if(app.tool==MoveTool){updateLegacyMove(dx,dy);
            }
            else {if(app.brushInput.smoothing>0&&std::chrono::steady_clock::now()-app.brushFrameTime>=std::chrono::milliseconds(16))brushFrame();auto p=app.brushInput.move({dx,dy},(GetKeyState(VK_SHIFT)&0x8000)!=0);if(!p)return 0;dx=p->x;dy=p->y;brushAt(app.lastX,app.lastY,dx,dy);}
            app.lastX=dx;app.lastY=dy;if(app.tool==MoveTool)InvalidateRect(w,nullptr,FALSE);return 0;}
        case WM_LBUTTONDBLCLK:if(app.tool==TypeTool&&!floatingPickerActive()&&!navigation.space){typeMouseDown({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},true);return 0;}if(app.effectSelection){app.effectSelection.reset();sync();}if(floatingPickerActive()){SendMessage(w,WM_LBUTTONDOWN,wp,lp);return 0;}if(navigationTool()||navigation.space){beginNavigation({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(app.tool==GradientTool){SendMessage(w,WM_LBUTTONDOWN,wp,lp);return 0;}if(rangeEdit){sampleRange({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(app.tool==GradientTool){beginGradient({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(beginHandleDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;if(beginPixelDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;if(app.tool==WandTool){beginWand({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}if(app.tool==LassoTool){beginLasso({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},true);return 0;}SendMessage(w,WM_LBUTTONDOWN,wp,lp);return 0;
        case WM_LBUTTONUP:
            if(releaseNavigation({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;
            if(typeMouseUp({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;
            if(app.shapeDraft){finishShape({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(retouch){trackBrushPointer({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});retouchMouseMove({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});finishRetouch();return 0;}
            if(gradient&&gradient->handle>=0){releaseGradient({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(app.guideEdit){finishGuideDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(app.handleEdit&&app.handleEdit->drag){finishHandleDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(app.moveBefore){double x,y;documentPoint(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),x,y);updateLegacyMove(x,y);}
            if(app.pixelMove){finishPixelDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(app.tool==WandTool&&marquee.drag){finishWand({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(marquee.lassoDraft){releaseLasso({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(marquee.drag){finishMarquee({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(crop.drag){POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};moveCropDrag(p);endCropDrag();if(!cropCursor(p))SetCursor(LoadCursor(nullptr,IDC_CROSS));return 0;}
            if(app.brushTipDrag)return 0;
            trackBrushPointer({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});
            if(app.samplingColor)sampleColorPoint({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});finishColorSampling();
            if(app.brushBefore&&app.dragging&&app.brushInput.smoothing>0){
                double dx,dy;documentPoint(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),dx,dy);app.brushInput.move({dx,dy},(GetKeyState(VK_SHIFT)&0x8000)!=0);
                if(app.brushInput.finish()){app.brushFinishing=true;app.dragging=false;app.brushFrameTime=std::chrono::steady_clock::now();if(GetCapture()==w)ReleaseCapture();return 0;}
            }
            finishDrag();return 0;
        case WM_CAPTURECHANGED:typeCaptureLost();endNavigation();cancelShape();if(gradient&&gradient->handle>=0)finishGradient(true);cancelGuideDrag();if(app.handleEdit&&app.handleEdit->drag)finishHandleEdit(true);cancelPixelDrag();selectionCaptureLost();endCropDrag();if(app.brushFinishing)return 0;finishDrag();return 0;
        case WM_MBUTTONUP:if(releaseNavigation({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},true))return 0;return 0;
        case WM_CANCELMODE:endNavigation(true);if(m==WM_CANCELMODE){cancelShape();finishRetouch(true);if(gradient&&gradient->handle>=0)finishGradient(true);cancelGuideDrag();}if(m==WM_CANCELMODE&&app.handleEdit&&app.handleEdit->drag)finishHandleEdit(true);cancelPixelDrag();selectionCaptureLost();endCropDrag();finishColorSampling();finishDrag();refreshBrushPointer();return 0;
        case WM_KILLFOCUS:endNavigation(true);cancelShape();if(gradient&&gradient->handle>=0)finishGradient(true);cancelGuideDrag();if(app.handleEdit&&app.handleEdit->drag)finishHandleEdit(true);cancelPixelDrag();selectionCaptureLost();endCropDrag();finishColorSampling();finishDrag();app.brushHover=false;refreshBrushPointer();return 0;
        case WM_MOUSEWHEEL:{if(navigation.gesture!=NavigationUI::None)return 0;if(app.shapeDraft||app.guideEdit)return 0;if(app.handleEdit&&app.handleEdit->drag||app.pixelMove||app.pixelMoveBusy||crop.drag||marquee.drag||marquee.lassoPressed)return 0;finishBrushTip(false);POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(w,&p);zoomAt(std::pow(1.15,GET_WHEEL_DELTA_WPARAM(wp)/120.),p.x,p.y);refreshBrushPointer();return 0;}
        }
    }catch(const std::exception& e){finishRetouch(true);finishGradient(true);cancelGuideDrag();finishHandleEdit(true);cancelPixelDrag();cancelMarquee();if(!cancelBrushStroke())finishDrag();error(e);}return DefWindowProc(w,m,wp,lp);
}
static HMENU menu(){
    HMENU root=CreateMenu();auto add=[&](const wchar_t* name,std::initializer_list<std::pair<int,const wchar_t*>> items){HMENU sub=CreatePopupMenu();for(auto i:items)AppendMenu(sub,i.first?MF_STRING:MF_SEPARATOR,i.first,tr(i.second));AppendMenu(root,MF_POPUP,UINT_PTR(sub),tr(name));};
    add(L"&File",{{New,L"&New...\tCtrl+N"},{Open,L"&Open image / project...\tCtrl+O"},{Import,L"&Import layer...\tCtrl+Shift+O"},{0,L""},{Save,L"&Save project\tCtrl+S"},{SaveAs,L"Save project &as...\tCtrl+Shift+S"},{PreviewSavedProject,L"Preview saved project..."},{Export,L"Export &PNG...\tCtrl+Shift+E"},{ExportJPEG,L"Export JPEG..."},{0,L""},{CloseProject,L"Close Project"},{Exit,L"E&xit"}});
    {auto recent=CreatePopupMenu();populateRecentMenu(recent);InsertMenu(GetSubMenu(root,0),2,MF_BYPOSITION|MF_POPUP,UINT_PTR(recent),tr(L"Open Recent"));}
    add(L"&Edit",{{Undo,L"&Undo\tCtrl+Z"},{Redo,L"&Redo\tCtrl+Y"},{0,L""},{CutClipboard,L"Cut"},{CopyClipboard,L"Copy"},{CopyMergedClipboard,L"Copy Merged"},{PasteClipboard,L"Paste"},{0,L""},{ContentAwareFill,L"Content-Aware Fill..."},{0,L""},{KeyboardShortcuts,L"Keyboard shortcuts"}});
    add(L"&Layer",{{NewLevelsAdjustment,L"New Levels Adjustment"},{NewCurvesAdjustment,L"New Curves Adjustment"},{NewHueAdjustment,L"New Hue/Saturation Adjustment"},{NewExposureAdjustment,L"New Exposure Adjustment"},{NewInvertAdjustment,L"New Invert Adjustment"},{NewBlackWhiteAdjustment,L"New Black & White Adjustment"},{NewColorBalanceAdjustment,L"New Color Balance Adjustment"},{NewGradientMapAdjustment,L"New Gradient Map Adjustment"},{NewGrainAdjustment,L"New Grain Adjustment"},{NewNoiseAdjustment,L"New Add Noise Adjustment"},{NewGaussianAdjustment,L"New Gaussian Blur Adjustment"},{NewMotionAdjustment,L"New Motion Blur Adjustment"},{EditAdjustment,L"Edit Adjustment..."},{0,L""},{NewLayer,L"&New transparent layer\tCtrl+Shift+N"},{NewPaintLayer,L"New paint layer\tCtrl+Shift+B"},{Duplicate,L"&Duplicate\tCtrl+J"},{RenameLayer,L"Rename Layer…"},{LayerViaCopy,L"Layer via Copy"},{DeleteLayer,L"&Delete\tDelete"},{Visibility,L"Show / hide"},{LayerUp,L"Move up"},{LayerDown,L"Move down"},{0,L""},{NewGroup,L"New folder"},{GroupActive,L"Group active layer\tCtrl+G"},{Ungroup,L"Ungroup\tCtrl+Shift+G"},{MoveInto,L"Move into folder..."},{MoveOut,L"Move out of folder"},{ToggleGroup,L"Expand / collapse folder"},{0,L""},{TransformControls,L"Free Transform"},{FlipX,L"Flip horizontally"},{FlipY,L"Flip vertically"},{Rotate,L"Rotate 90 degrees"},{Fill,L"Fill with current color"},{0,L""},{AddLayerMask,L"Add layer mask"},{AddRevealMask,L"Add reveal-all mask"},{AddHideMask,L"Add hide-all mask"},{RevealSelectionMask,L"Reveal Selection"},{HideSelectionMask,L"Hide Selection"},{SelectMask,L"Edit mask"},{SelectPixels,L"Edit layer pixels"},{ToggleMask,L"Enable / disable mask"},{ToggleMaskLink,L"Link layer and mask"},{DeleteMask,L"Delete mask"},{0,L""},{ToggleClipping,L"Create clipping mask\tCtrl+Alt+G"},{MergeLayers,L"Merge down\tCtrl+E"}});
    {auto effects=CreatePopupMenu();for(int i=0;i<6;++i)AppendMenu(effects,MF_STRING,EffectStroke+i,tr(effectTitle(EffectKind(i))));AppendMenu(effects,MF_SEPARATOR,0,nullptr);AppendMenu(effects,MF_STRING,ClearLayerEffects,tr(L"Clear layer effects"));InsertMenu(GetSubMenu(root,2),13,MF_BYPOSITION|MF_POPUP,UINT_PTR(effects),tr(L"Layer Effects"));}
    add(L"&Adjust",{{Levels,L"Levels"},{Curves,L"Curves"},{HueSaturation,L"Hue/Saturation"},{BlackWhite,L"Black & White"},{ColorBalance,L"Color Balance"},{ExposureAdjust,L"Exposure"},{GradientMap,L"Gradient Map"},{Grain,L"Grain"},{0,L""},{Invert,L"Invert colors\tCtrl+I"},{Brighten,L"Exposure +0.25"},{Darken,L"Exposure -0.25"},{0,L""},{CanvasSize,L"Canvas Size...\tCtrl+Alt+C"},{ImageSize,L"Image Size...\tCtrl+Alt+I"},{TrimCanvas,L"Trim..."},{0,L""},{CanvasClockwise,L"Rotate Canvas 90° Clockwise"},{CanvasCounterclockwise,L"Rotate Canvas 90° Counterclockwise"},{CanvasFlipHorizontal,L"Flip Canvas Horizontal"},{CanvasFlipVertical,L"Flip Canvas Vertical"}});
    add(L"&Select",{{SelectSubject,L"Select Subject"},{0,L""},{TypeTool,L"Type tool"},{EditText,L"Edit Text"},{ShapeTool,L"Shape tool"},{HealingTool,L"Spot Healing"},{SmearTool,L"Smear"},{CloneTool,L"Clone Stamp"},{GradientTool,L"Gradient tool"},{MarqueeTool,L"Marquee tool"},{LassoTool,L"Lasso tool"},{WandTool,L"Magic Wand"},{ColorRange,L"Color Range"},{PixelSelectAll,L"Select All"},{PixelDeselect,L"Deselect"},{PixelInverse,L"Inverse Selection"},{0,L""},{ExpandSelection,L"Expand Selection"},{ContractSelection,L"Contract Selection"},{FeatherSelection,L"Feather Selection"},{0,L""},{LoadLayerSelection,L"Layer's Pixels"},{LoadMaskSelection,L"Mask's Black Areas"},{0,L""},{Fill,L"Fill with Foreground"},{FillBackground,L"Fill with Background"},{ClearSelectedPixels,L"Clear selected pixels"}});
    add(L"Fil&ter",{{RemoveSubjectBackground,L"Remove Background"},{0,L""},{CameraRaw,L"Camera Raw Filter"},{0,L""},{GaussianBlur,L"Gaussian Blur"},{MotionBlur,L"Motion Blur"},{TonalContrast,L"Tonal Contrast"},{Dither,L"Dither"},{BloomGlow,L"Bloom / Glow"},{0,L""},{AddNoise,L"Add Noise"},{Vignette,L"Vignette"},{LensCorrection,L"Lens Correction"}});
    add(L"&View",{{CommandPalette,L"Command Palette"},{CanvasOnly,L"Canvas Only"},{ShowPixelGrid,L"Pixel Grid (800% and above)"},{0,L""},{Fit,L"Fit canvas\tCtrl+0"},{Actual,L"100%\tCtrl+1"},{ZoomIn,L"Zoom in"},{ZoomOut,L"Zoom out"},{0,L""},{ShowMaskAlone,L"Show Layer Mask Alone"},{ReturnComposite,L"Show image"},{0,L""},{EyedropperTool,L"Eyedropper tool"},{Color,L"Foreground color"},{BackgroundColor,L"Background color"},{SwapColors,L"Swap foreground / background"},{DefaultColors,L"Default colors"},{ToggleSampleRing,L"Sample Ring"}});
    AppendMenu(GetSubMenu(root,6),MF_STRING,ShowTransformControls,tr(L"Show Transform Controls"));
    AppendMenu(GetSubMenu(root,6),MF_STRING,ToggleAutoSelect,tr(L"Auto Select"));
    AppendMenu(GetSubMenu(root,6),MF_SEPARATOR,0,nullptr);AppendMenu(GetSubMenu(root,6),MF_STRING,ToggleTransformSnap,tr(L"Snap"));auto snapTo=CreatePopupMenu();AppendMenu(snapTo,MF_STRING,SnapToLayers,tr(L"Layers"));AppendMenu(snapTo,MF_STRING,SnapToBounds,tr(L"Document Bounds"));AppendMenu(snapTo,MF_STRING,SnapToGuides,tr(L"Guides"));AppendMenu(snapTo,MF_STRING,SnapToGrid,tr(L"Grid"));AppendMenu(GetSubMenu(root,6),MF_POPUP,UINT_PTR(snapTo),tr(L"Snap To"));
    AppendMenu(GetSubMenu(root,6),MF_SEPARATOR,0,nullptr);for(auto item:{std::pair<int,const wchar_t*>{ShowRulers,L"Show Rulers"},{ShowGuides,L"Show Guides"},{LockGuides,L"Lock Guides"},{ClearGuides,L"Clear Guides"}})AppendMenu(GetSubMenu(root,6),MF_STRING,item.first,tr(item.second));
    AppendMenu(GetSubMenu(root,6),MF_STRING,ShowGrid,tr(L"Show Grid"));AppendMenu(GetSubMenu(root,6),MF_STRING,GridSettings,tr(L"Grid Settings"));
    add(L"&Language",{{LanguageEnglish,L"English"},{LanguageChinese,L"简体中文"}});
    CheckMenuRadioItem(GetSubMenu(root,7),LanguageEnglish,LanguageChinese,language()==Language::English?LanguageEnglish:LanguageChinese,MF_BYCOMMAND);
    add(L"&Help",{{About,L"About / preview limitations"}});darkmenu::apply(root,true);refreshShortcutMenus(root);return root;
}
static void changeLanguage(Language value){
    if(language()==value)return;
    setLanguage(value);
    HMENU old=editorMenu();HMENU nextMenu=menu();if(app.canvasOnly)app.canvasOnlyMenu=nextMenu;else SetMenu(app.window,nextMenu);darkmenu::forget(old);DestroyMenu(old);if(!app.canvasOnly)DrawMenuBar(app.window);
    for(const auto& item:app.labels)set(item.first,tr(item.second.c_str()));
    // Only relabel controls. Do not sync the document into edit boxes here: the user
    // may have typed a layer name or transform that has not been applied yet.
    int selection=int(SendMessage(ctl(BlendSelect),CB_GETCURSEL,0,0));app.updating=true;
    SendMessage(ctl(BlendSelect),CB_RESETCONTENT,0,0);for(auto name:BlendNames){auto s=wide(name);SendMessage(ctl(BlendSelect),CB_ADDSTRING,0,LPARAM(tr(s.c_str())));}
    SendMessage(ctl(BlendSelect),CB_SETCURSEL,selection,0);app.updating=false;
    set(1004,tr(L"Opacity"));
    HFONT oldFont=app.font;app.font=CreateFont(-app.u(13),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,fontName());
    for(auto h:app.children)SendMessage(h,WM_SETFONT,WPARAM(app.font),TRUE);DeleteObject(oldFont);
    SetWindowText(app.canvas,tr(L"Canvas"));
    EnableMenuItem(editorMenu(),Undo,MF_BYCOMMAND|(app.history.canUndo()?MF_ENABLED:MF_GRAYED));EnableMenuItem(editorMenu(),Redo,MF_BYCOMMAND|(app.history.canRedo()?MF_ENABLED:MF_GRAYED));
    app.notice=saveLanguage(app.settingsPath,value)?L"Language changed":L"Language changed for this session; settings could not be saved";
    refreshLayerMenus();
    refreshTools();title();InvalidateRect(app.window,nullptr,TRUE);
}
#include "layer_rename_ui.h"
#include "editor_ui.h"
static void drawInspectorCaption(const DRAWITEMSTRUCT& item){
    const int saved=SaveDC(item.hDC);
    if(!saved)return;
    RECT bounds=item.rcItem;
    FillRect(item.hDC,&bounds,app.panelBrush);
    SelectObject(item.hDC,app.font);
    SetBkMode(item.hDC,TRANSPARENT);
    SetTextColor(item.hDC,IsWindowEnabled(item.hwndItem)?chrome::text:chrome::muted);
    wchar_t caption[128]{};
    const int count=GetWindowTextW(item.hwndItem,caption,128);
    DrawTextW(item.hDC,caption,count,&bounds,DT_LEFT|DT_SINGLELINE|DT_TOP|DT_NOPREFIX);
    RestoreDC(item.hDC,saved);
}
#include "layer_scrollbar_ui.h"
#include "workspace_ui.h"
#include "palette_ui.h"
static void moveCanvasIfChanged(int x,int y,int width,int height){
    RECT bounds{};GetWindowRect(app.canvas,&bounds);POINT origin{bounds.left,bounds.top};ScreenToClient(app.window,&origin);
    if(origin.x!=x||origin.y!=y||bounds.right-bounds.left!=width||bounds.bottom-bounds.top!=height)MoveWindow(app.canvas,x,y,width,height,TRUE);
}
static void layout(){
    RECT previousCanvas{};GetClientRect(app.canvas,&previousCanvas);
    if(app.canvasOnly){RECT area{};GetClientRect(app.window,&area);hideWorkspaceChrome();layerscroll::update();moveCanvasIfChanged(0,0,std::max(1L,area.right),std::max(1L,area.bottom));int badgeWidth=std::min(app.u(240),std::max(app.u(80),int(area.right)-app.u(40)));MoveWindow(ctl(ReturnComposite),(area.right-badgeWidth)/2,area.bottom-app.u(44),badgeWidth,app.u(28),TRUE);if(app.autoFit&&!IsIconic(app.window)&&(previousCanvas.right!=area.right||previousCanvas.bottom!=area.bottom))fit();InvalidateRect(app.canvas,nullptr,FALSE);return;}
    RECT r;GetClientRect(app.window,&r);int w=int(r.right/app.dpi),h=int(r.bottom/app.dpi),right=w-app.panelWidth,pw=app.panelWidth;
    place(New,8,5,34,30);place(Open,48,5,66,30);place(Import,116,5,66,30);place(Save,184,5,64,30);place(Export,250,5,100,30);
    place(1000,358,5,std::max(1,w-590),30);place(Fit,w-226,5,68,30);place(Actual,w-152,5,62,30);place(ZoomOut,w-84,5,36,30);place(ZoomIn,w-44,5,36,30);
    place(NavigationZoom,100,50,86,28);place(NavigationUnit,194,55,24,24);place(NavigationHelp,244,55,std::max(1,w-260),24);
    place(1005,18,55,(app.tool==CloneTool||retouchTool())?96:70,24);
    place(GradientShapeSelect,94,50,100,150);place(GradientStyleSelect,204,50,212,150);place(GradientReverse,426,50,86,28);place(GradientOpacityLabel,522,55,90,24);place(GradientOpacity,616,50,44,28);place(GradientApply,670,50,66,28);place(GradientCancel,746,50,66,28);
    place(ToggleAutoSelect,90,50,88,28);
    place(1006,186,55,14,24);place(PosX,202,50,48,28);place(1007,258,55,14,24);place(PosY,274,50,48,28);
    place(1008,330,55,14,24);place(SizeW,346,50,52,28);place(1009,406,55,14,24);place(SizeH,422,50,52,28);
    place(TransformRatio,482,50,72,28);place(TransformScaleLabel,560,55,46,24);place(TransformScale,608,50,56,28);
    place(1010,670,55,32,24);place(Angle,704,50,54,28);place(Apply,764,50,54,28);place(TransformCancel,824,50,54,28);
    if(!retouchTool()&&app.tool!=BrushTool&&app.tool!=EraseTool&&app.tool!=CloneTool){
    place(1001,94,55,96,24);place(BrushSize,194,50,50,28);place(1014,254,55,90,24);place(BrushHardness,348,50,44,28);
    place(1011,402,55,84,24);place(BrushOpacity,490,50,44,28);place(1013,544,55,98,24);place(BrushSmoothing,646,50,44,28);
    place(NewPaintLayer,700,50,136,28);place(1002,846,55,std::max(1,w-862),24);
    }
    if(app.tool==BrushTool||app.tool==EraseTool){
        // Four equal columns: caption/value on top, full-width slider below.
        int area=w-94-16-136-12;
        const int fields[]={BrushSize,BrushHardness,BrushOpacity,BrushSmoothing},labels[]={1001,1014,1011,1013},sliders[]={BrushSizeSlider,BrushHardnessSlider,BrushOpacitySlider,BrushSmoothingSlider};
        for(int i=0;i<4;++i){int x=94+area*i/4,end=94+area*(i+1)/4-8,inner=end-x;place(labels[i],x,47,inner-50,20);place(fields[i],end-46,45,46,23);place(sliders[i],x,70,inner,17);}
        place(NewPaintLayer,w-152,49,136,28);place(MaskPaintPicker,w-152,49,136,120);
    }
    if(app.tool==CloneTool){
        place(CloneAligned,118,45,88,23);place(CloneSampleLayers,216,45,126,150);place(CloneSourceInfo,118,73,224,14);
        int area=w-352-16;const int fields[]={BrushSize,BrushHardness,BrushOpacity},labels[]={1001,1014,1011},sliders[]={BrushSizeSlider,BrushHardnessSlider,BrushOpacitySlider};
        for(int i=0;i<3;++i){int x=352+area*i/3,end=352+area*(i+1)/3-8,inner=end-x;place(labels[i],x,47,inner-50,20);place(fields[i],end-46,45,46,23);place(sliders[i],x,70,inner,17);}
    }
    layoutRetouchControls();layoutShapeControls();layoutTypeControls();typeInputGeometry();
    int toolStep=std::clamp((h-230)/15,16,38),toolRow=0;for(int tool:{MoveTool,BrushTool,EraseTool,EyedropperTool,CropTool,MarqueeTool,LassoTool,WandTool,GradientTool,CloneTool,HealingTool,SmearTool,ShapeTool,TypeTool,HandTool,ZoomTool})place(tool,10,104+toolRow++*toolStep,36,std::min(36,toolStep-2));
    if(app.tool!=WandTool){place(MarqueeShapeSelect,100,50,126,220);place(MarqueeModeSelect,238,50,154,220);place(MarqueeAntialias,404,50,114,28);place(PixelDeselect,530,50,110,28);place(MarqueeInfo,656,55,std::max(1,w-672),24);}
    if(app.tool==WandTool){place(WandKind,90,50,100,220);place(MarqueeModeSelect,198,50,120,220);if(wandObjectMode){place(WandLayers,326,50,104,220);place(ObjectEdgeLabel,438,55,74,24);place(ObjectEdge,516,50,50,28);place(MarqueeAntialias,574,50,80,28);place(PixelDeselect,662,50,74,28);}else{place(WandToleranceLabel,326,55,54,24);place(WandTolerance,382,50,38,28);place(WandSampleSize,426,50,100,220);place(WandLayers,532,50,93,220);place(WandContiguous,631,50,78,28);place(MarqueeAntialias,715,50,76,28);place(PixelDeselect,797,50,78,28);}}
    int swatchY=104+15*toolStep+54;place(Color,10,swatchY,24,24);place(BackgroundColor,22,swatchY+12,24,24);place(SwapColors,35,swatchY-15,12,12);place(DefaultColors,9,swatchY+30,12,12);
    place(CropRatio,100,50,144,220);place(CropDimensions,260,55,150,24);place(CropSnapping,422,50,110,28);place(CropCancel,544,50,80,28);place(CropApply,636,50,120,28);
    SetWindowPos(ctl(Color),HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    place(ToggleSampleRing,100,50,160,28);place(1012,280,55,std::max(1,w-296),24);
    moveCanvasIfChanged(app.u(57),app.u(89),std::max(1,app.u(right-61)),std::max(1,app.u(h-120)));
    int badgeWidth=std::min(240,std::max(80,right-81));place(ReturnComposite,(right-61-badgeWidth)/2,h-162,badgeWidth,28);
    place(PanelDivider,right-4,89,5,h-120);
    place(1003,right+14,104,pw-110,22);place(NewGroup,right+pw-92,100,78,28);place(Name,right+14,134,pw-28,26);place(BlendSelect,right+14,170,pw-28,250);
    place(1004,right+14,207,pw-108,24);place(LayerOpacityPercent,right+pw-88,202,56,26);place(LayerOpacityUnit,right+pw-28,207,14,22);place(Opacity,right+12,234,pw-24,25);
    place(TransformSamplingLabel,right+14,271,58,24);place(TransformSampling,right+78,264,pw-92,150);
    place(LayerList,right+1,300,pw-2,std::max(60,h-408));layerscroll::update();
    int bw=(pw-28)/4,foot=0;for(int id:{Duplicate,Visibility,LayerUp,LayerDown})place(id,right+10+foot++*(bw+2),h-98,bw,28);
    int slot=(pw-16)/6;foot=0;for(int id:{NewLayer,GroupActive,AddLayerMask,LayerEffectsMenu,NewAdjustmentMenu,DeleteLayer})place(id,right+8+foot++*slot,h-64,slot-2,30);
    place(Status,14,h-24,w-28,20);InvalidateRect(app.window,nullptr,FALSE);
    RECT currentCanvas{};GetClientRect(app.canvas,&currentCanvas);
    if(app.autoFit&&!IsIconic(app.window)&&currentCanvas.right>64&&currentCanvas.bottom>64&&(previousCanvas.right!=currentCanvas.right||previousCanvas.bottom!=currentCanvas.bottom))fit();
    layoutLayerRename();
}
static void createUI(){
    app.dpi=GetDpiForWindow(app.window)/96.f;app.font=CreateFont(-app.u(13),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,fontName());app.panelBrush=CreateSolidBrush(chrome::panel);app.fieldBrush=CreateSolidBrush(chrome::field);chrome::loadWidth();
    darkFrame(app.window);
    child(L"STATIC",L"",1000,SS_NOTIFY|WS_TABSTOP);SetWindowSubclass(ctl(1000),projectTabsProc,7,0);
    child(L"BUTTON",L"+",New,WS_TABSTOP);child(L"BUTTON",L"100%",Actual,WS_TABSTOP);child(L"BUTTON",L"+",ZoomIn,WS_TABSTOP);
    for(auto pair:{std::make_pair(Open,L"Open"),{Import,L"Import"},{Save,L"Save"},{Export,L"Export PNG"},{Fit,L"Fit"}})child(L"BUTTON",pair.second,pair.first,WS_TABSTOP);
    createTypeControls();
    child(L"BUTTON",L"Hand tool",HandTool,WS_TABSTOP);child(L"BUTTON",L"Zoom tool",ZoomTool,WS_TABSTOP);child(L"EDIT",L"100",NavigationZoom,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);SendMessage(ctl(NavigationZoom),EM_SETLIMITTEXT,24,0);child(L"STATIC",L"%",NavigationUnit,SS_NOTIFY);child(L"STATIC",L"",NavigationHelp,SS_ENDELLIPSIS);SetWindowSubclass(ctl(NavigationZoom),navigationControlProc,2,0);SetWindowSubclass(ctl(NavigationUnit),navigationControlProc,2,0);child(L"BUTTON",L"−",ZoomOut,WS_TABSTOP);
    child(L"BUTTON",L"Move  V",MoveTool,BS_AUTORADIOBUTTON|BS_PUSHLIKE|WS_GROUP|WS_TABSTOP);child(L"BUTTON",L"Brush  B",BrushTool,BS_AUTORADIOBUTTON|BS_PUSHLIKE|WS_TABSTOP);child(L"BUTTON",L"Erase  E",EraseTool,BS_AUTORADIOBUTTON|BS_PUSHLIKE|WS_TABSTOP);
    child(L"BUTTON",L"Spot Healing",HealingTool,WS_TABSTOP);child(L"BUTTON",L"Smear",SmearTool,WS_TABSTOP);child(WC_COMBOBOX,L"",RetouchMode,CBS_DROPDOWNLIST|WS_TABSTOP);
    child(L"STATIC",L"Radius",RetouchRadiusLabel);child(L"EDIT",L"5",RetouchRadius,WS_BORDER|WS_TABSTOP);SendMessage(ctl(RetouchRadius),EM_SETLIMITTEXT,6,0);
    for(int slider:{RetouchHardnessSlider,RetouchOpacitySlider,RetouchRadiusSlider}){child(TRACKBAR_CLASS,L"",slider,TBS_NOTICKS|WS_TABSTOP);SendMessage(ctl(slider),TBM_SETRANGE,TRUE,MAKELPARAM(slider==RetouchRadiusSlider?5:slider==RetouchOpacitySlider?1:0,slider==RetouchRadiusSlider?200:100));}
    child(L"BUTTON",L"Shape tool",ShapeTool,WS_TABSTOP);child(WC_COMBOBOX,L"",ShapeMode,CBS_DROPDOWNLIST|WS_TABSTOP);child(L"STATIC",L"Radius",ShapeParameterLabel,SS_NOTIFY);child(L"EDIT",L"0",ShapeParameter,WS_BORDER|ES_NUMBER|WS_TABSTOP);SendMessage(ctl(ShapeParameter),EM_SETLIMITTEXT,4,0);child(TRACKBAR_CLASS,L"",ShapeParameterSlider,TBS_NOTICKS|WS_TABSTOP);child(L"STATIC",L"Fill",ShapeFillLabel);child(L"BUTTON",L"Shape fill color",ShapeFill,WS_TABSTOP);
    child(L"BUTTON",L"Clone Stamp",CloneTool,WS_TABSTOP);child(L"BUTTON",L"Aligned",CloneAligned,WS_TABSTOP);child(WC_COMBOBOX,L"",CloneSampleLayers,CBS_DROPDOWNLIST|WS_TABSTOP);child(L"STATIC",L"Alt-click to set the source",CloneSourceInfo,SS_ENDELLIPSIS);
    child(L"BUTTON",L"Gradient tool",GradientTool,WS_TABSTOP);child(WC_COMBOBOX,L"",GradientShapeSelect,CBS_DROPDOWNLIST|WS_TABSTOP);child(WC_COMBOBOX,L"",GradientStyleSelect,CBS_DROPDOWNLIST|WS_TABSTOP);child(L"BUTTON",L"Reverse",GradientReverse,WS_TABSTOP);child(L"STATIC",L"Opacity (%)",GradientOpacityLabel);child(L"EDIT",L"100",GradientOpacity,WS_BORDER|ES_NUMBER|WS_TABSTOP);SendMessage(ctl(GradientOpacity),EM_SETLIMITTEXT,3,0);child(L"BUTTON",L"Apply",GradientApply,WS_TABSTOP);child(L"BUTTON",L"Cancel",GradientCancel,WS_TABSTOP);
    child(L"BUTTON",L"Magic Wand",WandTool,WS_TABSTOP);child(WC_COMBOBOX,L"",WandKind,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);child(L"STATIC",L"Edge (px)",ObjectEdgeLabel);child(L"EDIT",L"0",ObjectEdge,WS_BORDER|WS_TABSTOP);SendMessage(ctl(ObjectEdge),EM_SETLIMITTEXT,3,0);child(L"STATIC",L"Tolerance",WandToleranceLabel);child(L"EDIT",L"32",WandTolerance,WS_BORDER|ES_NUMBER|WS_TABSTOP);SendMessage(ctl(WandTolerance),EM_SETLIMITTEXT,3,0);child(WC_COMBOBOX,L"",WandSampleSize,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);child(WC_COMBOBOX,L"",WandLayers,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);child(L"BUTTON",L"Contiguous",WandContiguous,WS_TABSTOP);
    child(L"BUTTON",L"Lasso tool",LassoTool,WS_TABSTOP);child(L"BUTTON",L"Marquee tool",MarqueeTool,WS_TABSTOP);child(WC_COMBOBOX,L"",MarqueeShapeSelect,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);child(WC_COMBOBOX,L"",MarqueeModeSelect,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);
    child(L"BUTTON",L"Anti-alias",MarqueeAntialias,WS_TABSTOP);child(L"BUTTON",L"Deselect",PixelDeselect,WS_TABSTOP);child(L"STATIC",L"",MarqueeInfo,SS_ENDELLIPSIS);
    child(L"BUTTON",L"Crop tool",CropTool,WS_TABSTOP);
    child(WC_COMBOBOX,L"",CropRatio,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);for(auto ratio:{L"Free",L"Original",L"1:1",L"4:3",L"3:4",L"16:9",L"9:16"})SendMessage(ctl(CropRatio),CB_ADDSTRING,0,LPARAM(tr(ratio)));
    child(L"STATIC",L"",CropDimensions,SS_ENDELLIPSIS);child(L"BUTTON",L"Apply Crop",CropApply,WS_TABSTOP);child(L"BUTTON",L"Cancel",CropCancel,WS_TABSTOP);child(L"BUTTON",L"Snap edges",CropSnapping,WS_TABSTOP);
    child(L"BUTTON",L"Ratio",TransformRatio,WS_TABSTOP);child(L"BUTTON",L"Cancel",TransformCancel,WS_TABSTOP);
    child(L"BUTTON",L"Auto Select",ToggleAutoSelect,WS_TABSTOP);
    child(L"BUTTON",L"Eyedropper tool",EyedropperTool,WS_TABSTOP);child(L"BUTTON",L"Sample Ring",ToggleSampleRing,WS_TABSTOP);
    child(L"STATIC",L"Sample visible layers. Alt temporarily samples while painting.",1012,SS_ENDELLIPSIS);
    child(L"BUTTON",L"Background color",BackgroundColor,WS_TABSTOP|WS_CLIPSIBLINGS);child(L"BUTTON",L"Swap colors",SwapColors,WS_TABSTOP);child(L"BUTTON",L"Default colors",DefaultColors,WS_TABSTOP);
    child(L"STATIC",L"Diameter (px)",1001,SS_NOTIFY);child(L"EDIT",L"40",BrushSize,WS_BORDER|WS_TABSTOP|ES_NUMBER);child(L"BUTTON",L"Foreground color",Color,BS_OWNERDRAW|WS_TABSTOP|WS_CLIPSIBLINGS);
    child(L"STATIC",L"Opacity (%)",1011,SS_NOTIFY);child(L"EDIT",L"100",BrushOpacity,WS_BORDER|WS_TABSTOP|ES_NUMBER);SendMessage(ctl(BrushOpacity),EM_SETLIMITTEXT,3,0);
    child(L"STATIC",L"Smoothing (%)",1013,SS_NOTIFY);child(L"EDIT",L"0",BrushSmoothing,WS_BORDER|WS_TABSTOP|ES_NUMBER);SendMessage(ctl(BrushSmoothing),EM_SETLIMITTEXT,3,0);
    for(int label:std::initializer_list<int>{1001,1011,RetouchRadiusLabel})SetWindowLongPtr(ctl(label),GWL_STYLE,GetWindowLongPtr(ctl(label),GWL_STYLE)|SS_NOTIFY);
    child(L"STATIC",L"Hardness (%)",1014,SS_NOTIFY);child(L"EDIT",L"100",BrushHardness,WS_BORDER|WS_TABSTOP|ES_NUMBER);SendMessage(ctl(BrushHardness),EM_SETLIMITTEXT,3,0);SendMessage(ctl(BrushSize),EM_SETLIMITTEXT,4,0);
    for(int id:{1001,1011,1013,1014})SetWindowSubclass(ctl(id),BrushLabelProc,71,0);
    for(int id:{BrushSizeSlider,BrushHardnessSlider,BrushOpacitySlider,BrushSmoothingSlider}){auto h=child(TRACKBAR_CLASS,L"",id,TBS_NOTICKS|TBS_FIXEDLENGTH|WS_TABSTOP);SendMessage(h,TBM_SETRANGE,TRUE,MAKELONG(id==BrushSizeSlider?1:id==BrushOpacitySlider?100:0,id==BrushSizeSlider?2000:10000));SendMessage(h,TBM_SETPAGESIZE,0,id==BrushSizeSlider?10:500);SendMessage(h,TBM_SETLINESIZE,0,id==BrushSizeSlider?1:100);SendMessage(h,TBM_SETTHUMBLENGTH,app.u(14),0);}
    child(L"BUTTON",L"New paint layer",NewPaintLayer,WS_TABSTOP);child(WC_COMBOBOX,L"",MaskPaintPicker,CBS_DROPDOWNLIST|WS_TABSTOP);
    child(L"STATIC",L"Paint on a new layer to keep the photo.",1002,SS_ENDELLIPSIS);
    child(L"BUTTON",L"Add layer mask",AddLayerMask,WS_TABSTOP);
    child(L"BUTTON",L"Group selected layers",GroupActive,WS_TABSTOP);child(L"BUTTON",L"Layer effects",LayerEffectsMenu,WS_TABSTOP);child(L"BUTTON",L"New adjustment layer",NewAdjustmentMenu,WS_TABSTOP);
    child(L"STATIC",L"LAYERS",1003);child(L"BUTTON",L"+ Folder",NewGroup,WS_TABSTOP);child(L"EDIT",L"",Name,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);
    child(WC_COMBOBOX,L"",BlendSelect,CBS_DROPDOWNLIST|CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|WS_VSCROLL|WS_TABSTOP);for(auto name:BlendNames){auto s=wide(name);SendMessage(ctl(BlendSelect),CB_ADDSTRING,0,LPARAM(tr(s.c_str())));}
    child(L"STATIC",L"Opacity",1004,SS_NOTIFY);child(L"EDIT",L"100",LayerOpacityPercent,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);child(L"STATIC",L"%",LayerOpacityUnit);child(TRACKBAR_CLASS,L"",Opacity,TBS_NOTICKS|WS_TABSTOP);SendMessage(ctl(Opacity),TBM_SETRANGE,TRUE,MAKELONG(0,100));
    app.list=child(L"LISTBOX",L"",LayerList,LBS_NOTIFY|LBS_OWNERDRAWVARIABLE|LBS_HASSTRINGS|LBS_NOINTEGRALHEIGHT|WS_VSCROLL|WS_TABSTOP|WS_CLIPSIBLINGS);
    layerscroll::create();SendMessage(app.list,LB_SETITEMHEIGHT,0,app.u(60));child(L"STATIC",L"",PanelDivider,SS_NOTIFY);
    for(auto pair:{std::make_pair(NewLayer,L"+ New"),{Duplicate,L"Copy"},{DeleteLayer,L"Delete"},{Visibility,L"Show"},{LayerUp,L"Move up"},{LayerDown,L"Move down"},{Apply,L"Apply"}})child(L"BUTTON",pair.second,pair.first,WS_TABSTOP);
    child(L"STATIC",L"Move",1005);child(L"STATIC",L"X",1006);child(L"STATIC",L"Y",1007);child(L"STATIC",L"W",1008);child(L"STATIC",L"H",1009);child(L"STATIC",L"Angle",1010);
    for(int id:{PosX,PosY,SizeW,SizeH,Angle,TransformScale}){child(L"EDIT",L"",id,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);SendMessage(ctl(id),EM_SETLIMITTEXT,24,0);}
    child(L"STATIC",L"Scale %",TransformScaleLabel,SS_NOTIFY);
    child(L"STATIC",L"Sampling",TransformSamplingLabel);child(WC_COMBOBOX,L"",TransformSampling,CBS_DROPDOWNLIST|WS_TABSTOP);
    for(int id:{1006,1007,1008,1009,1010})SetWindowLongPtr(ctl(id),GWL_STYLE,GetWindowLongPtr(ctl(id),GWL_STYLE)|SS_NOTIFY);
    for(int id:std::initializer_list<int>{PosX,PosY,SizeW,SizeH,Angle,TransformScale,LayerOpacityPercent,1004,1006,1007,1008,1009,1010,TransformScaleLabel})SetWindowSubclass(ctl(id),inspectorProc,55,0);
    child(L"STATIC",L"",Status,SS_ENDELLIPSIS);app.canvas=CreateWindowEx(0,L"CompositorCanvas",tr(L"Canvas"),WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_CLIPCHILDREN,0,0,10,10,app.window,nullptr,app.instance,nullptr);
    auto returnButton=child(L"BUTTON",L"Layer Mask · Show image",ReturnComposite,WS_TABSTOP);SetParent(returnButton,app.canvas);ShowWindow(returnButton,SW_HIDE);
    app.tooltip=CreateWindowEx(WS_EX_TOPMOST,TOOLTIPS_CLASS,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,app.window,nullptr,app.instance,nullptr);if(app.tooltip){SendMessage(app.tooltip,TTM_SETMAXTIPWIDTH,0,400);updateTooltips();}
    if(FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,app.factory.GetAddressOf())))throw std::runtime_error("Direct2D initialization failed.");
    app.renderer=std::make_unique<Renderer>(app.window);app.doc.id=newID();workspaceInitialize();DragAcceptFiles(app.window,TRUE);layout();sync();fit();requestRender();
}
static void smokeCapture(const fs::path& path,HWND window=nullptr,bool nativeControls=false){
    if(!window)window=app.window;
    RECT r;GetWindowRect(window,&r);int w=r.right-r.left,h=r.bottom-r.top;HDC screen=GetDC(window),memory=CreateCompatibleDC(screen);BITMAPINFO info={};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;void* bits=nullptr;HBITMAP b=CreateDIBSection(screen,&info,DIB_RGB_COLORS,&bits,nullptr,0);auto old=SelectObject(memory,b);BOOL captured=PrintWindow(window,memory,nativeControls?0:2);
    Image img(w,h);if(captured&&bits){memcpy(img.pixels.data(),bits,img.pixels.size()*4);for(auto& p:img.pixels)p.a=255;savePNG(img,path);}
    SelectObject(memory,old);DeleteObject(b);DeleteDC(memory);ReleaseDC(window,screen);if(!captured)throw std::runtime_error("UI capture failed.");
}
#include "window_placement.h"
static LRESULT CALLBACK WindowProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(m==layerscroll::Update){layerscroll::update();return 0;}
    try{
        if(externalProjectBusy()){if(m==WM_CLOSE||(m==WM_SYSCOMMAND&&(wp&0xfff0)==SC_CLOSE)||(m==WM_COMMAND&&LOWORD(wp)==Exit)){externalDeferredClose=true;return 0;}if(m==WM_DROPFILES){DragFinish(HDROP(wp));return 0;}if(m==WM_COMMAND||m==WM_HSCROLL||m==WM_VSCROLL||m==WM_CONTEXTMENU)return 0;}
        if(projectSaveAwaiting){if(m==WM_DROPFILES){DragFinish(HDROP(wp));return 0;}if(m==WM_CLOSE||(m==WM_SYSCOMMAND&&(wp&0xfff0)==SC_CLOSE)||(m==WM_COMMAND&&LOWORD(wp)==Exit)){projectSaveDeferredClose=true;return 0;}if(m==WM_COMMAND||m==WM_HSCROLL||m==WM_VSCROLL||m==WM_CONTEXTMENU)return 0;}
        if(activeQuietTask){if(m==WM_CLOSE||(m==WM_SYSCOMMAND&&(wp&0xfff0)==SC_CLOSE)){activeQuietTask->close=true;activeQuietTask->cancel.store(true);return 0;}if(m==WM_COMMAND&&LOWORD(wp)==Exit){activeQuietTask->close=true;activeQuietTask->cancel.store(true);return 0;}if(m==WM_COMMAND||m==WM_HSCROLL||m==WM_VSCROLL||m==WM_CONTEXTMENU)return 0;}
        if(darkmenu::scrollSession&&m==WM_COMMAND)return 0;
        switch(m){
        case WM_NCLBUTTONDOWN:if(wp==HTMENU){int index=darkmenu::menuBarHit(w,GetMenu(w),{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});if(index>=0){UINT chosen=darkmenu::trackBar(w,GetMenu(w),index);if(chosen)command(chosen);return 0;}}break;
        case WM_SYSCOMMAND:if((wp&0xfff0)==SC_KEYMENU&&lp!=L' '&&GetMenu(w)){int index=0;if(lp){auto match=darkmenu::mnemonic(GetMenu(w),wchar_t(lp));if(HIWORD(match)==MNC_IGNORE)return 0;index=LOWORD(match);}UINT chosen=darkmenu::trackBar(w,GetMenu(w),index);if(chosen)command(chosen);return 0;}break;
        case LayerFooterRefresh:refreshLayerFooter();return 0;
        case WandComboFocus:{HWND control=HWND(lp);if(app.tool==WandTool&&GetFocus()==control&&!SendMessage(control,CB_GETDROPPEDSTATE,0,0)&&!activeQuietTask)SetFocus(app.canvas);return 0;}
        case ProjectExternalRefresh:tickExternalProjects();return 0;
        case FloatingPickerClose:if(floatingColor&&floatingColor->token==uint64_t(wp)&&floatingColor->done)closeFloatingColorPicker(true);return 0;
        case WM_CREATE:app.window=w;if(app.smoke)app.clipboard=std::make_unique<MemoryClipboard>();else app.clipboard=std::make_unique<NativeClipboard>(w);createUI();if(!installOleDrop()){if(app.smoke)throw std::runtime_error("Could not enable application image drag and drop.");app.notice=L"Application image drag and drop is unavailable; file drop remains available.";title();}return 0;
        case WM_GETMINMAXINFO:{auto p=reinterpret_cast<MINMAXINFO*>(lp);p->ptMinTrackSize=app.canvasOnly?POINT{1,1}:POINT{app.u(900),app.u(560)};return 0;}
        case WM_SIZE:if(app.canvas&&wp!=SIZE_MINIMIZED){bool maximized=wp==SIZE_MAXIMIZED;bool entering=maximized&&!app.windowMaximized;app.windowMaximized=maximized;
            // User workflow: maximize restores Fit even after wheel zoom/pan.
            // A minimized maximized window and Canvas Only retain their views.
            bool resetFit=entering&&!app.canvasOnly&&!app.canvasOnlyMenu;layout();if(resetFit)fit();}return 0;
        case WM_DPICHANGED:{app.dpi=HIWORD(wp)/96.f;auto r=reinterpret_cast<RECT*>(lp);RECT fullMonitor{};if(app.canvasOnly){MONITORINFO info{sizeof(info)};if(GetMonitorInfo(MonitorFromRect(r,MONITOR_DEFAULTTONEAREST),&info)){fullMonitor=info.rcMonitor;r=&fullMonitor;}}HFONT old=app.font;app.font=CreateFont(-app.u(13),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,fontName());for(auto h:app.children)SendMessage(h,WM_SETFONT,WPARAM(app.font),TRUE);DeleteObject(old);for(size_t item=0;item<app.listItems.size();++item)SendMessage(app.list,LB_SETITEMHEIGHT,item,app.u(app.listItems[item].effect?24:60));SendMessage(ctl(BlendSelect),CB_SETITEMHEIGHT,WPARAM(-1),app.u(24));SendMessage(ctl(BlendSelect),CB_SETITEMHEIGHT,0,app.u(24));SetWindowPos(w,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);layout();return 0;}
        case WM_CTLCOLORSTATIC:SetBkColor(HDC(wp),chrome::panel);SetTextColor(HDC(wp),GetDlgCtrlID(HWND(lp))==Status||GetDlgCtrlID(HWND(lp))==1002?chrome::muted:chrome::text);return LRESULT(app.panelBrush);
        case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:SetBkColor(HDC(wp),chrome::field);SetTextColor(HDC(wp),chrome::text);return LRESULT(app.fieldBrush);
        case WM_ERASEBKGND:{RECT r;GetClientRect(w,&r);FillRect(HDC(wp),&r,app.panelBrush);return 1;}
        case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);RECT r;GetClientRect(w,&r);FillRect(dc,&r,app.panelBrush);HPEN pen=CreatePen(PS_SOLID,1,chrome::edge);auto old=SelectObject(dc,pen);chrome::line(dc,0,app.u(40),r.right,app.u(40));chrome::line(dc,0,app.u(88),r.right,app.u(88));chrome::line(dc,app.u(56),app.u(88),app.u(56),r.bottom-app.u(30));chrome::line(dc,r.right-app.u(app.panelWidth),app.u(88),r.right-app.u(app.panelWidth),r.bottom-app.u(30));chrome::line(dc,0,r.bottom-app.u(30),r.right,r.bottom-app.u(30));SelectObject(dc,old);DeleteObject(pen);EndPaint(w,&ps);return 0;}
        case WM_CONTEXTMENU:if(HWND(wp)==app.list){if(app.handleEdit){app.notice=pendingTransformHint();SetFocus(app.canvas);title();}else SendMessage(app.list,m,wp,lp);return 0;}break;
        case WM_ACTIVATE:if(LOWORD(wp)!=WA_INACTIVE){resumeExternalProject();refreshClipboardMenus();PostMessage(w,RecentProjectsRefresh,0,0);}else endNavigation(true);break;
        case RecentProjectsRefresh:refreshRecentMenus();break;
        case WM_ENTERMENULOOP:refreshRecentMenus();recentMenuTracking=true;break;
        case WM_EXITMENULOOP:recentMenuTracking=false;break;
        case WM_INITMENUPOPUP:if(!HIWORD(lp)){if(!app.levelsWindow){refreshClipboardMenus();refreshShortcutMenus(HMENU(wp));}darkmenu::apply(HMENU(wp));}break;
        case WM_MENUCHAR:if(darkmenu::resources.items.count(HMENU(lp)))return darkmenu::mnemonic(HMENU(lp),wchar_t(LOWORD(wp)));break;
        case WM_MEASUREITEM:{auto d=reinterpret_cast<MEASUREITEMSTRUCT*>(lp);if(d->CtlType==ODT_MENU){darkmenu::measure(*d);return TRUE;}d->itemHeight=app.u(d->CtlID==LayerList?(effectListRow(int(d->itemID))?24:60):24);return TRUE;}
        case WM_DRAWITEM:{auto d=reinterpret_cast<DRAWITEMSTRUCT*>(lp);if(d->CtlType==ODT_STATIC&&inspectorCaption(d->CtlID)){drawInspectorCaption(*d);return TRUE;}if(d->CtlID==TypeFont){typeFontDraw(*d);return TRUE;}if(d->CtlType==ODT_MENU){darkmenu::draw(*d);return TRUE;}if(d->CtlID==LayerList){chrome::drawLayer(*d);return TRUE;}if(d->CtlType==ODT_BUTTON){chrome::drawButton(*d);return TRUE;}if(d->CtlID==BlendSelect){chrome::fillRect(d->hDC,d->rcItem,(d->itemState&ODS_SELECTED)?chrome::selected:chrome::field);int item=(d->itemState&ODS_COMBOBOXEDIT)||!SendMessage(d->hwndItem,CB_GETDROPPEDSTATE,0,0)?int(SendMessage(d->hwndItem,CB_GETCURSEL,0,0)):int(d->itemID);if(item>=0){wchar_t label[128]={};SendMessage(d->hwndItem,CB_GETLBTEXT,item,LPARAM(label));RECT r=d->rcItem;if(!(d->itemState&ODS_COMBOBOXEDIT)&&blendGroupStart(int(d->itemID))){RECT line=r;line.bottom=line.top+1;chrome::fillRect(d->hDC,line,chrome::muted);}r.left+=app.u(8);SetBkMode(d->hDC,TRANSPARENT);SetTextColor(d->hDC,(d->itemState&ODS_DISABLED)?chrome::muted:chrome::text);SelectObject(d->hDC,app.font);DrawText(d->hDC,label,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX);}return TRUE;}break;}
        case WM_NOTIFY:{auto n=reinterpret_cast<NMHDR*>(lp);if(n->code==TTN_GETDISPINFO){auto info=reinterpret_cast<NMTTDISPINFO*>(lp);static std::wstring label;int id=GetDlgCtrlID(HWND(info->hdr.idFrom));label=id==New?tr(L"New canvas (Ctrl+N)"):id==ZoomIn?tr(L"Zoom in"):id==Actual?tr(L"Actual pixels (Ctrl+1)"):id==Name?tr(L"Layer name: press Enter to apply"):text(HWND(info->hdr.idFrom));if(auto definition=shortcutDefinition(id)){label=tr(definition->title);auto chord=shortcutLabel(shortcutChord(*definition,app.shortcuts));if(!chord.empty())label+=L" ("+chord+L")";}if(inspectorField(id)||inspectorLabelField(id)){label=tr(id==TransformScale||id==TransformScaleLabel?L"Scale both dimensions from source pixels, keeping the center.":L"Drag the label or use Up/Down; hold Shift for steps of ten.");}if(id==TransformSampling)label=tr(L"Layer sampling changes display and export, preserving source pixels.");if(id==New)label+=L"\n"+std::wstring(tr(L"Drop images here to open separate projects."));if(id==HandTool)label+=L"\n"+std::wstring(tr(L"Drag to pan. Space temporarily pans with any tool."));if(id==ZoomTool||id==NavigationZoom||id==NavigationUnit)label+=L"\n"+std::wstring(tr(L"Click to zoom in; Alt-click out; drag left or right to zoom."));if(id==1000)label=projectTabTooltip();if(id==LayerList){POINT hover{};GetCursorPos(&hover);ScreenToClient(app.list,&hover);label=chrome::layerTooltip(hover);}if(auto footer=layerFooterTooltip(id))label=*footer;if(id==AddLayerMask)label+=L"\n"+std::wstring(tr(L"Reveal the selection, or reveal all. Hold Alt to hide instead."));if(id==ToggleAutoSelect)label+=L"\n"+std::wstring(tr(L"Select layers by clicking the canvas. Hold Ctrl to reverse Auto Select."));if(id==BrushTool||id==EraseTool||id==HealingTool||id==SmearTool)label+=L"\n"+std::wstring(tr(L"Right-drag: size. Shift+right-drag: hardness. Esc cancels."));if(auto help=retouchHelp(id))label=help;if(id==ShapeTool||id==ShapeMode)label=tr(L"U selects Shape; Shift+U or Tab cycles Rectangle, Ellipse and Line.");if(id==ShapeParameter||id==ShapeParameterSlider||id==ShapeParameterLabel)label=tr(L"Drag the label or use arrow keys. Radius: 0-5000; line width: 1-5000 pixels.");info->lpszText=label.data();return 0;}
            if(n->hwndFrom==ctl(Opacity)&&n->code==NM_CUSTOMDRAW){auto d=reinterpret_cast<NMCUSTOMDRAW*>(lp);if(d->dwDrawStage==CDDS_PREPAINT){chrome::drawOpacity(n->hwndFrom,d->hdc);return CDRF_SKIPDEFAULT;}}
            break;}
        case WM_COMMAND:{if(app.updating||rangeEdit)return 0;if(app.levelsWindow){command(LOWORD(wp));return 0;}int id=LOWORD(wp),event=HIWORD(wp);if(typeControl(id,event))return 0;if(id==InlineLayerName)return 0;if(id==MaskPaintPicker){if(event==CBN_SELCHANGE){int choice=int(SendMessage(ctl(id),CB_GETCURSEL,0,0));if(maskSelected()&&!app.brushBefore&&!retouchTaskStop&&(choice==0||choice==1)){app.maskPaintWhite=choice==1;refreshGradient();InvalidateRect(ctl(Color),nullptr,FALSE);InvalidateRect(ctl(BackgroundColor),nullptr,FALSE);title();}else refreshTools();}return 0;}if(event==BN_CLICKED&&layerFooterControl(id)&&HWND(lp)==ctl(id)&&!IsWindowEnabled(ctl(id)))return 0;if(app.handleEdit&&transformRestrictedCommand(id))return 0;if(samplingControl(id,event)||inspectorControl(id,event))return 0;if(id==NavigationZoom){if(event==EN_KILLFOCUS)applyNavigationPercent();return 0;}if(shapeControl(id,event))return 0;if(retouchBrushField(id,event)||brushParameterField(id,event))return 0;if(id==RetouchMode){if(event==CBN_SELCHANGE)retouchControl(id);return 0;}if(id==RetouchRadius){if(event==EN_KILLFOCUS)retouchControl(id);return 0;}if(id==CloneSampleLayers){if(event==CBN_SELCHANGE)cloneCommand(id);return 0;}if(id==GradientShapeSelect||id==GradientStyleSelect){if(event==CBN_SELCHANGE)gradientCommand(id);return 0;}if(id==GradientOpacity){if(event==EN_KILLFOCUS)gradientCommand(id);else if(event==EN_CHANGE){BOOL valid=FALSE;UINT n=GetDlgItemInt(app.window,id,&valid,FALSE);if(valid&&n>=1&&n<=100&&app.gradientSettings.opacity!=n/100.){app.gradientSettings.opacity=n/100.;refreshGradient();}}return 0;}if((id==WandKind||id==WandSampleSize||id==WandLayers)&&event==CBN_SELENDOK){PostMessage(w,WandComboFocus,0,lp);return 0;}if((id==WandKind||id==WandSampleSize||id==WandLayers)&&event==CBN_SELCHANGE||(id==WandTolerance||id==ObjectEdge)&&event==EN_KILLFOCUS){wandChoice(id);return 0;}if(id==MarqueeShapeSelect||id==MarqueeModeSelect){if(event==CBN_SELCHANGE)marqueeChoice(id);return 0;}if(id==CropRatio){if(event==CBN_SELCHANGE)changeCropRatio();return 0;}if(id==BrushOpacity&&event==EN_KILLFOCUS){app.brushOpacity=std::clamp(int(GetDlgItemInt(app.window,BrushOpacity,nullptr,FALSE)),1,100)/100.;set(BrushOpacity,std::to_wstring(int(std::lround(app.brushOpacity*100))));refreshBrushPointer();return 0;}if(id==LayerList&&event==LBN_SELCHANGE){int sel=int(SendMessage(app.list,LB_GETCURSEL,0,0));chooseLayerRow(layerListRow(sel));return 0;}if(id==BlendSelect){int b=int(SendMessage(ctl(BlendSelect),CB_GETCURSEL,0,0));
            if(event==CBN_DROPDOWN)beginBlend();
            else if(event==CBN_SELCHANGE){if(app.blendTracking)previewBlend(b);else chooseBlend(b);}
            else if(event==CBN_SELENDOK)chooseBlend(b);
            else if(event==CBN_SELENDCANCEL)cancelBlend();
            else if(event==CBN_CLOSEUP)cancelBlend();
            return 0;}if(id==DeleteLayer&&event==BN_CLICKED&&HWND(lp)==ctl(DeleteLayer)&&!effectSelected()&&maskSelected()&&!multipleLayers())id=DeleteMask;if(event==BN_CLICKED||lp==0)command(id);return 0;}
        case WM_HSCROLL:if(typeSliderScroll(HWND(lp)))return 0;if(HWND(lp)==ctl(BrushSizeSlider)&&retouchTool()){if(!app.updating&&!retouch&&!retouchTaskStop)setRetouchValue(BrushSize,double(SendMessage(HWND(lp),TBM_GETPOS,0,0)));else refreshBrushSliders();return 0;}if(brushParameterScroll(HWND(lp)))return 0;if(HWND(lp)==ctl(ShapeParameterSlider)){if(!app.updating)setShapeParameter(double(SendMessage(HWND(lp),TBM_GETPOS,0,0)));return 0;}if(retouchScroll(HWND(lp)))return 0;if(HWND(lp)==ctl(Opacity)&&app.active()&&!app.updating&&finishGradient())previewOpacity(int(SendMessage(ctl(Opacity),TBM_GETPOS,0,0)),LOWORD(wp));return 0;
        case RenderReady:{if(!app.renderer)return 0;auto r=app.renderer->take();if(r&&r->serial>=app.renderFloor&&r->serial>app.displaySerial){if(!r->error.empty()){finishHandleEdit(true);cancelPixelDrag();app.notice=L"Rendering failed";title();}else if(r->image&&(r->canvasPreview||r->image->width==app.doc.width&&r->image->height==app.doc.height)){
            const bool partial=r->incremental&&r->previousSerial==app.displaySerial&&r->move==app.displayedMove;
            app.bitmap.update(*r->image,partial?r->dirty:PixelRect{0,0,r->image->width,r->image->height});
            if(r->textDraft&&r->textLayer&&app.typeDraft&&r->textDraft->documentID==app.typeDraft->documentID&&r->textDraft->layerID==app.typeDraft->layerID){typeUI.rendered=std::move(r->textLayer);typeUI.renderedDraft=std::move(r->textDraft);}
            app.displayWindow=r->window;if(!r->cropWarning.empty()){app.notice=translatedError(r->cropWarning);title();}app.display=std::move(r->image);app.displayedMove=std::move(r->move);app.displayedMoveX=r->dx;app.displayedMoveY=r->dy;app.displayedTransformToken=r->transformToken;app.displayedTransform=r->transform;app.displayedCorners=r->corners;app.displayedSnapLines=r->snapLines;app.displaySerial=r->serial;if(app.tool==MoveTool)refreshBrushPointer();InvalidateRect(app.canvas,nullptr,FALSE);if(app.typeDraft||app.levelsWindow||app.shapeDraft||gradient||app.handleEdit&&app.handleEdit->fromFields||app.opacityBefore)UpdateWindow(app.canvas);
        }}return 0;}
        case PaletteExecute:executePalette(int(wp),int(lp));return 0;
        case OleDropReady:{if(olePendingDrops.empty())return 0;auto payload=std::move(olePendingDrops.front());olePendingDrops.pop_front();processOleDrop(std::move(payload));return 0;}
        case WM_DROPFILES:{HDROP drop=HDROP(wp);if(rangeEdit||app.levelsWindow||app.pixelMoveBusy){DragFinish(drop);return 0;}UINT count=DragQueryFile(drop,0xffffffff,nullptr,0);std::vector<fs::path> files;for(UINT i=0;i<count;++i){wchar_t p[32768];DragQueryFile(drop,i,p,32768);files.emplace_back(p);}POINT dropPoint{};DragQueryPoint(drop,&dropPoint);ClientToScreen(app.window,&dropPoint);DragFinish(drop);showImportFailures(workspaceDropFiles(files,dropPoint,(GetKeyState(VK_SHIFT)&0x8000)!=0));return 0;}
        case WM_TIMER:if(wp==ProjectExternalTimer){tickExternalProjects();return 0;}if(wp==ProjectSaveTimer){collectProjectWrites();return 0;}if(wp==77){++app.smokeTicks;if(app.smokeTicks>100)throw std::runtime_error("UI smoke render timed out.");if(app.smokeTicks>=10&&app.display&&app.displaySerial==app.renderSerial){KillTimer(w,77);RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath);command(BrushTool);RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".brush.png");app.savedRevision=app.doc.revision;DestroyWindow(w);}}return 0;
        case WM_CLOSE:if(!finishTextEdit())return 0;finishLayerRename(true,false);if(floatingColor){closeFloatingColorPicker(true);return 0;}if(app.levelsWindow){SendMessage(app.levelsWindow,WM_CLOSE,0,0);return 0;}if(!finishGradient())return 0;finishHandleEdit();cancelPixelDrag();if(rangeEdit){finishRange(false);return 0;}finishVisibility();finishOpacity();finishDrag();if(workspaceConfirmQuit()){saveEditorPlacement(w);DestroyWindow(w);}return 0;
        case WM_DESTROY:if(oleDropTarget){RevokeDragDrop(w);oleDropTarget->Release();oleDropTarget=nullptr;}olePendingDrops.clear();oleDropHighlight=-1;stopExternalProjects();KillTimer(w,ProjectSaveTimer);for(size_t i=0;i<projectTabs.size();++i){auto& state=workspaceState(i);state.saveAgain=false;if(state.writing){try{state.writing->finish();}catch(...){}state.writing.reset();}}finishLayerRename(false,false);closeFloatingColorPicker(false);closePalette(false);if(app.canvasOnlyMenu){darkmenu::forget(app.canvasOnlyMenu);DestroyMenu(app.canvasOnlyMenu);app.canvasOnlyMenu=nullptr;}finishGradient(true);app.handleEdit.reset();app.pixelMove.reset();app.renderer.reset();app.bitmap.Reset();app.target.Reset();app.factory.Reset();chrome::thumbnails.clear();if(app.font)DeleteObject(app.font);if(app.panelBrush)DeleteObject(app.panelBrush);if(app.fieldBrush)DeleteObject(app.fieldBrush);PostQuitMessage(0);return 0;
        }
    }catch(const std::exception& e){if(app.smoke){std::ofstream out(app.smokePath.wstring()+L".error.txt");out<<e.what();PostQuitMessage(2);}else error(e);if(m==WM_CREATE)return -1;}
    return DefWindowProc(w,m,wp,lp);
}
static bool key(MSG& msg){
    if(GetFocus()&&brushSliderID(GetDlgCtrlID(GetFocus()))){
        if(msg.message==WM_KEYDOWN&&(msg.wParam==VK_RETURN||msg.wParam==VK_ESCAPE)){if(brushSliderDrag.window){if(msg.wParam==VK_ESCAPE)SendMessage(brushSliderDrag.window,WM_KEYDOWN,VK_ESCAPE,0);else SendMessage(brushSliderDrag.window,WM_CANCELMODE,0,0);}SetFocus(app.canvas);return true;}
        if(msg.wParam==VK_LEFT||msg.wParam==VK_RIGHT||msg.wParam==VK_UP||msg.wParam==VK_DOWN||msg.wParam==VK_HOME||msg.wParam==VK_END||msg.wParam==VK_PRIOR||msg.wParam==VK_NEXT)return false;
    }
    if(projectTabsGesture.pressed>=0&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)){if(msg.wParam==VK_ESCAPE)SendMessage(ctl(1000),WM_CANCELMODE,0,0);return true;}
    if(typeUI.input&&msg.hwnd==typeUI.input){
        if(!typeUI.composing&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)&&(GetKeyState(VK_CONTROL)&0x8000)){
            int k=int(msg.wParam);bool editing=k=='A'||k=='C'||k=='X'||k=='V'||k=='Z'||k=='Y'||k==VK_RETURN||k==VK_BACK||k==VK_DELETE||(k>=VK_PRIOR&&k<=VK_DOWN);if(!editing){int modifiers=ShortcutCtrl|((GetKeyState(VK_SHIFT)&0x8000)?ShortcutShift:0)|((GetKeyState(VK_MENU)&0x8000)?ShortcutAlt:0);int action=shortcutCommand({k,modifiers},app.shortcuts);if(action){command(action);return true;}}
        }return false;
    }
    if(layerRename.editor&&msg.hwnd==layerRename.editor)return layerRenameKey(msg);
    if(floatingPickerMessage(msg))return true;
    if(floatingColor&&(msg.hwnd==floatingColor->window||IsChild(floatingColor->window,msg.hwnd)))return false;
    if(palette.window)return paletteKey(msg);
    if(typeUI.fontOpen&&msg.hwnd==ctl(TypeFont))return false;
    if(typeKey(msg))return true;
    if(app.levelsWindow)return false;
    if(layerFooterKey(msg))return true;
    if(GetFocus()==ctl(NavigationZoom)&&navigation.composing)return false;
    if(navigationKey(msg))return true;
    // The main loop passes every message here. Mouse, paint, timers and worker
    // completions must reach their window even while a keyboard modal edit lives.
    if(msg.message!=WM_KEYDOWN&&msg.message!=WM_SYSKEYDOWN&&msg.message!=WM_KEYUP&&msg.message!=WM_SYSKEYUP)return false;
    if(app.guideEdit){if((msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)&&msg.wParam==VK_ESCAPE){cancelGuideDrag();refreshBrushPointer();return true;}if(msg.wParam!=VK_CONTROL&&msg.wParam!=VK_SHIFT&&msg.wParam!=VK_MENU)return true;}
    if(app.moveBefore&&(msg.wParam==VK_CONTROL||msg.wParam==VK_SHIFT)&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN||msg.message==WM_KEYUP||msg.message==WM_SYSKEYUP))updateLegacyMove(app.lastX,app.lastY);
    if(app.tool==MoveTool&&msg.wParam==VK_CONTROL&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN||msg.message==WM_KEYUP||msg.message==WM_SYSKEYUP))refreshAutoSelectControl();
    if(inspector.composing&&msg.hwnd==inspector.composingWindow)return false;
    if(GetFocus()==ctl(TransformSampling)){if(samplingKey(msg))return true;if(SendMessage(ctl(TransformSampling),CB_GETDROPPEDSTATE,0,0)||!(GetKeyState(VK_CONTROL)&0x8000))return false;}
    if(brushParameterKey(msg))return true;
    if(retouchParameterKey(msg))return true;
    if(inspectorKey(msg))return true;
    if(handleTransformKey(msg))return true;
    if(gradientKey(msg))return true;
    if(pixelDragKey(msg))return true;
    if(app.brushTipDrag&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN||msg.message==WM_KEYUP||msg.message==WM_SYSKEYUP)){
        if(msg.wParam==VK_ESCAPE&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN))finishBrushTip(true,true);
        else if(msg.wParam==VK_SHIFT)updateBrushTip(app.brushPointer,msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN);
        return true;
    }
    if((msg.message==WM_SYSKEYDOWN||msg.message==WM_SYSKEYUP)&&msg.wParam==VK_MENU&&GetFocus()==app.canvas&&brushTool())refreshBrushPointer();
    if(app.samplingColor&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)){if(msg.wParam==VK_ESCAPE)finishColorSampling(true);return true;}
    if((msg.message==WM_SYSKEYDOWN||msg.message==WM_SYSKEYUP)&&msg.wParam==VK_MENU&&GetFocus()==app.canvas&&(app.tool==BrushTool||app.tool==EraseTool||app.tool==CloneTool||app.tool==HealingTool))return true;
    if(app.visibilityBefore&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)){if(msg.wParam==VK_ESCAPE)finishVisibility(true);return true;}
    if(chrome::suppressAltMenu&&msg.message==WM_SYSKEYUP&&msg.wParam==VK_MENU){chrome::suppressAltMenu=false;if(chrome::layerDrag.active)chrome::updateLayerDrop(chrome::layerDrag.point);return true;}
    if(chrome::effectDrag.pending){if(msg.wParam==VK_ESCAPE&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN))chrome::cancelEffectDrag();return true;}
    if(chrome::maskDrag.pending&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN||msg.message==WM_KEYUP||msg.message==WM_SYSKEYUP)){if(msg.wParam==VK_ESCAPE&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN))chrome::cancelMaskDrag();return true;}
    if(chrome::layerDrag.pending&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN||msg.message==WM_KEYUP||msg.message==WM_SYSKEYUP)){
        if(msg.wParam==VK_ESCAPE)chrome::cancelLayerDrag();else if(msg.wParam==VK_MENU&&chrome::layerDrag.active)chrome::updateLayerDrop(chrome::layerDrag.point);return true;
    }
    if(shapeKey(msg))return true;
    if(rangeKey(msg))return true;
    if(marquee.drag&&GetFocus()==app.canvas){if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE){cancelMarquee();refreshMarquee();return true;}if(msg.wParam==VK_SHIFT||msg.wParam==VK_MENU||msg.wParam==VK_CONTROL){updateMarquee(marquee.drag->pointer);refreshMarquee();return true;}}
    if(lassoKey(msg))return true;
    if((app.tool==MarqueeTool||app.tool==WandTool)&&GetFocus()==app.canvas&&(msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN||msg.message==WM_KEYUP||msg.message==WM_SYSKEYUP)){
        if((msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)&&msg.wParam==VK_ESCAPE&&marquee.drag){cancelMarquee();refreshMarquee();return true;}
        if(msg.wParam==VK_SHIFT||msg.wParam==VK_MENU){if(marquee.drag)updateMarquee(marquee.drag->pointer);refreshMarquee();return true;}
        if(app.tool==MarqueeTool&&msg.message==WM_KEYDOWN&&msg.wParam==VK_TAB&&shortcutCommand({VK_TAB,0},app.shortcuts)==CycleToolMode&&!(GetKeyState(VK_CONTROL)&0x8000)&&!(GetKeyState(VK_MENU)&0x8000)){cancelMarquee();marquee.shape=marquee.shape==MarqueeShape::Rectangle?MarqueeShape::Ellipse:MarqueeShape::Rectangle;refreshMarquee();return true;}
    }
    if(app.tool==CropTool&&GetFocus()==app.canvas){
        if((msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)&&msg.wParam==VK_ESCAPE){cancelCrop();return true;}
        if((msg.message==WM_KEYDOWN||msg.message==WM_SYSKEYDOWN)&&msg.wParam==VK_RETURN){applyCrop();return true;}
        if(msg.wParam==VK_MENU||msg.wParam==VK_CONTROL){if(crop.drag)moveCropDrag(crop.pointer);if(msg.wParam==VK_MENU)return true;}
    }
    if(msg.message!=WM_KEYDOWN&&msg.message!=WM_SYSKEYDOWN)return false;
    // Native list navigation takes precedence; editor text keeps native shortcuts.
    if(GetFocus()==app.list&&(msg.wParam==VK_UP||msg.wParam==VK_DOWN||msg.wParam==VK_HOME||msg.wParam==VK_END||msg.wParam==VK_ESCAPE||
        ((GetKeyState(VK_CONTROL)&0x8000)&&!(GetKeyState(VK_MENU)&0x8000)&&(msg.wParam=='A'||msg.wParam==VK_SPACE)))){SendMessage(app.list,msg.message,msg.wParam,msg.lParam);return true;}
    wchar_t cls[64]={};GetClassName(GetFocus(),cls,64);bool editFocus=_wcsicmp(cls,L"Edit")==0;int k=int(msg.wParam);
    if(editFocus&&shortcutCommand(currentShortcut(k),app.shortcuts)==CommandPalette){if(!(msg.lParam&(LPARAM(1)<<30)))command(CommandPalette);return true;}
    if(editFocus&&GetDlgCtrlID(GetFocus())==ShapeParameter&&k==VK_RETURN){shapeControl(ShapeParameter,EN_KILLFOCUS);SetFocus(app.canvas);return true;}
    if(editFocus&&retouchTool()&&GetDlgCtrlID(GetFocus())==RetouchRadius&&k==VK_RETURN){retouchControl(RetouchRadius);SetFocus(app.canvas);return true;}
    if(editFocus&&GetDlgCtrlID(GetFocus())==ObjectEdge&&k==VK_RETURN){wandChoice(ObjectEdge);SetFocus(app.canvas);return true;}
    if(editFocus){if(k==VK_RETURN){if(GetDlgCtrlID(GetFocus())==BrushOpacity){app.brushOpacity=std::clamp(int(GetDlgItemInt(app.window,BrushOpacity,nullptr,FALSE)),1,100)/100.;set(BrushOpacity,std::to_wstring(int(std::lround(app.brushOpacity*100))));SetFocus(app.canvas);}else if(GetDlgCtrlID(GetFocus())==BrushHardness){app.brushHardness=std::clamp(int(GetDlgItemInt(app.window,BrushHardness,nullptr,FALSE)),0,100)/100.;set(BrushHardness,std::to_wstring(int(std::lround(app.brushHardness*100))));SetFocus(app.canvas);}else if(GetDlgCtrlID(GetFocus())==BrushSmoothing){app.brushSmoothing=std::clamp(int(GetDlgItemInt(app.window,BrushSmoothing,nullptr,FALSE)),0,100);set(BrushSmoothing,std::to_wstring(int(app.brushSmoothing)));SetFocus(app.canvas);}else if(GetDlgCtrlID(GetFocus())==BrushSize){app.brushDiameter=std::clamp(int(GetDlgItemInt(app.window,BrushSize,nullptr,FALSE)),1,2000);set(BrushSize,std::to_wstring(app.brushDiameter));SetFocus(app.canvas);}else command(Apply);refreshBrushPointer();return true;}return false;}
    if(retouch&&k==VK_ESCAPE&&!currentShortcut(k).modifiers){finishRetouch(true);return true;}
    if((app.dragging||app.brushFinishing)&&k==VK_ESCAPE){
        if(app.brushBefore)return cancelBrushStroke();
        if(app.moveBefore){app.doc=*app.moveBefore;app.dragChanged=false;finishDrag();requestRender();return true;}return false;
    }
    if(nudgePixelsKey(k))return true;
    if(k>=VK_NUMPAD0&&k<=VK_NUMPAD9)k='0'+k-VK_NUMPAD0;
    if(k==VK_ADD)k=VK_OEM_PLUS;if(k==VK_SUBTRACT)k=VK_OEM_MINUS;
    auto chord=currentShortcut(k);if(GetKeyState(VK_LWIN)&0x8000||GetKeyState(VK_RWIN)&0x8000)return false;
    // Idle canvas Escape dismisses the outline. Draft/gesture cancellation above
    // and native text/list navigation keep their existing priority.
    if(k==VK_ESCAPE&&!chord.modifiers&&GetCapture()!=app.canvas&&!app.brushFinishing&&app.doc.pixelSelection&&(GetFocus()==app.canvas||GetFocus()==app.window)){
        if(!(msg.lParam&(LPARAM(1)<<30)))command(PixelDeselect);return true;
    }
    int id=shortcutCommand(chord,app.shortcuts);
    if((id==CycleToolMode||id==CycleShape)&&(GetFocus()!=app.canvas||bool(msg.lParam&(LPARAM(1)<<30))))return GetFocus()==app.canvas;
    if(id==Duplicate&&app.doc.pixelSelection)id=LayerViaCopy;
    if(!id&&chord.key==VK_OEM_PLUS&&chord.modifiers==5&&shortcutChord(*shortcutDefinition(ZoomIn),app.shortcuts)==ShortcutChord{VK_OEM_PLUS,1})id=ZoomIn;
    if(id==CanvasOnly&&!editFocus&&_wcsicmp(cls,L"ComboBox")!=0&&GetAncestor(GetFocus(),GA_ROOT)==app.window){if(!(msg.lParam&(LPARAM(1)<<30)))command(id);return true;}
    if(k==VK_ESCAPE&&!chord.modifiers&&app.canvasOnly&&!app.doc.pixelSelection){command(CanvasOnly);return true;}
    if(id){
        if((id==CopyClipboard||id==CutClipboard||id==PasteClipboard||id==CopyMergedClipboard)&&(msg.lParam&(LPARAM(1)<<30)))return true;
        bool selectionButtonFocus=id==DeleteLayer&&app.doc.pixelSelection&&GetParent(GetFocus())==app.window&&
            (_wcsicmp(cls,L"Button")==0||_wcsicmp(cls,TRACKBAR_CLASS)==0);
        if(!(chord.modifiers&(ShortcutCtrl|ShortcutAlt))&&GetFocus()!=app.canvas&&GetFocus()!=app.window&&GetFocus()!=app.list&&!selectionButtonFocus)return false;
        if(chord.modifiers&ShortcutAlt)chrome::suppressAltMenu=true;
        // One physical press performs one contextual delete. Auto-repeat must
        // never fall through from deselecting to deleting the mask/layer.
        if(id==DeleteLayer&&(msg.lParam&(LPARAM(1)<<30)))return true;
        if((id==DeleteLayer||id==PixelDeselect)&&(GetCapture()==app.canvas||app.brushFinishing))return true;
        if(id==DeleteLayer&&!effectSelected()&&app.doc.pixelSelection)id=PixelDeselect;else if(id==DeleteLayer&&!effectSelected()&&maskSelected())id=DeleteMask;
        command(id);return true;}
    return false;
}
#include "ole_virtual_test_data.h"
#include "tool_header_ui_tests.h"
#include "../tests/image_decode_fixtures.h"
static void dispatchEditorMessage(MSG& message){if(key(message))return;TranslateMessage(&message);DispatchMessage(&message);}
// Keep independent regression suites out of the large legacy smoke frame.
// Modal menu -> command -> editor call chains need their normal UI stack space.
#include "wand_flicker_ui_tests.h"
#include "subject_ui_tests.h"
template<class Check,class Wait> __declspec(noinline) static void smokeImportChecks(Check& check,std::ofstream& log,Wait& waitForDisplay){
    (void)log;
    #include "import_ui_tests.h"
    #include "image_decode_ui_tests.h"
    #include "new_canvas_ui_tests.h"
}
template<class Check,class Wait> __declspec(noinline) static void smokeImportFirstChecks(Check& check,std::ofstream& log,Wait& waitForDisplay){
    #include "import_first_ui_tests.h"
}
template<class Check,class Wait> __declspec(noinline) static void smokeTypeChecks(Check& check,std::ofstream& log,Wait& waitForDisplay){
    #include "type_ui_tests.h"
}
#include "camera_raw_scope_ui_tests.h"
template<class Check> __declspec(noinline) static void smokeRawChecks(Check& check,std::ofstream& log){
    #include "camera_raw_ui_tests.h"
}
// Keep the large, long-running smoke suite's stack frame independent of the
// brush fixture. Camera Raw scope checks allocate their own substantial frames.
template<class Check,class Wait,class Mouse> __declspec(noinline) static void smokeBrushCanvasChecks(Check& check,std::ofstream& log,Wait& waitForDisplay,Mouse& mouse){
    #include "brush_canvas_ui_tests.h"
}
template<class Check,class Wait,class Mouse> __declspec(noinline) static void smokeMaskCanvasChecks(Check& check,std::ofstream& log,Wait& waitForDisplay,Mouse& mouse){
    #include "mask_canvas_ui_tests.h"
}
template<class Check,class Wait,class Mouse> __declspec(noinline) static void smokeFreshMaskChecks(Check& check,std::ofstream& log,Wait& waitForDisplay,Mouse& mouse){
    #include "fresh_mask_ui_tests.h"
}
struct BrushFollowProducer {
    HWND target; const std::array<POINT,60>* points; std::array<std::atomic<long long>,60>* sent; std::atomic<bool>* done;
    std::chrono::steady_clock::time_point epoch; int period;
    void operator()() const {
        for(int i=1;i<60;++i){std::this_thread::sleep_until(epoch+std::chrono::milliseconds(period*i));(*sent)[i].store(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-epoch).count(),std::memory_order_release);PostMessage(target,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM((*points)[i].x,(*points)[i].y));}
        done->store(true,std::memory_order_release);PostMessage(target,WM_LBUTTONUP,0,MAKELPARAM(points->back().x,points->back().y));
    }
};
template<class Check,class Wait,class Set> __declspec(noinline) static void smokeBrushFollowChecks(Check& check,std::ofstream& log,Wait& waitForDisplay,Set& set){
    #include "brush_follow_ui_tests.h"
}
template<class Check,class Wait> __declspec(noinline) static void smokeExportChecks(Check& check,Wait& waitForDisplay){
    #include "export_ui_tests.h"
}
#include "raw_develop_ui_tests.h"
#include "raw_virtual_drop_ui_tests.h"
#include "psd_editable_crop_ui_tests.h"
#include "large_canvas_ui_tests.h"
#include "dialog_layout_ui_tests.h"
static void smokeChecks(){
    // Legacy whole-layer press tests explicitly exercise the supported hidden-
    // handles Move workflow. Dedicated tests below exercise enabled handles.
    app.showsTransformControls=false;refreshHandleControls();
    std::ofstream log(app.smokePath.wstring()+L".checks.txt");
    log<<"START common-color20="<<(app.commonColors[19]?int(*app.commonColors[19]):-1)<<"\n";log<<"START panel-width="<<app.panelWidth<<" shortcuts="<<app.shortcuts.size()<<" shortcut-brush="<<shortcutChord(*shortcutDefinition(BrushTool),app.shortcuts).key<<"\n";app.shortcuts.clear();refreshShortcutMenus(editorMenu());
    log<<"START jpeg-quality="<<loadJPEGQuality(jpegQualityPath())<<"\n";
    log<<"START import-size="<<int(app.importSize)<<"\n";
    log<<"START auto-select="<<int(app.transformAutoSelect)<<"\n";
    log<<"START snap="<<int(app.snapPreference.enabled)<<" layers="<<int(app.snapPreference.layers)<<" bounds="<<int(app.snapPreference.bounds)<<"\n";
    log<<"START guides rulers="<<int(app.showsRulers)<<" visible="<<int(app.showsGuides)<<" locked="<<int(app.locksGuides)<<" snap="<<int(app.snapPreference.guides)<<"\n";
    log<<"START grid visible="<<int(app.showsGrid)<<" snap="<<int(app.snapPreference.grid)<<" spacing="<<app.layoutGrid.spacing<<" subdivisions="<<app.layoutGrid.subdivisions<<" preset="<<int(app.gridAppearance.preset)<<" style="<<int(app.gridAppearance.style)<<" opacity="<<app.gridAppearance.opacity<<" custom="<<app.gridAppearance.custom<<"\n";
    log<<"START recent-projects="<<recentProjects.visible().size()<<" recent-load-ok="<<int(!recentProjectsLoadFailed)<<"\n";log<<"START workspace canvas-only="<<int(app.canvasOnly)<<" pixel-grid="<<int(app.showsPixelGrid)<<"\n";app.showsPixelGrid=true;
    app.showsGrid=false;app.layoutGrid={};app.gridAppearance={};app.showsRulers=false;app.showsGuides=true;app.locksGuides=false;app.snapPreference={false,true,true};app.transformAutoSelect=false;refreshAutoSelectControl();refreshSnapMenus();refreshGuideMenus();
    int checks=app.startupHeaderChecks;{std::ifstream startup(app.smokePath.wstring()+L".startup.checks.txt");log<<startup.rdbuf();}
    auto check=[&](bool ok,const char* label){if(!ok)throw std::runtime_error(std::string("UI test failed: ")+label);++checks;log<<"PASS "<<label<<"\n";log.flush();};
    if(app.smokeLargeCanvasOnly){
        if(GetEnvironmentVariableW(L"COMPOSITOR_TEST_200MP",nullptr,0)){
            const auto file=app.smokePath.parent_path()/L"200mp.png";
            {
                Image source(20000,10000);
                source.at(19999,9999)=solid(19,43,71);
                savePNG(source,file);
            }
            auto original=loadImage(file);
            check(original.width==20000&&original.height==10000&&original.at(19999,9999).r==19,
                "200 megapixel PNG exports and decodes the last pixel");
        }
        check(app.history.undoCommand()==DeleteLayer&&historyCaption(Undo).find(tr(shortcutDefinition(DeleteLayer)->title))!=std::wstring::npos,
            "localized undo caption identifies the last layer deletion");
        command(Undo);
        check(app.history.redoCommand()==DeleteLayer&&app.history.undoCommand()==Duplicate,
            "undo moves its action name to redo while revealing the preceding edit");
        command(Redo);
        check(!app.history.canRedo()&&app.history.undoCommand()==DeleteLayer,
            "redo restores the action name and empties the redo list");
        smokeLargeCanvas(check,log);
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    if(app.smokePSDCropOnly){
        smokePSDEditableCrop(check,log);
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    if(app.smokeVirtualRawOnly){
        smokeVirtualRawChecks(check,log);
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    if(app.smokeTabsOnly){
        #include "project_tab_reorder_ui_tests.h"
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    smokeHiddenToolHeaders(check,log);
    check(GetClassLongPtr(app.window,GCLP_HICON)!=0&&GetClassLongPtr(app.window,GCLP_HICONSM)!=0&&FindResource(app.instance,MAKEINTRESOURCE(101),RT_GROUP_ICON),"executable embeds and loads large and small app icons");
    MENUINFO menuInfo{sizeof(menuInfo)};menuInfo.fMask=MIM_BACKGROUND;GetMenuInfo(editorMenu(),&menuInfo);
    check(menuInfo.hbrBack==darkmenu::resources.brush,"menu bar uses dark background brush");
    auto mnemonic=SendMessage(app.window,WM_MENUCHAR,MAKEWPARAM(L'F',0),LPARAM(editorMenu()));
    check(HIWORD(mnemonic)==MNC_EXECUTE&&LOWORD(mnemonic)==0,"localized File mnemonic remains available on owner-drawn bar");
    HMENU viewMenu=GetSubMenu(editorMenu(),6);RECT menuRect{};GetMenuItemRect(app.window,editorMenu(),6,&menuRect);
    // Park the physical pointer outside the popup so hover cannot select a
    // different starting item before scripted Down keys. Observe the highlighted
    // row instead of assuming that no row is selected. Restore it
    // before continuing other native-window checks.
    POINT menuPointer{};bool restoreMenuPointer=GetCursorPos(&menuPointer)!=FALSE;RECT menuWindowRect{};GetWindowRect(app.window,&menuWindowRect);SetCursorPos(menuWindowRect.left+4,menuWindowRect.top+4);
    SetForegroundWindow(app.window);
    SetTimer(app.window,78,25,[](HWND w,UINT,UINT_PTR, DWORD){
        HWND popup=nullptr;for(;;){popup=FindWindowEx(nullptr,popup,L"#32768",nullptr);if(!popup)break;DWORD pid=0;GetWindowThreadProcessId(popup,&pid);if(pid==GetCurrentProcessId())break;}if(!popup)return;
        // Observe the native highlighted row after each real queued key. Popup
        // initialization/hover can start at any item; a fixed Down count is flaky.
        auto view=GetSubMenu(editorMenu(),6);int selected=-1;for(int i=0;i<GetMenuItemCount(view);++i)if(GetMenuState(view,i,MF_BYPOSITION)&MF_HILITE){selected=int(GetMenuItemID(view,i));break;}
        if(selected!=Actual){PostMessage(popup,WM_KEYDOWN,VK_DOWN,0);return;}
        KillTimer(w,78);try{smokeCapture(app.smokePath.wstring()+L".menu.png",popup);}catch(...){EndMenu();return;}PostMessage(popup,WM_KEYDOWN,VK_RETURN,0);
    });
    SetTimer(app.window,79,1500,[](HWND w,UINT,UINT_PTR,DWORD){KillTimer(w,79);EndMenu();});
    int menuChoice=TrackPopupMenu(viewMenu,TPM_RETURNCMD|TPM_LEFTALIGN,menuRect.left,menuRect.bottom,0,app.window,nullptr);KillTimer(app.window,78);KillTimer(app.window,79);
    if(restoreMenuPointer)SetCursorPos(menuPointer.x,menuPointer.y);
    log<<"MENU choice="<<menuChoice<<" expected="<<Actual<<"\n";log.flush();
    #include "scroll_menu_ui_tests.h"
    check(menuChoice==Actual,"native dark popup keyboard navigation selects 100 percent command");
    check(fs::exists(app.smokePath.wstring()+L".menu.png"),"native popup screenshot captured");
    Language targetLanguage=language();Document before=app.doc;auto pixels=composite(before);bool undo=app.history.canUndo(),redo=app.history.canRedo();
    set(Name,L"尚未应用 Pending 123");set(PosX,L"123.50");double zoom=app.zoom;
    command(targetLanguage==Language::English?LanguageChinese:LanguageEnglish);
    check(text(ctl(Open))==tr(L"Open"),"toolbar changes language immediately");
    check(text(ctl(Name))==L"尚未应用 Pending 123"&&text(ctl(PosX))==L"123.50","language switch preserves pending inspector input");
    check(app.doc.revision==before.revision&&app.doc.active==before.active&&app.doc.layers.back().name==before.layers.back().name,"language switch preserves document name, revision and selection");
    check(app.history.canUndo()==undo&&app.history.canRedo()==redo&&app.zoom==zoom,"language switch preserves undo state and zoom");
    auto after=composite(app.doc);check(after.pixels.size()==pixels.pixels.size()&&memcmp(after.pixels.data(),pixels.pixels.data(),pixels.pixels.size()*4)==0,"language switch leaves composited pixels unchanged");
    int selected=int(SendMessage(ctl(BlendSelect),CB_GETCURSEL,0,0));wchar_t blend[128]={};SendMessage(ctl(BlendSelect),CB_GETLBTEXT,selected,LPARAM(blend));
    check(selected==int(app.active()->blend)&&std::wstring(blend)==tr(wide(BlendNames[selected]).c_str()),"localized blend label retains model enum");
    auto checked=GetMenuState(GetSubMenu(editorMenu(),7),language()==Language::English?LanguageEnglish:LanguageChinese,MF_BYCOMMAND);
    check((checked&MF_CHECKED)!=0,"language menu radio follows current language");
    check(loadLanguage(app.settingsPath,targetLanguage)==language(),"runtime language choice saved to portable settings");
    command(targetLanguage==Language::English?LanguageEnglish:LanguageChinese);
    check(language()==targetLanguage&&text(ctl(Open))==tr(L"Open"),"switch back restores requested UI language");
    check(loadLanguage(app.settingsPath,targetLanguage==Language::English?Language::SimplifiedChinese:Language::English)==targetLanguage,"settings reload restores last selected language");
    sync();auto base=app.doc.revision;command(Invert);auto inverted=composite(app.doc);command(Undo);auto restored=composite(app.doc);
    check(app.doc.revision==base&&memcmp(restored.pixels.data(),pixels.pixels.data(),pixels.pixels.size()*4)==0,"undo still restores exact pixels after language switching");
    command(Redo);auto redone=composite(app.doc);check(memcmp(redone.pixels.data(),inverted.pixels.data(),redone.pixels.size()*4)==0,"redo works after language switching");command(Undo);
    auto waitForDisplay=[&]{
        auto deadline=GetTickCount64()+5000;
        while(app.displaySerial!=app.renderSerial&&GetTickCount64()<deadline){
            MsgWaitForMultipleObjects(0,nullptr,FALSE,20,QS_ALLINPUT);MSG message;
            while(PeekMessage(&message,nullptr,0,0,PM_REMOVE))dispatchEditorMessage(message);
        }
        return app.displaySerial==app.renderSerial;
    };
    auto slider=[&](int pos,int event){SendMessage(ctl(Opacity),TBM_SETPOS,TRUE,pos);SendMessage(app.window,WM_HSCROLL,MAKEWPARAM(event,pos),LPARAM(ctl(Opacity)));};
    // Adapted from LayerAppearanceTests.hoverPreviewIsTemporaryAndNeverChangesSavedState.
    app.history.clear();auto blendBefore=app.active()->blend;auto blendRevision=app.doc.revision;auto blendImage=app.active()->image;
    beginBlend();bool previewOnly=true;
    for(int i=0;i<BlendCount;++i){previewBlend(i);auto shown=displayDocument();previewOnly&=shown.layers[shown.active].blend==Blend(i)&&app.active()->blend==blendBefore&&app.doc.revision==blendRevision&&!app.history.canUndo()&&app.active()->image==blendImage;}
    check(previewOnly,"all 24 hover previews leave document, source pixels, revision and history unchanged");
    check(waitForDisplay(),"worker displays temporary blend preview");auto blendPixels=composite(displayDocument());
    check(memcmp(blendPixels.pixels.data(),app.display->pixels.data(),blendPixels.pixels.size()*4)==0,"temporary blend worker pixels equal preview snapshot");
    auto previewPackage=app.smokePath.parent_path()/L"preview.comp";saveProject(app.doc,previewPackage);
    check(loadProject(previewPackage).layers[app.doc.active].blend==blendBefore,"saving during preview serializes committed blend only");
    cancelBlend();check(!app.blendPreview&&!app.history.canUndo()&&app.active()->blend==blendBefore,"canceling blend preview restores committed mode without undo");
    beginBlend();previewBlend(int(Blend::SoftLight));chooseBlend(int(Blend::SoftLight));command(Undo);
    check(app.active()->blend==blendBefore&&app.doc.revision==blendRevision&&!app.history.canUndo(),"choosing a preview is exactly one undo step");
    command(Redo);check(app.active()->blend==Blend::SoftLight,"blend choice redo restores chosen mode");command(Undo);
    chooseBlend(int(blendBefore));check(!app.history.canUndo(),"choosing current blend creates no edit");
    app.active()->blend=Blend::Normal;cycleBlend(-1);check(app.active()->blend==Blend::Luminosity,"previous blend wraps from Normal to Luminosity");command(Undo);
    cycleBlend(1);check(app.active()->blend==Blend::Darken,"next blend follows upstream order");command(Undo);app.active()->blend=blendBefore;
    beginBlend();previewBlend(int(Blend::Hue));int priorActive=app.doc.active;app.doc.active=0;chooseBlend(int(Blend::Hue));
    check(app.doc.layers[priorActive].blend==blendBefore&&!app.history.canUndo(),"stale preview cannot commit after active layer changes");app.doc.active=priorActive;sync();
    SendMessage(ctl(BlendSelect),CB_SHOWDROPDOWN,TRUE,0);SendMessage(ctl(BlendSelect),CB_SETCURSEL,int(Blend::Exclusion),0);
    SendMessage(app.window,WM_COMMAND,MAKEWPARAM(BlendSelect,CBN_SELCHANGE),LPARAM(ctl(BlendSelect)));
    check(app.blendPreview==Blend::Exclusion&&app.active()->blend==blendBefore,"native dropdown selection previews without committing");
    SendMessage(app.window,WM_COMMAND,MAKEWPARAM(BlendSelect,CBN_SELENDCANCEL),LPARAM(ctl(BlendSelect)));SendMessage(ctl(BlendSelect),CB_SHOWDROPDOWN,FALSE,0);
    check(!app.blendPreview&&!app.history.canUndo()&&app.active()->blend==blendBefore,"native dropdown cancellation preserves history and blend");
    SendMessage(ctl(BlendSelect),CB_SHOWDROPDOWN,TRUE,0);COMBOBOXINFO blendInfo{sizeof(blendInfo)};GetComboBoxInfo(ctl(BlendSelect),&blendInfo);
    SendMessage(blendInfo.hwndList,LB_SETTOPINDEX,0,0);RECT blendItem{};SendMessage(blendInfo.hwndList,LB_GETITEMRECT,int(Blend::Burn),LPARAM(&blendItem));
    LPARAM hit=MAKELPARAM((blendItem.left+blendItem.right)/2,(blendItem.top+blendItem.bottom)/2);
    SendMessage(blendInfo.hwndList,WM_MOUSEMOVE,0,hit);
    check(app.blendPreview==Blend::Burn&&app.active()->blend==blendBefore,"native list mouse hover previews without a selection click");
    RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".blends.png",blendInfo.hwndList);
    SendMessage(blendInfo.hwndList,WM_LBUTTONDOWN,MK_LBUTTON,hit);SendMessage(blendInfo.hwndList,WM_LBUTTONUP,0,hit);
    check(!app.blendTracking&&app.active()->blend==Blend::Burn,"native list mouse click commits chosen blend");command(Undo);
    check(app.active()->blend==blendBefore&&!app.history.canUndo(),"native blend mouse click has exactly one undo entry");
    BYTE originalKeys[256],shiftKeys[256]={};GetKeyboardState(originalKeys);shiftKeys[VK_SHIFT]=0x80;SetKeyboardState(shiftKeys);HWND priorFocus=GetFocus();
    MSG shortcut{};shortcut.message=WM_KEYDOWN;shortcut.wParam=VK_OEM_PLUS;SetFocus(ctl(Name));
    bool ignoredInText=!key(shortcut)&&app.active()->blend==blendBefore;SetFocus(app.canvas);bool shortcutUsed=key(shortcut);
    SetKeyboardState(originalKeys);SetFocus(priorFocus);
    check(ignoredInText&&shortcutUsed&&int(app.active()->blend)==(int(blendBefore)+1)%BlendCount,"Shift plus cycles from canvas and does not consume text-field typing");command(Undo);
    app.history.clear();
    app.history.clear();double oldOpacity=app.active()->opacity;base=app.doc.revision;
    slider(30,TB_THUMBTRACK);check(app.active()->opacity==.30&&app.opacityBefore.has_value(),"thumb tracking updates opacity before mouse release");
    check(waitForDisplay(),"worker displays intermediate opacity while thumb remains down");
    auto opacityPixels=composite(app.doc);check(memcmp(opacityPixels.pixels.data(),app.display->pixels.data(),opacityPixels.pixels.size()*4)==0,"live opacity preview equals exported composite");
    slider(55,TB_THUMBTRACK);slider(55,TB_THUMBPOSITION);slider(55,TB_ENDTRACK);command(Undo);
    check(app.active()->opacity==oldOpacity&&app.doc.revision==base&&!app.history.canUndo(),"entire opacity drag is one undo step");
    command(Redo);check(app.active()->opacity==.55,"opacity redo restores final slider position");command(Undo);
    slider(20,TB_THUMBTRACK);slider(int(oldOpacity*100),TB_THUMBTRACK);slider(int(oldOpacity*100),TB_ENDTRACK);
    check(app.doc.revision==base&&!app.history.canUndo(),"returning slider to original value creates no undo step");
    int photoIndex=app.doc.active;auto photo=app.active()->image;Image photoCopy=*photo;
    command(NewPaintLayer);check(app.doc.active==photoIndex+1&&app.tool==BrushTool&&!app.active()->image,"new paint layer is selected above image and activates brush");
    app.history.clear();auto paintStart=app.doc.revision;
    auto mouse=[&](UINT event,int x,int y){double ox,oy;canvasOrigin(ox,oy);SendMessage(app.canvas,event,event==WM_LBUTTONUP?0:MK_LBUTTON,MAKELPARAM(int(ox+x*app.zoom),int(oy+y*app.zoom)));};
    if(app.smokeSubjectOnly){smokeSubjectChecks(check,log,waitForDisplay);log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;}
    if(app.smokeCropOnly){
        #include "crop_ui_tests.h"
        #include "crop_window_ui_tests.h"
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    if(app.smokeContextOnly){
        #include "layer_context_ui_tests.h"
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    if(app.smokeStatusOnly){
        #include "status_task_ui_tests.h"
        smokeExportChecks(check,waitForDisplay);
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";app.savedRevision=app.doc.revision;return;
    }
    if(app.smokeLayerScrollOnly){
        #include "layer_scrollbar_ui_tests.h"
        #include "canvas_thumbnail_ui_tests.h"
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    if(app.smokeLayoutOnly){smokeDialogLayouts(check,log,waitForDisplay);log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;}
    if(app.smokeTypeOnly){smokeTypeChecks(check,log,waitForDisplay);log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;}
    if(app.smokeFreshMaskOnly){smokeFreshMaskChecks(check,log,waitForDisplay,mouse);log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;}
    if(app.smokeBrushFollowOnly){
        smokeBrushFollowChecks(check,log,waitForDisplay,set);
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    if(app.smokeBrushOnly){
        #include "brush_input_ui_tests.h"
        smokeBrushCanvasChecks(check,log,waitForDisplay,mouse);
        smokeMaskCanvasChecks(check,log,waitForDisplay,mouse);
        #include "brush_sliders_ui_tests.h"
        #include "clone_retouch_controls_ui_tests.h"
        #include "brush_controls_ui_tests.h"
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    if(app.smokeImportFirstOnly){smokeImportFirstChecks(check,log,waitForDisplay);log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;}
    if(app.smokeImportOnly){
        smokeImportChecks(check,log,waitForDisplay);
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    if(app.smokeDistortOnly){
        #include "distort_ui_tests.h"
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    if(app.smokeDevelopOnly){smokeDevelopChecks(check,log,waitForDisplay);log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;}
    if(app.smokeRawOnly){
        smokeRawChecks(check,log);
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    if(app.smokeExternalOnly){
        #include "project_external_ui_tests.h"
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    if(app.smokeSaveOnly){
        #include "project_save_ui_tests.h"
        log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";return;
    }
    mouse(WM_LBUTTONDOWN,250,200);const Image* strokePixels=app.active()->image.get();bool stable=true;
    for(int x=260;x<=400;x+=10){mouse(WM_MOUSEMOVE,x,200);stable&=strokePixels==app.active()->image.get();}
    auto painted=composite(app.doc);check(stable&&app.dragging&&app.displaySerial==app.renderSerial&&memcmp(painted.pixels.data(),app.display->pixels.data(),painted.pixels.size()*4)==0,"continuous mouse stroke keeps one image buffer and updates preview before release");
    mouse(WM_LBUTTONUP,400,200);command(Undo);check(app.doc.revision==paintStart&&!app.active()->image&&!app.history.canUndo(),"whole brush gesture undoes in one step");command(Redo);
    auto paintedLayer=app.active()->image;command(EraseTool);mouse(WM_LBUTTONDOWN,250,200);for(int x=260;x<=400;x+=10)mouse(WM_MOUSEMOVE,x,200);mouse(WM_LBUTTONUP,400,200);
    check(app.active()->image->at(320,200).a==0&&memcmp(photoCopy.pixels.data(),photo->pixels.data(),photoCopy.pixels.size()*4)==0,"eraser clears paint without changing underlying imported-image pixels");
    command(Undo);check(app.active()->image==paintedLayer,"eraser undo restores painted image");command(Redo);
    check(waitForDisplay(),"undo and redo worker results settle to newest edit");
    auto finalPixels=composite(app.doc);check(memcmp(finalPixels.pixels.data(),app.display->pixels.data(),finalPixels.pixels.size()*4)==0,"older worker frame cannot replace final stroke or redo preview");
    app.doc=before;app.history.clear();command(MoveTool);
    double dragOpacity=app.active()->opacity;RECT thumbRect={},channelRect={};SendMessage(ctl(Opacity),TBM_GETTHUMBRECT,0,LPARAM(&thumbRect));SendMessage(ctl(Opacity),TBM_GETCHANNELRECT,0,LPARAM(&channelRect));
    int thumbY=(thumbRect.top+thumbRect.bottom)/2;SendMessage(ctl(Opacity),WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM((thumbRect.left+thumbRect.right)/2,thumbY));
    SendMessage(ctl(Opacity),WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(channelRect.left+(channelRect.right-channelRect.left)/4,thumbY));
    bool nativeTracking=app.opacityBefore.has_value()&&app.active()->opacity!=dragOpacity;SendMessage(ctl(Opacity),WM_LBUTTONUP,0,MAKELPARAM(channelRect.left+(channelRect.right-channelRect.left)/4,thumbY));command(Undo);
    check(nativeTracking&&app.active()->opacity==dragOpacity&&!app.history.canUndo(),"dark slider native mouse drag previews immediately and undoes in one step");
    check(IsWindowVisible(ctl(PosX))&&!IsWindowVisible(ctl(BrushSize))&&text(ctl(1005))==tr(L"Move"),"move tool exposes transform header only");
    command(BrushTool);check(!IsWindowVisible(ctl(PosX))&&IsWindowVisible(ctl(BrushSize))&&IsWindowVisible(ctl(NewPaintLayer))&&text(ctl(1005))==tr(L"Brush"),"brush exposes radius and separate paint-layer action");
    command(EraseTool);check(text(ctl(1005))==tr(L"Eraser")&&text(ctl(Status)).find(tr(L"Erase target: "))!=std::wstring::npos,"eraser header and status identify target layer");
    command(targetLanguage==Language::English?LanguageChinese:LanguageEnglish);check(text(ctl(1005))==tr(L"Eraser"),"language switch retains contextual tool header");command(targetLanguage==Language::English?LanguageEnglish:LanguageChinese);
    // Isolate the ownership assertion from the asynchronous renderer releasing
    // its previous document. Exercise the same production thumbnail cache.
    auto thumbProbe=*app.active();thumbProbe.id=newID();thumbProbe.x=thumbProbe.y=0;thumbProbe.width=app.doc.width;thumbProbe.height=app.doc.height;thumbProbe.rotation=0;thumbProbe.flipX=thumbProbe.flipY=false;thumbProbe.image=std::make_shared<Image>(1,1);thumbProbe.image->at(0,0)=solid(249,148,53);auto count=thumbProbe.image.use_count();auto thumb=chrome::thumbnail(thumbProbe).at(28,22);
    check(thumb.a==255&&thumb.r==249&&thumb.g==148&&thumb.b==53,"thumbnail displays layer source pixels without applying layer opacity");
    check(thumbProbe.image.use_count()==count,"thumbnail cache does not retain shared source images or force stroke copies");chrome::thumbnails.erase(thumbProbe.id);
    auto originalVisibility=app.active()->visible;int row=int(app.doc.layers.size())-1-app.doc.active;RECT rowRect;SendMessage(app.list,LB_GETITEMRECT,row,LPARAM(&rowRect));
    SendMessage(app.list,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(app.u(15),rowRect.top+app.u(25)));SendMessage(app.list,WM_LBUTTONUP,0,MAKELPARAM(app.u(15),rowRect.top+app.u(25)));
    check(app.active()->visible!=originalVisibility,"thumbnail eye hit target toggles selected layer visibility");command(Undo);check(app.active()->visible==originalVisibility,"eye toggle remains undoable");
    command(MoveTool);set(Name,L"Pending layout input");set(PosX,L"321.25");auto revision=app.doc.revision;int widthBefore=app.panelWidth;
    SendMessage(ctl(PanelDivider),WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(2,10));SendMessage(ctl(PanelDivider),WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(2-app.u(60),10));SendMessage(ctl(PanelDivider),WM_LBUTTONUP,0,0);
    check(app.panelWidth==std::min(352,widthBefore+60)&&!app.resizingPanel,"native splitter drag resizes and clamps layers panel");
    check(text(ctl(Name))==L"Pending layout input"&&text(ctl(PosX))==L"321.25"&&app.doc.revision==revision,"resizing panel preserves pending inputs and document revision");
    app.panelWidth=312;chrome::saveWidth();app.panelWidth=202;chrome::loadWidth();check(app.panelWidth==312,"panel width persists in portable workspace settings");
    RECT originalWindow;GetWindowRect(app.window,&originalWindow);float originalDpi=app.dpi;int savedLayoutTool=app.tool;auto savedLayoutSmear=smearMode;smearMode=SmearMode::Blur;bool inside=true,separate=true,retouchLabelsFit=true;
    for(int dpi:{96,120,144})for(int width:{202,352})for(int height:{560,760}){
        app.panelWidth=width;RECT window={originalWindow.left,originalWindow.top,originalWindow.left+900*dpi/96,originalWindow.top+height*dpi/96};SendMessage(app.window,WM_DPICHANGED,MAKEWPARAM(dpi,dpi),LPARAM(&window));
        for(int tool:{MoveTool,BrushTool,EraseTool,EyedropperTool,CloneTool,HealingTool,SmearTool,ShapeTool}){app.tool=tool;refreshTools();RECT client;GetClientRect(app.window,&client);std::vector<std::pair<int,RECT>> rects;
            if(retouchTool())for(int label:std::initializer_list<int>{1005,1001,1011,1014,RetouchRadiusLabel})if(IsWindowVisible(ctl(label))){HDC dc=GetDC(ctl(label));auto old=SelectObject(dc,app.font);auto caption=text(ctl(label));SIZE extent{};GetTextExtentPoint32(dc,caption.c_str(),int(caption.size()),&extent);RECT box;GetClientRect(ctl(label),&box);if(extent.cx>box.right)log<<"LABEL clipped tool="<<tool<<" id="<<label<<" dpi="<<dpi<<" textWidth="<<extent.cx<<" fieldWidth="<<box.right<<"\n";retouchLabelsFit&=extent.cx<=box.right;SelectObject(dc,old);ReleaseDC(ctl(label),dc);}
            for(auto control:app.children)if(IsWindowVisible(control)){RECT r;GetWindowRect(control,&r);MapWindowPoints(nullptr,app.window,reinterpret_cast<POINT*>(&r),2);inside&=r.left>=0&&r.top>=0&&r.right<=client.right&&r.bottom<=client.bottom;rects.push_back({GetDlgCtrlID(control),r});}
            for(size_t a=0;a<rects.size();++a)for(size_t b=a+1;b<rects.size();++b){bool palettePair=(rects[a].first==Color&&rects[b].first==BackgroundColor)||(rects[b].first==Color&&rects[a].first==BackgroundColor);RECT overlap;if(!palettePair&&IntersectRect(&overlap,&rects[a].second,&rects[b].second)){separate=false;log<<"LAYOUT overlap ids="<<rects[a].first<<","<<rects[b].first<<" dpi="<<dpi<<" height="<<height<<" panel="<<width<<" tool="<<tool<<"\n";}}
        }
    }
    app.tool=savedLayoutTool;smearMode=savedLayoutSmear;refreshTools();check(inside&&separate&&retouchLabelsFit,"seven tool headers and rail fit short and tall windows at 100/125/150 percent scales with only palette swatch overlap");
    check(text(ctl(Name))==L"Pending layout input"&&text(ctl(PosX))==L"321.25","DPI layout changes preserve pending inspector values");
    app.panelWidth=312;int restoredDpi=int(std::lround(originalDpi*96));SendMessage(app.window,WM_DPICHANGED,MAKEWPARAM(restoredDpi,restoredDpi),LPARAM(&originalWindow));
    Document groupStart=app.doc;app.history.clear();auto originalLayer=app.active()->id;auto originalPixels=app.active()->image;auto ownOpacity=app.active()->opacity;
    command(GroupActive);auto outer=app.active()->id;
    check(app.active()->isGroup&&app.doc.layers[layerIndex(app.doc,originalLayer)].parentID==outer,"Ctrl-G command wraps active layer in a folder without replacing pixels");
    check(!IsWindowEnabled(ctl(BlendSelect))&&IsWindowEnabled(ctl(Opacity))&&IsWindowEnabled(ctl(PosX)),"folder exposes opacity and aggregate transform fields while keeping pass-through blend");
    auto folderRevision=app.doc.revision;chooseBlend(int(Blend::Multiply));command(Fill);
    check(app.active()->blend==Blend::Normal&&!app.active()->image&&app.doc.revision==folderRevision,"folder cannot accidentally become a paint layer or use non-normal blend");
    set(Name,L"Artwork / 测试组");command(Apply);check(app.active()->name==L"Artwork / 测试组","folder rename preserves precise aggregate transform");
    app.history.clear();slider(50,TB_THUMBTRACK);check(waitForDisplay(),"group opacity renders during slider tracking");
    auto groupedComposite=composite(app.doc);check(app.doc.layers[layerIndex(app.doc,originalLayer)].opacity==ownOpacity&&memcmp(groupedComposite.pixels.data(),app.display->pixels.data(),groupedComposite.pixels.size()*4)==0,"group opacity preview preserves child property and matches composite");
    slider(50,TB_ENDTRACK);command(Undo);check(app.active()->opacity==1&&!app.history.canUndo(),"group opacity gesture is one undo step");
    command(NewGroup);auto inner=app.active()->id;command(NewLayer);auto leaf=app.active()->id;
    check(app.active()->parentID==inner&&app.doc.layers[layerIndex(app.doc,inner)].parentID==outer,"new folder and new layer follow selected nested parent");
    app.color=RGB(72,196,167);command(Fill);edit([](Layer& l){l.x=300;l.y=380;l.width=180;l.height=100;});
    int outerRow=-1;for(int i=0;i<int(app.rows.size());++i)if(app.doc.layers[app.rows[i].index].id==outer)outerRow=i;
    RECT folderRect{};SendMessage(app.list,LB_GETITEMRECT,outerRow,LPARAM(&folderRect));auto collapseRevision=app.doc.revision;size_t expandedRows=app.rows.size();
    SendMessage(app.list,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(app.u(36),folderRect.top+app.u(28)));SendMessage(app.list,WM_LBUTTONUP,0,0);
    check(app.active()->id==outer&&app.collapsedGroups.count(outer)&&app.rows.size()==expandedRows-3&&app.doc.revision==collapseRevision,"native folder arrow collapses descendants and selects folder without editing document");
    command(ToggleGroup);check(app.rows.size()==expandedRows,"expanding folder restores nested panel rows");
    #include "layer_refresh_ui_tests.h"
    app.doc.active=layerIndex(app.doc,leaf);sync();app.history.clear();command(MoveOut);
    check(app.active()->parentID==outer,"move-out command promotes nested child one level");command(Undo);
    check(app.active()->parentID==inner&&!app.history.canUndo(),"move-out undo restores exact parent");
    app.doc.active=layerIndex(app.doc,outer);sync();app.history.clear();size_t groupCount=app.doc.layers.size();command(DeleteLayer);
    check(app.doc.layers.size()==groupCount-4&&layerIndex(app.doc,leaf)<0,"delete folder command removes nested subtree");command(Undo);
    check(app.doc.layers.size()==groupCount&&app.doc.layers[layerIndex(app.doc,leaf)].parentID==inner&&!app.history.canUndo(),"delete folder undo restores hierarchy in one step");
    command(Duplicate);auto copyFolder=app.active()->id;check(app.doc.layers.size()==groupCount+4&&copyFolder!=outer&&app.active()->isGroup,"duplicate folder command copies complete subtree");command(Undo);
    app.doc.active=layerIndex(app.doc,outer);sync();app.history.clear();command(Ungroup);
    check(layerIndex(app.doc,outer)<0&&app.doc.layers[layerIndex(app.doc,inner)].parentID.empty()&&app.doc.layers[layerIndex(app.doc,leaf)].parentID==inner,"ungroup removes wrapper and preserves nested folder descendants");command(Undo);
    check(layerIndex(app.doc,outer)>=0&&!app.history.canUndo(),"ungroup undo restores wrapper and parent links");
    app.doc.active=layerIndex(app.doc,inner);sync();auto imported=app.smokePath.parent_path()/L"group-import.png";savePNG(*originalPixels,imported);openPath(imported,true);
    check(app.active()->parentID==inner,"image import enters selected folder");command(Undo);
    app.doc.active=layerIndex(app.doc,outer);sync();auto groupPackage=app.smokePath.parent_path()/L"ui-groups.comp";saveProject(app.doc,groupPackage);auto savedGroups=loadProject(groupPackage);
    check(savedGroups.layers.size()==app.doc.layers.size()&&savedGroups.layers[layerIndex(savedGroups,leaf)].parentID==inner,"UI-created grouped project survives save and reopen");
    command(MoveTool);app.history.clear();auto beforeMove=app.doc;auto childBefore=app.doc.layers[layerIndex(app.doc,originalLayer)];
    mouse(WM_LBUTTONDOWN,320,200);mouse(WM_MOUSEMOVE,350,220);mouse(WM_MOUSEMOVE,380,240);
    check(app.moveBefore.has_value()&&app.doc.layers[layerIndex(app.doc,originalLayer)].x>childBefore.x+50,"folder canvas drag previews visible child movement before mouse release");
    mouse(WM_LBUTTONUP,380,240);command(Undo);
    check(!app.moveBefore&&app.doc.layers[layerIndex(app.doc,originalLayer)].x==childBefore.x&&app.doc.revision==beforeMove.revision&&!app.history.canUndo(),"whole folder drag is one undo step");
    auto box=*activePlacement();set(PosX,number(box.x+20));set(SizeW,number(box.width*1.5));command(Apply);
    check(app.doc.layers[layerIndex(app.doc,originalLayer)].width>childBefore.width*1.4,"folder inspector applies aggregate move and scale to pixels");command(Undo);
    command(Rotate);check(std::abs(app.doc.layers[layerIndex(app.doc,originalLayer)].rotation-childBefore.rotation-90)<.001,"folder rotate command changes child orientation");command(Undo);
    command(FlipX);check(app.doc.layers[layerIndex(app.doc,originalLayer)].flipX!=childBefore.flipX,"folder flip command mirrors child source");command(Undo);
    requestRender();check(waitForDisplay(),"group screenshot uses final rendered hierarchy");RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".groups.png");
    app.doc=std::move(groupStart);app.history.clear();app.collapsedGroups.clear();
    Document maskStart=app.doc;auto maskSource=app.active()->image;auto colorBefore=app.color;
    command(AddRevealMask);check(maskSelected()&&app.active()->mask->width==1&&app.active()->image==maskSource,"add mask selects independent white coverage without touching photo");
    auto maskRevision=app.doc.revision;command(AddHideMask);check(app.doc.revision==maskRevision,"adding another mask creates no extra undo entry");command(Undo);
    check(!app.active()->mask&&!app.history.canUndo(),"adding mask is one undo step");command(Redo);command(SelectMask);app.history.clear();
    command(BrushTool);app.maskPaintWhite=false;set(BrushSize,L"30");mouse(WM_LBUTTONDOWN,510,320);mouse(WM_MOUSEMOVE,570,320);mouse(WM_MOUSEMOVE,630,320);
    auto maskPreview=composite(app.doc);check(maskSelected()&&app.active()->image==maskSource&&app.displaySerial==app.renderSerial&&memcmp(maskPreview.pixels.data(),app.display->pixels.data(),maskPreview.pixels.size()*4)==0,"native mask stroke previews exact pixels while held across grid expansion");
    mouse(WM_LBUTTONUP,630,320);auto paintedMask=app.active()->mask;check(*std::min_element(paintedMask->pixels.begin(),paintedMask->pixels.end())==0,"black brush hides pixels in mask");command(Undo);
    check(app.active()->mask->width==1&&!app.history.canUndo(),"complete mask brush gesture is exactly one undo step");command(Redo);check(app.active()->mask==paintedMask,"mask stroke redo restores coverage");
    MSG swap{};swap.message=WM_KEYDOWN;swap.wParam='X';SetFocus(app.canvas);check(key(swap)&&app.maskPaintWhite&&app.color==colorBefore,"X swaps mask black white without changing image paint color");
    mouse(WM_LBUTTONDOWN,510,320);mouse(WM_MOUSEMOVE,630,320);mouse(WM_LBUTTONUP,630,320);double sx,sy;localPoint(*app.active(),560,320,sx,sy);
    check(app.active()->mask->at(int(sx),int(sy))==255&&app.active()->image==maskSource,"white brush restores hidden original pixels");command(Undo);
    command(SelectPixels);int maskRow=int(SendMessage(app.list,LB_GETCURSEL,0,0));RECT maskRowRect;SendMessage(app.list,LB_GETITEMRECT,maskRow,LPARAM(&maskRowRect));
    auto maskHit=MAKELPARAM(app.u(110),maskRowRect.top+app.u(28));SendMessage(app.list,WM_LBUTTONDOWN,MK_LBUTTON,maskHit);SendMessage(app.list,WM_LBUTTONUP,0,maskHit);
    check(maskSelected()&&text(ctl(Status)).find(tr(L"Mask: white reveals · "))!=std::wstring::npos,"native mask thumbnail click selects target and updates status");
    BYTE savedKeys[256],maskShift[256]={};GetKeyboardState(savedKeys);maskShift[VK_SHIFT]=0x80;SetKeyboardState(maskShift);SendMessage(app.list,WM_LBUTTONDOWN,MK_LBUTTON,maskHit);SendMessage(app.list,WM_LBUTTONUP,0,maskHit);SetKeyboardState(savedKeys);
    check(!app.active()->maskEnabled,"Shift thumbnail click disables mask");app.history.clear();auto disabledPixels=app.active()->mask;mouse(WM_LBUTTONDOWN,540,320);mouse(WM_LBUTTONUP,540,320);
    check(app.active()->mask==disabledPixels&&!app.history.canUndo(),"disabled mask refuses painting without modifying history");command(ToggleMask);
    command(EraseTool);app.history.clear();mouse(WM_LBUTTONDOWN,540,320);mouse(WM_LBUTTONUP,540,320);check(app.active()->image==maskSource&&app.active()->mask==disabledPixels&&!app.history.canUndo(),"eraser cannot damage photo while mask is selected");
    command(BrushTool);command(Invert);check(app.active()->mask->at(0,0)==0,"invert targets selected mask");command(Undo);
    command(DeleteMask);check(!app.active()->mask&&!maskSelected()&&app.active()->image==maskSource,"delete mask reveals intact photo and clears paint target");command(Undo);command(SelectMask);
    auto maskPackage=app.smokePath.parent_path()/L"ui-masks.comp";saveProject(app.doc,maskPackage);auto reopenedMask=loadProject(maskPackage);check(reopenedMask.layers[reopenedMask.active].mask->pixels==app.active()->mask->pixels,"UI painted mask survives project save and reopen");
    Document placementStart=app.doc;auto placementPixels=app.active()->image;auto placementMask=app.active()->mask;auto imagePlacement=static_cast<Placement>(*app.active());auto originalMaskPlacement=app.active()->maskPlacement;auto originalMaskPose=maskTransform(*app.active());
    command(ToggleMaskLink);command(MoveTool);check(maskIndependent()&&text(ctl(1005))==tr(L"Move mask")&&!(GetMenuState(editorMenu(),ToggleMaskLink,MF_BYCOMMAND)&MF_CHECKED),"unlink selects independent transform header and unchecked link menu");
    check(app.active()->mask==placementMask&&app.active()->image==placementPixels,"unlink changes metadata without copying assets");
    app.history.clear();mouse(WM_LBUTTONDOWN,550,320);mouse(WM_MOUSEMOVE,585,320);mouse(WM_MOUSEMOVE,610,340);
    check(app.dragging&&app.active()->maskPlacement&&app.active()->maskPlacement->x>originalMaskPose.x+55&&samePlacement(*app.active(),imagePlacement),"dragging unlinked mask previews its placement while photo stays fixed");
    check(waitForDisplay(),"placed-mask drag worker renders before mouse release");auto dragPreview=composite(app.doc);check(memcmp(dragPreview.pixels.data(),app.display->pixels.data(),dragPreview.pixels.size()*4)==0,"placed-mask drag preview matches composite snapshot");
    mouse(WM_LBUTTONUP,610,340);auto movedMaskPose=*app.active()->maskPlacement;command(Undo);check(bool(app.active()->maskPlacement)==bool(originalMaskPlacement)&&sameTransform(maskTransform(*app.active()),originalMaskPose)&&app.active()->mask==placementMask&&!app.history.canUndo()&&!app.active()->maskLinked,"mask drag undo restores pre-drag grown or implicit placement in one step");command(Redo);
    check(samePlacement(*app.active()->maskPlacement,movedMaskPose),"mask drag redo restores independent placement");
    set(SizeW,number(movedMaskPose.width*.8));set(Angle,L"25");command(Apply);check(app.active()->maskPlacement->rotation==25&&app.active()->maskPlacement->width<movedMaskPose.width&&samePlacement(*app.active(),imagePlacement)&&app.active()->mask==placementMask,"inspector rotates and scales mask without resampling source pixels");command(Undo);
    SetFocus(app.canvas);MSG nudge{};nudge.message=WM_KEYDOWN;nudge.wParam=VK_RIGHT;double maskX=app.active()->maskPlacement->x;key(nudge);check(app.active()->maskPlacement->x==maskX+1&&app.active()->x==imagePlacement.x,"arrow key nudges unlinked mask only");command(Undo);
    command(SelectPixels);app.history.clear();mouse(WM_LBUTTONDOWN,550,320);mouse(WM_MOUSEMOVE,590,320);mouse(WM_LBUTTONUP,590,320);
    check(app.active()->x>imagePlacement.x+35&&samePlacement(*app.active()->maskPlacement,movedMaskPose),"unlinked image drag leaves placed mask fixed");command(Undo);check(samePlacement(*app.active(),imagePlacement)&&!app.history.canUndo(),"unlinked image drag remains one undo step");
    command(ToggleMaskLink);auto relinkedImage=*app.active();auto relinkedMask=*app.active()->maskPlacement;app.history.clear();mouse(WM_LBUTTONDOWN,550,320);mouse(WM_MOUSEMOVE,580,335);mouse(WM_LBUTTONUP,580,335);
    check(std::abs((app.active()->maskPlacement->x-relinkedMask.x)-(app.active()->x-relinkedImage.x))<.001&&app.active()->maskLinked,"relinked layer drag carries mask while preserving previous offset");command(Undo);
    command(ToggleMaskLink);command(SelectMask);command(BrushTool);app.maskPaintWhite=false;app.history.clear();mouse(WM_LBUTTONDOWN,620,300);mouse(WM_MOUSEMOVE,650,330);auto brushPlaced=composite(app.doc);
    check(app.active()->image==placementPixels&&app.active()->mask!=placementMask&&memcmp(brushPlaced.pixels.data(),app.display->pixels.data(),brushPlaced.pixels.size()*4)==0,"brush follows placed mask with immediate correct preview and intact photo");mouse(WM_LBUTTONUP,650,330);command(Undo);check(app.active()->mask==placementMask&&!app.history.canUndo(),"placed mask painting restores previous shared coverage in one undo");
    command(MoveTool);set(Angle,L"25");command(Apply);auto placedPackage=app.smokePath.parent_path()/L"ui-placed-masks.comp";saveProject(app.doc,placedPackage);auto placedReload=loadProject(placedPackage);
    check(!placedReload.layers[placedReload.active].maskLinked&&samePlacement(*placedReload.layers[placedReload.active].maskPlacement,*app.active()->maskPlacement),"UI independent transform persists position rotation and link flag");
    check(int(SendMessage(ctl(BlendSelect),CB_GETCURSEL,0,0))==int(app.active()->blend),"mask transforms keep blend control selection equal to model");
    requestRender();check(waitForDisplay(),"independent mask screenshot uses final preview");RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".placement.png");
    // A changed edge majority changes the mask's background over the entire photo.
    command(BrushTool);set(BrushSize,L"1000");app.maskPaintWhite=false;auto center=maskTransform(*app.active());mouse(WM_LBUTTONDOWN,int(center.x+center.width/2),int(center.y+center.height/2));auto edgePreview=composite(app.doc);
    check(memcmp(edgePreview.pixels.data(),app.display->pixels.data(),edgePreview.pixels.size()*4)==0,"large grown mask stroke preview matches full composite including background");mouse(WM_LBUTTONUP,int(center.x+center.width/2),int(center.y+center.height/2));
    app.doc=std::move(placementStart);app.maskTarget=app.active()->id;app.history.clear();sync();set(BrushSize,L"30");
    command(GroupActive);command(AddRevealMask);command(BrushTool);app.maskPaintWhite=false;app.history.clear();mouse(WM_LBUTTONDOWN,550,270);mouse(WM_MOUSEMOVE,550,430);mouse(WM_LBUTTONUP,550,430);
    check(app.active()->isGroup&&maskSelected()&&!app.active()->image&&app.active()->mask->width==app.doc.width,"folder mask paints in canvas grid without creating group pixels");command(Undo);check(app.active()->mask->width==1&&!app.history.canUndo(),"folder mask gesture undoes in one step");command(Redo);
    requestRender();check(waitForDisplay(),"mask screenshot uses final composited coverage");RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".masks.png");
    // Native clipping commands, Alt strip, shortcut and deletion choices.
    Document clippingReturn=app.doc;Document clippingDoc;clippingDoc.id=newID();clippingDoc.width=320;clippingDoc.height=240;clippingDoc.active=1;
    Layer clipBase;clipBase.id=newID();clipBase.name=tr(L"Clipping base");clipBase.width=320;clipBase.height=240;clipBase.image=std::make_shared<Image>(320,240);
    for(int yy=0;yy<240;++yy)for(int xx=0;xx<320;++xx){double radius=std::hypot(xx-160.,yy-120.);clipBase.image->at(xx,yy)=solid(40,80,150,uint8_t(std::clamp(90.-radius,0.,1.)*255));}
    Layer clipColor;clipColor.id=newID();clipColor.name=tr(L"Clipped color");clipColor.width=320;clipColor.height=240;clipColor.image=std::make_shared<Image>(320,240);
    for(int yy=0;yy<240;++yy)for(int xx=0;xx<320;++xx)clipColor.image->at(xx,yy)=solid(uint8_t(60+xx/2),uint8_t(80+yy/2),200);
    clippingDoc.layers={clipBase,clipColor};app.doc=clippingDoc;app.maskTarget.clear();app.collapsedGroups.clear();app.history.clear();sync();fit();
    check(!(GetMenuState(editorMenu(),ToggleClipping,MF_BYCOMMAND)&MF_GRAYED),"clipping menu is enabled above pixel sibling");
    SendMessage(app.window,WM_COMMAND,ToggleClipping,0);
    check(app.active()->maskSourceID==clipBase.id&&app.active()->image==clipColor.image&&app.doc.layers[0].image==clipBase.image,"native clipping command changes dependency without changing image buffers");
    wchar_t clippingLabel[160]={};GetMenuString(editorMenu(),ToggleClipping,clippingLabel,160,MF_BYCOMMAND);
    check(std::wstring(clippingLabel)==tr(L"Release clipping mask\tCtrl+Alt+G"),"clipping menu changes to localized Release action");
    check(waitForDisplay(),"clipping worker presents new preview");auto clippedPixels=composite(app.doc);
    check(memcmp(clippedPixels.pixels.data(),app.display->pixels.data(),clippedPixels.pixels.size()*4)==0&&app.display->at(0,0).a==0&&app.display->at(160,120).a==255,"clipping preview equals export and follows base alpha shape");
    command(Undo);check(app.active()->maskSourceID.empty()&&!app.history.canUndo(),"clipping creation is exactly one undo entry");command(Redo);check(app.active()->maskSourceID==clipBase.id,"clipping redo restores source link");
    auto uiClipPackage=app.smokePath.parent_path()/L"ui-clipping.comp";saveProject(app.doc,uiClipPackage);auto clipReopen=loadProject(uiClipPackage);
    check(clipReopen.layers[1].maskSourceID==clipBase.id&&memcmp(composite(clipReopen).pixels.data(),clippedPixels.pixels.data(),clippedPixels.pixels.size()*4)==0,"native clipping document persists link and pixels");
    command(ToggleClipping);app.history.clear();sync();int clipRow=-1;for(int i=0;i<int(app.rows.size());++i)if(app.rows[i].index==1)clipRow=i;
    RECT clipRowRect{};SendMessage(app.list,LB_GETITEMRECT,clipRow,LPARAM(&clipRowRect));BYTE clipSavedKeys[256],altKeys[256]={};GetKeyboardState(clipSavedKeys);altKeys[VK_MENU]=0x80;SetKeyboardState(altKeys);
    LPARAM clipHit=MAKELPARAM(app.u(150),clipRowRect.bottom-app.u(4));SendMessage(app.list,WM_LBUTTONDOWN,MK_LBUTTON,clipHit);SendMessage(app.list,WM_LBUTTONUP,0,clipHit);SetKeyboardState(clipSavedKeys);
    check(app.active()->maskSourceID==clipBase.id,"Alt click on layer row bottom strip creates clipping");command(Undo);
    altKeys[VK_CONTROL]=0x80;SetKeyboardState(altKeys);SetFocus(app.canvas);MSG clipKey{};clipKey.message=WM_SYSKEYDOWN;clipKey.wParam='G';bool handledClip=key(clipKey);SetKeyboardState(clipSavedKeys);
    check(handledClip&&app.active()->maskSourceID==clipBase.id,"Ctrl Alt G handles system key event and creates clipping");command(Undo);
    SetKeyboardState(altKeys);SetFocus(ctl(Name));bool textIgnores=!key(clipKey);SetKeyboardState(clipSavedKeys);check(textIgnores&&app.active()->maskSourceID.empty(),"clipping shortcut leaves text field editing untouched");command(ToggleClipping);
    requestRender();check(waitForDisplay(),"clipping screenshot uses completed preview");RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".clipping.png");
    app.doc.layers[0].visible=false;app.doc.active=0;app.history.clear();sync();auto deleteRevision=app.doc.revision;app.smokeDeleteChoice=IDCANCEL;command(DeleteLayer);
    check(app.doc.layers.size()==2&&app.doc.revision==deleteRevision&&!app.history.canUndo(),"native clipping-source deletion Cancel leaves document and undo untouched");
    auto hiddenClipPixels=composite(app.doc);app.smokeDeleteChoice=101;command(DeleteLayer);
    check(app.doc.layers.size()==1&&app.active()->maskSourceID.empty()&&memcmp(composite(app.doc).pixels.data(),hiddenClipPixels.pixels.data(),hiddenClipPixels.pixels.size()*4)==0,"native Bake and Delete preserves hidden-source coverage");
    command(Undo);check(app.doc.layers.size()==2&&app.doc.layers[1].maskSourceID==clipBase.id&&!app.history.canUndo(),"native bake deletion undoes in one entry with dependency restored");
    app.smokeDeleteChoice=103;command(DeleteLayer);check(app.doc.layers.size()==1&&app.active()->maskSourceID.empty()&&composite(app.doc).at(0,0).a==255,"native Remove Links and Delete reveals original upper pixels");command(Undo);app.smokeDeleteChoice=0;
    // LayerMerge.swift: native single-layer/group merge, persistence and one edit.
    app.doc=clippingDoc;app.doc.layers[1].maskSourceID=clipBase.id;app.maskTarget.clear();app.history.clear();sync();fit();
    check(!(GetMenuState(editorMenu(),MergeLayers,MF_BYCOMMAND)&MF_GRAYED),"native merge menu enabled for upper pixel sibling");
    auto mergeBefore=composite(app.doc);auto mergeBaseImage=app.doc.layers[0].image;
    BYTE mergeSavedKeys[256],mergeCtrlKeys[256]={};GetKeyboardState(mergeSavedKeys);mergeCtrlKeys[VK_CONTROL]=0x80;SetKeyboardState(mergeCtrlKeys);
    MSG mergeKey{};mergeKey.message=WM_KEYDOWN;mergeKey.wParam='E';SetFocus(app.canvas);bool mergeHandled=key(mergeKey);SetKeyboardState(mergeSavedKeys);
    check(mergeHandled&&app.doc.layers.size()==1&&app.active()->name==clipBase.name,"Ctrl E merges clipping pair and retains lower layer name");
    check(app.active()->x==71&&app.active()->y==31&&app.active()->width==179&&app.active()->height==179,"native merge inspector exposes cropped alpha extent");
    check(app.active()->maskSourceID.empty()&&!app.active()->mask&&app.active()->opacity==1&&app.active()->blend==Blend::Normal,"native merge result is editable pixel layer with baked appearance");
    check(waitForDisplay()&&memcmp(mergeBefore.pixels.data(),app.display->pixels.data(),mergeBefore.pixels.size()*4)==0,"native merge preview equals premerge clipped pixels");
    check(GetMenuState(editorMenu(),MergeLayers,MF_BYCOMMAND)&MF_GRAYED,"single remaining layer disables merge down menu");
    command(Undo);check(app.doc.layers.size()==2&&app.doc.layers[0].image==mergeBaseImage&&app.doc.layers[1].maskSourceID==clipBase.id&&!app.history.canUndo(),"native merge undo restores clipping pair in one step");
    command(Redo);check(app.doc.layers.size()==1&&app.history.canUndo(),"native merge redo restores flattened pixel layer");
    auto mergedPackage=app.smokePath.parent_path()/L"ui-merge.comp";saveProject(app.doc,mergedPackage);auto mergedReopen=loadProject(mergedPackage);
    auto mergedRaster=composite(mergedReopen);
    if(memcmp(mergeBefore.pixels.data(),mergedRaster.pixels.data(),mergeBefore.pixels.size()*4)!=0){
        int differing=0,maxDelta=0;for(size_t i=0;i<mergeBefore.pixels.size();++i)for(int c=0;c<4;++c){int delta=std::abs(int((&mergeBefore.pixels[i].b)[c])-int((&mergedRaster.pixels[i].b)[c]));differing+=delta!=0;maxDelta=std::max(maxDelta,delta);}
        log<<"MERGE PNG differing-channels="<<differing<<" max-delta="<<maxDelta<<"\n";log.flush();
    }
    check(mergedReopen.layers.size()==1&&memcmp(mergeBefore.pixels.data(),mergedRaster.pixels.data(),mergeBefore.pixels.size()*4)==0,"native merged result saves and reopens at unchanged canvas coordinates");
    RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".merge.png");
    command(Undo);app.doc.active=1;sync();SetKeyboardState(mergeCtrlKeys);SetFocus(ctl(Name));bool mergeTextIgnored=!key(mergeKey);SetKeyboardState(mergeSavedKeys);
    check(mergeTextIgnored&&app.doc.layers.size()==2,"Ctrl E leaves focused text input untouched");
    app.doc.active=0;sync();command(MergeLayers);check(app.doc.layers.size()==2&&!app.history.canUndo(),"disabled bottom-layer merge is no-op without undo entry");
    app.doc.active=1;sync();command(GroupActive);auto mergeFolderID=app.active()->id;auto mergeGroupExpected=composite(app.doc);app.history.clear();
    wchar_t mergeLabel[160]={};GetMenuString(editorMenu(),MergeLayers,mergeLabel,160,MF_BYCOMMAND);
    check(std::wstring(mergeLabel)==tr(L"Merge group\tCtrl+E"),"native folder menu switches to localized Merge Group label");
    command(MergeLayers);auto mergeGroupResult=composite(app.doc);
    check(app.doc.layers.size()==2&&!app.active()->isGroup&&app.active()->id!=mergeFolderID&&memcmp(mergeGroupExpected.pixels.data(),mergeGroupResult.pixels.data(),mergeGroupExpected.pixels.size()*4)==0,"native group merge bakes contents while retaining external layer");
    command(Undo);check(app.active()->isGroup&&app.active()->id==mergeFolderID&&app.doc.layers.size()==3&&!app.history.canUndo(),"native group merge undo restores group hierarchy in one step");
    // Native multi selection: clicks, keyboard, popup preservation, group/merge.
    Document multiDoc;multiDoc.id=newID();multiDoc.width=320;multiDoc.height=240;multiDoc.active=0;
    for(int i=0;i<4;++i){Layer item;item.id=newID();item.name=std::wstring(tr(L"Selection layer "))+std::to_wstring(i+1);item.x=20+i*70;item.y=60;item.width=60;item.height=80;item.image=std::make_shared<Image>(60,80);
        auto color=i==0?solid(40,90,220):i==1?solid(30,170,90,190):i==2?solid(220,70,70):solid(235,190,40);std::fill(item.image->pixels.begin(),item.image->pixels.end(),color);multiDoc.layers.push_back(std::move(item));}
    app.doc=multiDoc;app.selection={};app.maskTarget.clear();app.history.clear();app.collapsedGroups.clear();sync();fit();requestRender();
    auto multiBefore=composite(app.doc);std::set<std::string> multiIDs;for(const auto& l:multiDoc.layers)multiIDs.insert(l.id);
    BYTE selectionSavedKeys[256];GetKeyboardState(selectionSavedKeys);
    auto clickSelection=[&](int index,bool control=false,bool shift=false,UINT message=WM_LBUTTONDOWN){
        int row=-1;for(int r=0;r<int(app.rows.size());++r)if(app.doc.layers[app.rows[r].index].id==multiDoc.layers[index].id){row=r;break;}
        if(row<0)throw std::runtime_error("Selection smoke row missing.");RECT rect{};SendMessage(app.list,LB_GETITEMRECT,row,LPARAM(&rect));BYTE keys[256]={};keys[VK_CONTROL]=control?0x80:0;keys[VK_SHIFT]=shift?0x80:0;SetKeyboardState(keys);
        LPARAM point=MAKELPARAM(app.u(150),rect.top+app.u(25));if(message==WM_RBUTTONUP)SendMessage(app.list,WM_RBUTTONDOWN,0,point);SendMessage(app.list,message,control?MK_CONTROL:shift?MK_SHIFT:0,point);if(message==WM_LBUTTONDOWN)SendMessage(app.list,WM_LBUTTONUP,0,point);SetKeyboardState(selectionSavedKeys);
    };
    clickSelection(0);clickSelection(2,true);check(app.selection.ids.size()==2&&app.doc.active==2,"native Ctrl click selects separated rows and targets latest primary");
    clickSelection(0,true);check(app.selection.ids.size()==1&&app.doc.active==2,"native Ctrl click toggles already selected row off");
    clickSelection(0,true);clickSelection(1,false,true);check(app.selection.ids==std::set<std::string>{multiDoc.layers[0].id,multiDoc.layers[1].id},"native Shift click replaces selection with anchor range");
    clickSelection(3,false,true);check(app.selection.ids.size()==4,"native Shift expansion retains original anchor");
    clickSelection(2,false,true);check(app.selection.ids.size()==3&&app.doc.active==2,"native Shift range shrinks without leaving stale selected rows");
    check(app.doc.revision==multiDoc.revision&&!app.history.canUndo()&&memcmp(composite(app.doc).pixels.data(),multiBefore.pixels.data(),multiBefore.pixels.size()*4)==0,"native selection adds no pixel edits or history entries");
    wchar_t multiMergeLabel[160]={},multiGroupLabel[160]={};GetMenuString(editorMenu(),MergeLayers,multiMergeLabel,160,MF_BYCOMMAND);GetMenuString(editorMenu(),GroupActive,multiGroupLabel,160,MF_BYCOMMAND);
    check(std::wstring(multiMergeLabel)==tr(L"Merge selected layers\tCtrl+E")&&std::wstring(multiGroupLabel)==tr(L"Group selected layers\tCtrl+G"),"native multi merge and group menus use localized selection titles");
    check(!IsWindowEnabled(ctl(Opacity))&&!IsWindowEnabled(ctl(Name))&&!IsWindowEnabled(ctl(Visibility))&&IsWindowEnabled(ctl(DeleteLayer))&&IsWindowEnabled(ctl(Duplicate))&&!(GetMenuState(editorMenu(),Duplicate,MF_BYCOMMAND)&MF_GRAYED),"unsupported batch edits are disabled instead of modifying primary silently");
    auto multiSelection=app.selection.ids;auto multiRevision=app.doc.revision;auto multiLanguage=language();changeLanguage(multiLanguage==Language::English?Language::SimplifiedChinese:Language::English);
    check(app.selection.ids==multiSelection&&app.doc.revision==multiRevision&&app.doc.active==2,"language switch preserves selected set primary and document revision");changeLanguage(multiLanguage);
    for(int id:{Fill,Visibility,ToggleClipping})command(id);command(BrushTool);mouse(WM_LBUTTONDOWN,60,90);mouse(WM_LBUTTONUP,60,90);
    check(app.doc.layers.size()==4&&app.doc.revision==multiRevision&&!app.history.canUndo()&&memcmp(composite(app.doc).pixels.data(),multiBefore.pixels.data(),multiBefore.pixels.size()*4)==0,"multi command and canvas paint guards preserve every source layer");
    check(waitForDisplay(),"multi selection preview completes for unchanged canvas");RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".selection.png");
    auto multiPackage=app.smokePath.parent_path()/L"ui-selection.comp";saveProject(app.doc,multiPackage);auto multiReopen=loadProject(multiPackage);
    check(multiReopen.layers.size()==4&&multiReopen.active==2&&memcmp(composite(multiReopen).pixels.data(),multiBefore.pixels.data(),multiBefore.pixels.size()*4)==0,"saving multi selection preserves layer data and primary without persisting session selection");
    SetTimer(app.window,86,120,[](HWND w,UINT,UINT_PTR,DWORD){KillTimer(w,86);EndMenu();});clickSelection(1,false,false,WM_RBUTTONUP);
    check(app.selection.ids==multiSelection&&app.doc.active==1,"native right click inside selection keeps set while changing primary");
    SetTimer(app.window,86,120,[](HWND w,UINT,UINT_PTR,DWORD){KillTimer(w,86);EndMenu();});clickSelection(3,false,false,WM_RBUTTONUP);
    check(app.selection.ids==std::set<std::string>{multiDoc.layers[3].id},"native right click outside selection targets only clicked layer");
    clickSelection(2);clickSelection(0,true);app.history.clear();SetKeyboardState(mergeCtrlKeys);SetFocus(app.canvas);bool multiMergeHandled=key(mergeKey);SetKeyboardState(selectionSavedKeys);
    check(multiMergeHandled&&app.doc.layers.size()==3&&app.active()->name==multiDoc.layers[2].name&&app.selection.ids.size()==1,"Ctrl E merges only picked rows and uses highest selected name");
    check(app.doc.layers[0].id==multiDoc.layers[1].id&&app.doc.layers[2].id==multiDoc.layers[3].id&&memcmp(composite(app.doc).pixels.data(),multiBefore.pixels.data(),multiBefore.pixels.size()*4)==0,"native separated merge retains intervening and outer unselected layers");
    command(Undo);check(app.doc.layers.size()==4&&app.selection.ids.size()==1&&!app.history.canUndo(),"multi merge undo restores all layers in one step and resets to primary selection");command(Redo);
    check(app.doc.layers.size()==3&&app.selection.ids.size()==1,"native multi merge redo restores result layer");command(Undo);
    clickSelection(2);clickSelection(0,true);app.history.clear();MSG groupKey=mergeKey;groupKey.wParam='G';SetKeyboardState(mergeCtrlKeys);SetFocus(app.canvas);bool multiGroupHandled=key(groupKey);SetKeyboardState(selectionSavedKeys);
    auto selectedFolder=app.active()->id;
    check(multiGroupHandled&&app.active()->isGroup&&app.doc.layers.size()==5&&app.selection.ids==std::set<std::string>{selectedFolder},"Ctrl G groups selected roots and selects new folder");
    check(app.doc.layers[layerIndex(app.doc,multiDoc.layers[0].id)].parentID==selectedFolder&&app.doc.layers[layerIndex(app.doc,multiDoc.layers[2].id)].parentID==selectedFolder&&app.doc.layers[layerIndex(app.doc,multiDoc.layers[1].id)].parentID.empty(),"native multi group leaves unselected middle layer outside new folder");
    saveProject(app.doc,app.smokePath.parent_path()/L"ui-selection-group.comp");auto groupedReopen=loadProject(app.smokePath.parent_path()/L"ui-selection-group.comp");
    check(memcmp(composite(groupedReopen).pixels.data(),multiBefore.pixels.data(),multiBefore.pixels.size()*4)==0&&groupedReopen.layers[layerIndex(groupedReopen,multiDoc.layers[0].id)].parentID==selectedFolder,"native selected grouping saves and reopens with hierarchy and pixels");
    command(Undo);check(app.doc.layers.size()==4&&!app.history.canUndo(),"native multi grouping is exactly one undo entry");command(Redo);check(app.doc.layers.size()==5&&app.active()->id==selectedFolder,"native multi group redo preserves new folder identity");command(Undo);
    auto selectionKey=[&](WPARAM code){MSG event{};event.message=WM_KEYDOWN;event.wParam=code;if(!key(event))throw std::runtime_error("Selection key was not routed before dialog handling.");};
    SetFocus(app.list);BYTE allKeys[256]={};allKeys[VK_CONTROL]=0x80;SetKeyboardState(allKeys);selectionKey('A');SetKeyboardState(selectionSavedKeys);
    check(app.selection.ids==multiIDs,"Ctrl A in layer list selects every visible row");
    selectionKey(VK_HOME);BYTE selectionShiftKeys[256]={};selectionShiftKeys[VK_SHIFT]=0x80;SetKeyboardState(selectionShiftKeys);selectionKey(VK_DOWN);SetKeyboardState(selectionSavedKeys);
    check(app.selection.ids.size()==2&&app.selection.ids.count(multiDoc.layers[3].id)&&app.selection.ids.count(multiDoc.layers[2].id),"Shift arrow keys extend selection from visible list anchor");
    SetKeyboardState(allKeys);selectionKey(VK_DOWN);selectionKey(VK_SPACE);SetKeyboardState(selectionSavedKeys);
    check(app.selection.ids.size()==3&&app.selection.ids.count(multiDoc.layers[1].id),"Ctrl navigation and Ctrl Space toggle focused row without discarding existing picks");
    selectionKey(VK_ESCAPE);check(app.selection.ids.size()==1&&app.doc.active==1,"Escape returns multi selection to current primary layer");
    // SelectionClipboard.swift / LiveLayerMask.swift: actual native batch commands.
    auto resetBatch=[&]{app.doc=multiDoc;app.selection={};app.maskTarget.clear();app.history.clear();app.collapsedGroups.clear();sync();requestRender();};
    resetBatch();clickSelection(2);clickSelection(0,true);
    wchar_t batchCopyLabel[160]={},batchDeleteLabel[160]={};GetMenuString(editorMenu(),Duplicate,batchCopyLabel,160,MF_BYCOMMAND);GetMenuString(editorMenu(),DeleteLayer,batchDeleteLabel,160,MF_BYCOMMAND);
    check(std::wstring(batchCopyLabel)==tr(L"Duplicate selected layers\tCtrl+J")&&std::wstring(batchDeleteLabel)==tr(L"Delete selected layers\tDelete"),"batch duplicate and delete menus have localized multi titles");
    SetFocus(app.list);SetKeyboardState(allKeys);MSG duplicateKey{};duplicateKey.message=WM_KEYDOWN;duplicateKey.wParam='J';bool duplicateHandled=key(duplicateKey);SetKeyboardState(selectionSavedKeys);
    check(duplicateHandled&&app.doc.layers.size()==6&&app.selection.ids.size()==2,"Ctrl J from layer list duplicates all picked rows and selects copied roots");
    auto batchCopies=app.selection.ids;auto batchPrimary=app.active()->id;
    check(app.doc.layers[3].name==multiDoc.layers[0].name+tr(L" copy")&&app.doc.layers[4].name==multiDoc.layers[2].name+tr(L" copy")&&app.doc.layers[5].id==multiDoc.layers[3].id,"native batch copies form ordered stack above highest original");
    check(batchPrimary==app.doc.layers[3].id&&batchCopies.count(app.doc.layers[4].id),"native batch duplicate preserves latest picked primary mapping");
    check(IsWindowEnabled(ctl(DeleteLayer))&&IsWindowEnabled(ctl(Duplicate))&&!IsWindowEnabled(ctl(Opacity)),"copied multi selection enables copy delete while protecting single-only properties");
    auto batchLanguage=language();changeLanguage(batchLanguage==Language::English?Language::SimplifiedChinese:Language::English);
    check(app.selection.ids==batchCopies&&app.active()->id==batchPrimary,"language switch retains all newly copied selected identities");changeLanguage(batchLanguage);
    auto batchCopyPackage=app.smokePath.parent_path()/L"ui-batch-copy.comp";saveProject(app.doc,batchCopyPackage);auto batchCopyReopen=loadProject(batchCopyPackage);
    check(batchCopyReopen.layers.size()==6&&batchCopyReopen.layers[3].id==batchPrimary&&memcmp(composite(batchCopyReopen).pixels.data(),composite(app.doc).pixels.data(),multiBefore.pixels.size()*4)==0,"native batch copies save and reopen retaining copied IDs and pixels");
    check(waitForDisplay(),"worker renders copied selection before QA capture");RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".batch.png");
    command(Undo);check(app.doc.layers.size()==4&&!app.history.canUndo()&&app.selection.ids.size()==1,"batch duplication undoes exactly once and restores primary single selection");
    command(Redo);check(app.doc.layers.size()==6&&app.active()->id==batchPrimary&&app.selection.ids.size()==1,"batch duplicate redo preserves copy identity with upstream primary selection restore");
    app.selection.ids=batchCopies;app.selection.primary=batchPrimary;app.selection.anchor=batchPrimary;sync();app.history.clear();
    SetFocus(app.list);BYTE noBatchKeys[256]={};SetKeyboardState(noBatchKeys);MSG deleteKey{};deleteKey.message=WM_KEYDOWN;deleteKey.wParam=VK_DELETE;bool batchDeleteHandled=key(deleteKey);SetKeyboardState(selectionSavedKeys);
    check(batchDeleteHandled&&app.doc.layers.size()==4&&app.selection.ids.size()==1,"Delete from focused list removes every selected copy");
    check(app.doc.layers[0].id==multiDoc.layers[0].id&&app.doc.layers[2].id==multiDoc.layers[2].id&&memcmp(composite(app.doc).pixels.data(),multiBefore.pixels.data(),multiBefore.pixels.size()*4)==0,"batch copy deletion leaves all originals and their pixels intact");
    command(Undo);check(app.doc.layers.size()==6&&!app.history.canUndo(),"batch copy deletion is exactly one undo entry");command(Redo);check(app.doc.layers.size()==4,"batch copy deletion redo removes same copied roots");
    resetBatch();clickSelection(0);clickSelection(2,true);SendMessage(app.window,WM_COMMAND,MAKEWPARAM(Duplicate,BN_CLICKED),LPARAM(ctl(Duplicate)));
    check(app.doc.layers.size()==6&&app.selection.ids.size()==2,"native Copy button duplicates multiple selected rows");
    SendMessage(app.window,WM_COMMAND,MAKEWPARAM(DeleteLayer,BN_CLICKED),LPARAM(ctl(DeleteLayer)));
    check(app.doc.layers.size()==4,"native Delete button removes multiple selected copies");
    resetBatch();command(GroupActive);auto batchFolder=app.active()->id;app.collapsedGroups.insert(batchFolder);sync();
    int folderRow=-1;for(int i=0;i<int(app.rows.size());++i)if(app.doc.layers[app.rows[i].index].id==batchFolder)folderRow=i;
    chooseLayerRow(folderRow);clickSelection(2,true);command(Duplicate);auto duplicatedFolder=std::find_if(app.doc.layers.begin(),app.doc.layers.end(),[&](const Layer& l){return l.isGroup&&l.id!=batchFolder;});
    check(app.doc.layers.size()==8&&app.selection.ids.size()==2&&duplicatedFolder!=app.doc.layers.end()&&app.collapsedGroups.count(duplicatedFolder->id),"batch folder copy carries descendants and retains copied folder collapsed state");
    command(DeleteLayer);check(app.doc.layers.size()==5&&layerIndex(app.doc,multiDoc.layers[0].id)>=0,"batch deletion of copied folder also removes copied descendants");
    resetBatch();app.doc.layers[2].maskSourceID=multiDoc.layers[0].id;app.doc.layers[2].x=app.doc.layers[0].x;app.doc.layers[0].image=std::make_shared<Image>(*app.doc.layers[0].image);app.doc.layers[0].image->at(0,0)=solid(40,90,220,90);sync();
    clickSelection(0);clickSelection(1,true);app.history.clear();auto batchClipDoc=app.doc;auto batchClipIDs=app.selection.ids;auto batchClipRevision=app.doc.revision;
    app.smokeDeleteChoice=IDCANCEL;command(DeleteLayer);
    check(app.doc.layers.size()==4&&app.selection.ids==batchClipIDs&&app.doc.revision==batchClipRevision&&!app.history.canUndo(),"multi clipping delete Cancel preserves selected set document and history");
    auto batchExpectedBake=bakeClipping(app.doc,2);app.smokeDeleteChoice=101;command(DeleteLayer);
    check(app.doc.layers.size()==2&&app.doc.layers[0].maskSourceID.empty()&&memcmp(app.doc.layers[0].image->pixels.data(),batchExpectedBake->pixels.data(),batchExpectedBake->pixels.size()*4)==0,"native multi Bake and Delete keeps clipping coverage from intact snapshot");
    command(Undo);check(app.doc.layers.size()==4&&!app.history.canUndo()&&app.doc.layers[2].maskSourceID==multiDoc.layers[0].id,"multi clipping bake and deletion undo restores source and links in one step");
    clickSelection(0);clickSelection(1,true);app.smokeDeleteChoice=103;command(DeleteLayer);
    check(app.doc.layers.size()==2&&app.doc.layers[0].maskSourceID.empty()&&app.doc.layers[0].image==batchClipDoc.layers[2].image,"native multi Remove Links and Delete retains original dependent pixels");app.smokeDeleteChoice=0;
    resetBatch();SetFocus(app.list);SetKeyboardState(allKeys);selectionKey('A');SetKeyboardState(noBatchKeys);key(deleteKey);SetKeyboardState(selectionSavedKeys);
    check(app.doc.layers.empty()&&!app.active()&&app.selection.ids.empty()&&!IsWindowEnabled(ctl(DeleteLayer)),"Ctrl A then Delete from list leaves valid empty canvas and disabled layer commands");
    saveProject(app.doc,app.smokePath.parent_path()/L"ui-batch-empty.comp");auto batchEmpty=loadProject(app.smokePath.parent_path()/L"ui-batch-empty.comp");
    check(batchEmpty.layers.empty()&&batchEmpty.active==-1,"native delete-all empty document saves and reopens");
    command(Undo);check(app.doc.layers.size()==4&&!app.history.canUndo(),"delete all restores four originals in one undo");
    resetBatch();SetFocus(ctl(Name));SetKeyboardState(allKeys);auto textFocusHandled=key(duplicateKey);SetKeyboardState(selectionSavedKeys);
    check(!textFocusHandled&&app.doc.layers.size()==4&&!app.history.canUndo(),"Ctrl J inside name editor does not duplicate layers");
    SetKeyboardState(noBatchKeys);auto textDeleteHandled=key(deleteKey);SetKeyboardState(selectionSavedKeys);
    check(!textDeleteHandled&&app.doc.layers.size()==4,"Delete inside text editor remains text editing instead of layer deletion");
    resetBatch();while(app.doc.layers.size()<256){auto item=multiDoc.layers[3];item.id=newID();app.doc.layers.push_back(item);}sync();chooseLayerRow(255);chooseLayerRow(253,true);
    auto limitIDs=app.selection.ids;auto limitRevision=app.doc.revision;bool limitRejected=false;try{command(Duplicate);}catch(const std::exception&){limitRejected=true;}
    check(limitRejected&&limitIDs.size()==2&&app.doc.layers.size()==256&&app.doc.revision==limitRevision&&app.selection.ids==limitIDs&&!app.history.canUndo(),"failed multi copy at layer limit preserves live document selection revision and history");
    #include "layer_scrollbar_ui_tests.h"
    #include "canvas_thumbnail_ui_tests.h"
    #include "layer_drag_tests.h"
    #include "next_batch_ui_tests.h"
    #include "appearance_ui_tests.h"
    #include "color_picker_ui_tests.h"
    #include "color_workflow_ui_tests.h"
    #include "brush_input_ui_tests.h"
    smokeBrushCanvasChecks(check,log,waitForDisplay,mouse);
    #include "brush_tip_ui_tests.h"
    #include "brush_sliders_ui_tests.h"
    #include "clone_retouch_controls_ui_tests.h"
    #include "brush_controls_ui_tests.h"
    #include "canvas_ui_tests.h"
    #include "image_ui_tests.h"
    #include "crop_ui_tests.h"
    #include "crop_window_ui_tests.h"
    #include "pixel_selection_ui_tests.h"
    #include "lasso_ui_tests.h"
    #include "color_selection_ui_tests.h"
    #include "selection_mask_ui_tests.h"
    #include "mask_view_copy_ui_tests.h"
    #include "mask_transfer_ui_tests.h"
    #include "quiet_mask_ui_tests.h"
    #include "selection_modify_ui_tests.h"
    #include "auto_fit_ui_tests.h"
    #include "clipboard_ui_tests.h"
    #include "pixel_move_ui_tests.h"
    #include "transform_handles_ui_tests.h"
    #include "workspace_ui_tests.h"
    #include "navigation_ui_tests.h"
    #include "picker_workflow_ui_tests.h"
    #include "inspector_ui_tests.h"
    #include "sampling_ui_tests.h"
    #include "distort_ui_tests.h"
    smokeMaskCanvasChecks(check,log,waitForDisplay,mouse);
    #include "content_fill_ui_tests.h"
    #include "adjustment_ui_tests.h"
    #include "adjustment_tonal_ui_tests.h"
    #include "adjustment_spatial_ui_tests.h"
    #include "effects_ui_tests.h"
    #include "preview_performance_ui_tests.h"
    #include "effect_list_ui_tests.h"
    #include "layer_footer_ui_tests.h"
    #include "marquee_autoscroll_ui_tests.h"
    #include "layer_context_ui_tests.h"
    #include "recent_projects_ui_tests.h"
    smokeImportChecks(check,log,waitForDisplay);
    smokeTypeChecks(check,log,waitForDisplay);
    #include "project_tab_reorder_ui_tests.h"
    #include "project_workspace_ui_tests.h"
    #include "project_save_ui_tests.h"
    #include "project_external_ui_tests.h"
    smokeRawChecks(check,log);
    #include "status_task_ui_tests.h"
    smokeExportChecks(check,waitForDisplay);
    app.doc=std::move(clippingReturn);app.selection={};app.maskTarget=app.active()->id;sync();
    app.doc=std::move(maskStart);app.maskTarget.clear();app.history.clear();app.collapsedGroups.clear();
    app.importSize=ImportSize::Original;check(saveImportSize(importSizePath(),app.importSize),"save import size for actual process restart");
    app.showsGrid=true;app.layoutGrid=LayoutGrid(100,3);app.gridAppearance={GridPreset::Custom,GridStyle::Dashed,63,RGB(37,83,159)};app.showsRulers=true;app.showsGuides=false;app.locksGuides=true;app.snapPreference={true,false,true,false,true};app.transformAutoSelect=true;app.showsPixelGrid=false;chrome::saveWidth();app.tool=MoveTool;app.notice=L"Ready";sync();fit();requestRender();log<<"TOTAL "<<checks<<" UI checks passed; language="<<languageCode(language())<<"\n";
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show){
    HRESULT co=OleInitialize(nullptr);if(FAILED(co))return 1;app.instance=instance;
    int argc=0;LPWSTR* argv=CommandLineToArgvW(GetCommandLine(),&argc);std::vector<fs::path> startupFiles;std::optional<Language> requestedLanguage;bool settingsOverride=false;
    wchar_t module[32768]={};GetModuleFileName(nullptr,module,32768);app.settingsPath=fs::path(module).parent_path()/L"CompositorWindows.language";
    try {
        for(int i=1;i<argc;++i){std::wstring arg=argv[i];
            if((arg==L"--smoke-layer-scroll"||arg==L"--smoke-develop"||arg==L"--smoke-subject"||arg==L"--smoke-crop"||arg==L"--smoke-layout"||arg==L"--smoke-brush"||arg==L"--smoke-brush-follow"||arg==L"--smoke-fresh-mask"||arg==L"--smoke-type"||arg==L"--smoke-import"||arg==L"--smoke-import-first"||arg==L"--smoke-test"||arg==L"--smoke-save"||arg==L"--smoke-tabs"||arg==L"--smoke-virtual-raw"||arg==L"--smoke-psd-crop"||arg==L"--smoke-large-canvas"||arg==L"--smoke-external"||arg==L"--smoke-raw"||arg==L"--smoke-context"||arg==L"--smoke-status"||arg==L"--smoke-distort")&&i+1<argc){app.smoke=true;app.smokeLayerScrollOnly=arg==L"--smoke-layer-scroll";app.smokeDevelopOnly=arg==L"--smoke-develop";app.smokeSubjectOnly=arg==L"--smoke-subject";app.smokeCropOnly=arg==L"--smoke-crop";app.smokeLayoutOnly=arg==L"--smoke-layout";app.smokeBrushOnly=arg==L"--smoke-brush";app.smokeBrushFollowOnly=arg==L"--smoke-brush-follow";app.smokeFreshMaskOnly=arg==L"--smoke-fresh-mask";app.smokeTypeOnly=arg==L"--smoke-type";app.smokeImportOnly=arg==L"--smoke-import";app.smokeImportFirstOnly=arg==L"--smoke-import-first";app.smokeDistortOnly=arg==L"--smoke-distort";app.smokeStatusOnly=arg==L"--smoke-status";app.smokeContextOnly=arg==L"--smoke-context";app.smokeRawOnly=arg==L"--smoke-raw";app.smokeExternalOnly=arg==L"--smoke-external";app.smokeSaveOnly=arg==L"--smoke-save";app.smokeTabsOnly=arg==L"--smoke-tabs";app.smokeVirtualRawOnly=arg==L"--smoke-virtual-raw";app.smokePSDCropOnly=arg==L"--smoke-psd-crop";app.smokeLargeCanvasOnly=arg==L"--smoke-large-canvas";app.smokePath=fs::absolute(argv[++i]);}
            else if(arg==L"--settings"&&i+1<argc){app.settingsPath=fs::absolute(argv[++i]);settingsOverride=true;}
            else if(arg==L"--raw-fixture"&&i+1<argc){rawDevelopQAPath=fs::absolute(argv[++i]);}
            else if(arg==L"--language"&&i+1<argc){Language parsed;if(!parseLanguage(utf8(argv[++i]),parsed))throw std::runtime_error("Use --language en or --language zh-CN.");requestedLanguage=parsed;}
            else if(arg.rfind(L"--",0)==0)throw std::runtime_error("Unknown or incomplete command-line option.");
            else startupFiles.emplace_back(arg);
        }
        if(app.smoke&&!settingsOverride)app.settingsPath=app.smokePath.wstring()+L".language";
        app.importSize=loadImportSize(importSizePath());
        recentProjectsLoadFailed=!recentProjects.load(recentProjectsPath());
        setLanguage(requestedLanguage.value_or(loadLanguage(app.settingsPath,systemLanguage())));app.shortcutsLoadFailed=!loadShortcuts(shortcutsPath(),app.shortcuts);app.commonColorsLoadFailed=!loadCommonColors(commonColorsPath(),app.commonColors);
    }catch(const std::exception& e){error(e);LocalFree(argv);OleUninitialize();return 2;}
    LocalFree(argv);
    INITCOMMONCONTROLSEX ic={sizeof(ic),ICC_BAR_CLASSES|ICC_STANDARD_CLASSES};InitCommonControlsEx(&ic);
    WNDCLASSEX wc={sizeof(wc)};wc.hInstance=instance;wc.lpfnWndProc=WindowProc;wc.lpszClassName=L"CompositorWindows";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=HICON(LoadImage(instance,MAKEINTRESOURCE(101),IMAGE_ICON,GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON),LR_SHARED));wc.hIconSm=HICON(LoadImage(instance,MAKEINTRESOURCE(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED));RegisterClassEx(&wc);
    wc.lpfnWndProc=CanvasProc;wc.lpszClassName=L"CompositorCanvas";wc.style=CS_HREDRAW|CS_VREDRAW|CS_DBLCLKS;RegisterClassEx(&wc);
    wc.lpfnWndProc=FieldsProc;wc.lpszClassName=L"CompositorFields";wc.hbrBackground=HBRUSH(COLOR_BTNFACE+1);RegisterClassEx(&wc);
    HWND w=CreateWindowEx(WS_EX_ACCEPTFILES,L"CompositorWindows",L"Compositor Windows",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1280,860,nullptr,menu(),instance,nullptr);
    if(!w){OleUninitialize();return 1;}
    try{
        if(app.smoke)smokeStartupHeader(false);
        showEditorWindow(w,show);UpdateWindow(w);
        if(app.smoke){
            ShowWindow(w,SW_SHOWNOACTIVATE);smokeStartupHeader(true);app.doc.width=960;app.doc.height=640;
            command(NewLayer);app.color=RGB(225,232,243);command(Fill);app.doc.layers[0].name=L"Background";
            command(NewLayer);app.color=RGB(34,96,185);command(Fill);app.doc.layers[1].name=L"Blue / transformed layer";app.doc.layers[1].x=150;app.doc.layers[1].y=120;app.doc.layers[1].width=420;app.doc.layers[1].height=300;app.doc.layers[1].rotation=-12;
            command(NewLayer);app.color=RGB(249,148,53);command(Fill);app.doc.layers[2].name=L"Orange / Multiply 75%";app.doc.layers[2].x=470;app.doc.layers[2].y=240;app.doc.layers[2].width=260;app.doc.layers[2].height=220;app.doc.layers[2].opacity=.75;app.doc.layers[2].blend=Blend::Multiply;
            command(Duplicate);command(DeleteLayer);command(Undo);command(Redo);sync();fit();smokeChecks();SetTimer(w,77,100,nullptr);
        }else for(const auto& file:startupFiles)openPath(file,false);
    }catch(const std::exception& e){if(app.smoke){std::ofstream out(app.smokePath.wstring()+L".error.txt");out<<e.what();out.flush();app.handleEdit.reset();app.pixelMove.reset();app.renderer.reset();DestroyWindow(w);OleUninitialize();return 2;}error(e);}
    if(recentProjectsLoadFailed){app.notice=L"Recent project settings are invalid; original file retained. Recent projects are temporary.";title();}
    if(app.shortcutsLoadFailed){app.notice=L"Shortcut settings are invalid; defaults are in use. Original file retained.";title();}
    MSG msg={};while(GetMessage(&msg,nullptr,0,0)>0){try{dispatchEditorMessage(msg);}catch(const std::exception& e){error(e);}}
    app.renderer.reset();OleUninitialize();return int(msg.wParam);
}
