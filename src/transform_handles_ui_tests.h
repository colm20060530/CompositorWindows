{
    auto savedDoc=app.doc;auto savedSelection=app.selection;auto savedTarget=app.maskTarget;int savedTool=app.tool;bool savedControls=app.showsTransformControls,savedRatio=app.locksTransformRatio;
    BYTE handleTestsavedKeys[256];GetKeyboardState(handleTestsavedKeys);
    Document fixture;fixture.id=newID();fixture.width=640;fixture.height=400;fixture.active=0;Layer item;item.id=newID();item.name=L"Transform handles / 变换手柄";item.x=160;item.y=100;item.width=200;item.height=120;item.image=std::make_shared<Image>(200,120);
    for(int y=0;y<120;++y)for(int x=0;x<200;++x)item.image->at(x,y)=x<100?solid(220,65,60):solid(45,115,195);fixture.layers={item};
    auto keys=[&](bool ctrl=false,bool alt=false,bool shift=false){BYTE state[256]={};state[VK_CONTROL]=ctrl?0x80:0;state[VK_MENU]=alt?0x80:0;state[VK_SHIFT]=shift?0x80:0;SetKeyboardState(state);};
    auto reset=[&]{finishHandleEdit(true);finishDrag();cancelMarquee();keys();app.doc=fixture;app.selection={};app.maskTarget.clear();app.viewsMaskAlone=false;app.history.clear();app.tool=MoveTool;app.showsTransformControls=true;app.locksTransformRatio=true;sync();app.autoFit=false;app.zoom=1;app.panX=app.panY=0;double fixtureOriginX,fixtureOriginY;canvasOrigin(fixtureOriginX,fixtureOriginY);app.panX=std::round(fixtureOriginX)-fixtureOriginX;app.panY=std::round(fixtureOriginY)-fixtureOriginY;requestRender();SetFocus(app.canvas);};
    auto press=[&](int code,bool ctrl=false,bool alt=false,bool shift=false){keys(ctrl,alt,shift);MSG msg{};msg.message=WM_KEYDOWN;msg.wParam=code;bool used=key(msg);keys();return used;};
    auto screenMouse=[&](UINT event,TransformPoint p){SendMessage(app.canvas,event,event==WM_LBUTTONUP?0:MK_LBUTTON,MAKELPARAM(int(std::round(p.x)),int(std::round(p.y))));};
    auto sameImage=[](const Image& a,const Image& b){return a.width==b.width&&a.height==b.height&&std::memcmp(a.pixels.data(),b.pixels.data(),a.pixels.size()*4)==0;};
    reset();check(transformOverlayVisible()&&IsWindowVisible(ctl(TransformRatio))&&!IsWindowVisible(ctl(TransformCancel)),"Move shows eight-handle interaction and ratio control without an idle cancel button");
    // Exercise actual cursor state AFTER WM_MOUSEMOVE, the message which used
    // to overwrite WM_SETCURSOR's resize cursor with the generic Move cursor.
    const wchar_t* expectedHandleCursors[]={IDC_SIZENWSE,IDC_SIZENS,IDC_SIZENESW,IDC_SIZEWE,IDC_SIZENWSE,IDC_SIZENS,IDC_SIZENESW,IDC_SIZEWE};
    auto cursorGeometry=handleGeometry(item);
    for(int i=0;i<8;++i){SetCursor(LoadCursor(nullptr,IDC_SIZEALL));screenMouse(WM_MOUSEMOVE,cursorGeometry.handles[i]);check(GetCursor()==LoadCursor(nullptr,expectedHandleCursors[i]),"hover motion preserves the correct native resize cursor on every corner and edge");}
    screenMouse(WM_MOUSEMOVE,cursorGeometry.rotation);check(GetCursor()==rotationCursor(app.dpi),"hover motion distinguishes rotation from the four-arrow Move cursor");
    mouse(WM_MOUSEMOVE,260,160);check(GetCursor()==LoadCursor(nullptr,IDC_SIZEALL),"ordinary image body retains the four-arrow Move cursor");
    app.doc.layers[0].rotation=90;requestRender();check(waitForDisplay(),"rotated cursor fixture reaches native display");cursorGeometry=handleGeometry(*app.active());
    screenMouse(WM_MOUSEMOVE,cursorGeometry.handles[3]);check(GetCursor()==LoadCursor(nullptr,IDC_SIZENS),"ninety-degree rotated right edge uses a vertical resize cursor");
    reset();
    auto handleTesthit=handleGeometry(item).hit(handleGeometry(item).handles[4],10*app.dpi);check(handleTesthit&&handleTesthit->second==4,"native viewport maps lower right resize handle");
    mouse(WM_LBUTTONDOWN,360,220);check(app.handleEdit&&app.handleEdit->drag&&app.handleEdit->drag->mode==TransformMode::Resize&&GetCapture()==app.canvas&&!app.dragging,"native corner press starts transient handle resize rather than body move");
    check(GetCursor()==LoadCursor(nullptr,IDC_SIZENWSE),"resize capture immediately retains the diagonal resize cursor");
    SetCursor(LoadCursor(nullptr,IDC_SIZEALL));
    mouse(WM_MOUSEMOVE,400,260);check(app.handleEdit&&app.doc.layers[0].image==item.image&&app.doc.layers[0].width==200&&!app.history.canUndo(),"native handle preview leaves original raster pose and history untouched");
    check(GetCursor()==LoadCursor(nullptr,IDC_SIZENWSE),"captured pointer motion refreshes resize cursor even without a new WM_SETCURSOR");
    check(std::abs(app.handleEdit->draft.width/app.handleEdit->draft.height-200./120)<.01,"native default ratio preserves layer aspect within whole-pixel preview rounding");
    check(waitForDisplay()&&sameImage(*app.display,composite(app.handleEdit->preview()))&&app.displayedTransformToken==app.handleEdit->token&&samePlacement(*app.displayedTransform,app.handleEdit->draft),"native image and handle overlay share the completed transformed frame");
    auto roundedPreview=*app.display;
    mouse(WM_LBUTTONUP,400,260);check(!app.handleEdit&&GetCapture()!=app.canvas&&app.doc.layers[0].width>200&&app.history.canUndo()&&app.doc.layers[0].image==item.image,"ordinary handle release commits one non-destructive resized layer");
    auto committed=app.doc;check(waitForDisplay()&&sameImage(*app.display,composite(committed))&&sameImage(*app.display,roundedPreview),"released native transform equals last whole-pixel preview without a release jump");
    command(Undo);check(samePlacement(app.doc.layers[0],item)&&!app.history.canUndo()&&app.doc.layers[0].image==item.image,"one native Undo restores original handle placement and source");command(Redo);check(samePlacement(app.doc.layers[0],committed.layers[0]),"native Redo restores complete handle resize");
    reset();check(press('T',true)&&app.handleEdit&&app.handleEdit->persistent&&GetFocus()==app.canvas&&IsWindowVisible(ctl(TransformCancel)),"Ctrl T starts persistent transform with visible cancel and canvas focus");
    mouse(WM_LBUTTONDOWN,360,220);mouse(WM_MOUSEMOVE,410,245);mouse(WM_LBUTTONUP,410,245);
    check(app.handleEdit&&!app.handleEdit->drag&&app.doc.layers[0].width==200&&!app.history.canUndo(),"persistent resize survives mouse release without committing original document");
    check(waitForDisplay(),"persistent resized image reaches worker before second handle gesture");auto resizedDraft=app.handleEdit->draft;auto geometry=handleGeometry(shownHandlePlacement());auto handleTestcenter=transformPoint(resizedDraft,{.5,.5});double ox,oy;canvasOrigin(ox,oy);
    screenMouse(WM_LBUTTONDOWN,geometry.rotation);keys(false,false,true);SetCursor(LoadCursor(nullptr,IDC_SIZEALL));screenMouse(WM_MOUSEMOVE,{ox+(handleTestcenter.x+resizedDraft.width/2)*app.zoom,oy+handleTestcenter.y*app.zoom});
    check(GetCursor()==rotationCursor(app.dpi),"captured rotation motion keeps its distinct cursor while the image turns");
    screenMouse(WM_LBUTTONUP,{ox+(handleTestcenter.x+resizedDraft.width/2)*app.zoom,oy+handleTestcenter.y*app.zoom});keys();
    check(app.handleEdit&&app.handleEdit->draft.rotation!=0&&std::fmod(app.handleEdit->draft.rotation,15)==0&&!app.history.canUndo(),"persistent rotation uses separate handle and held Shift fifteen-degree snap");
    auto finalDraft=app.handleEdit->draft;check(press(VK_RETURN)&&!app.handleEdit&&samePlacement(app.doc.layers[0],finalDraft)&&app.history.canUndo(),"Enter applies several persistent gestures as one layer transform");command(Undo);check(!app.history.canUndo()&&samePlacement(app.doc.layers[0],item),"one Undo restores original before all persistent resize and rotation gestures");
    reset();command(TransformControls);mouse(WM_LBUTTONDOWN,360,220);keys(false,false,true);mouse(WM_MOUSEMOVE,420,220);mouse(WM_LBUTTONUP,420,220);keys();
    check(app.handleEdit&&std::abs(app.handleEdit->draft.height-120)<2&&app.handleEdit->draft.width>250,"held Shift temporarily frees width without stretching height");
    check(press(VK_ESCAPE)&&!app.handleEdit&&!app.history.canUndo()&&samePlacement(app.doc.layers[0],item)&&app.doc.layers[0].image==item.image,"Escape after persistent gesture cancels whole draft and retains original pixels");
    reset();command(TransformControls);keys(false,true);mouse(WM_LBUTTONDOWN,360,220);mouse(WM_MOUSEMOVE,400,245);mouse(WM_LBUTTONUP,400,245);keys();auto altDraft=app.handleEdit->draft;
    check(std::hypot(altDraft.x+altDraft.width/2-260,altDraft.y+altDraft.height/2-160)<1.5,"native Alt resize retains the image handleTestcenter under mouse rounding");command(TransformCancel);
    check(!app.handleEdit&&!app.history.canUndo()&&!IsWindowVisible(ctl(TransformCancel)),"top Cancel restores entire edit and hides itself");
    reset();app.locksTransformRatio=false;refreshHandleControls();command(TransformControls);mouse(WM_LBUTTONDOWN,360,220);mouse(WM_MOUSEMOVE,140,220);mouse(WM_LBUTTONUP,140,220);
    check(app.handleEdit&&app.handleEdit->draft.flipX&&app.handleEdit->draft.width>0,"native free resize across opposite edge mirrors source instead of stopping at zero");command(TransformCancel);
    reset();mouse(WM_LBUTTONDOWN,360,220);mouse(WM_MOUSEMOVE,420,250);ReleaseCapture();check(!app.handleEdit&&!app.history.canUndo()&&samePlacement(app.doc.layers[0],item),"capture loss cancels transient handle preview without leaving a partial transform");
    reset();command(TransformControls);check(press(VK_RIGHT)&&press(VK_DOWN,false,false,true)&&app.handleEdit->draft.x==161&&app.handleEdit->draft.y==110&&!app.history.canUndo(),"persistent arrow and Shift arrow nudge draft one and ten pixels before confirmation");command(TransformCancel);
    reset();command(TransformControls);set(PosX,L"160.25");set(SizeW,L"240.50");set(Angle,L"12.75");SetFocus(ctl(SizeW));check(press(VK_RETURN)&&!app.handleEdit&&app.doc.layers[0].x==160.25&&app.doc.layers[0].width==240.5&&app.doc.layers[0].rotation==12.75,"typed transform fields retain fractional values and Enter confirms from text focus");command(Undo);
    reset();command(TransformControls);set(SizeW,L"0");bool invalid=false;try{applyHandleFields();}catch(const std::exception&){invalid=true;}
    check(invalid&&app.handleEdit&&!app.history.canUndo()&&samePlacement(app.doc.layers[0],item),"invalid typed dimension leaves persistent edit and original intact");command(TransformCancel);
    reset();command(TransformControls);press(VK_RETURN);check(!app.handleEdit&&!app.history.canUndo()&&app.doc.layers[0].image==item.image,"unchanged Ctrl T Enter creates no history or raster copy");
    reset();app.doc.layers[0].x=160.25;requestRender();mouse(WM_LBUTTONDOWN,360,220);mouse(WM_LBUTTONUP,360,220);check(!app.handleEdit&&!app.history.canUndo()&&app.doc.layers[0].x==160.25,"handle click without drag preserves preexisting fractional placement exactly");
    reset();command(TransformControls);mouse(WM_LBUTTONDOWN,260,160);mouse(WM_MOUSEMOVE,280,175);mouse(WM_LBUTTONUP,280,175);command(BrushTool);
    check(!app.handleEdit&&app.tool==BrushTool&&app.history.canUndo()&&app.doc.layers[0].x>170,"switching tools applies completed persistent draft before tool activation");
    #include "floating_transform_ui_tests.h"
    #include "edit_permissions_ui_tests.h"
    reset();addMask(app.doc.layers[0],true);app.maskTarget=item.id;sync();command(TransformControls);check(app.handleEdit&&app.handleEdit->kind==HandleTargetKind::Layer&&transformOverlayVisible()&&!app.history.canUndo(),"linked mask thumbnail starts the image-and-mask transform without changing assets");
    reset();Layer second=item;second.id=newID();app.doc.layers.push_back(second);app.selection.ids={item.id,second.id};app.selection.primary=item.id;sync();command(TransformControls);check(app.handleEdit&&app.handleEdit->kind==HandleTargetKind::Group&&app.handleEdit->members.size()==2&&transformOverlayVisible(),"multi-selection exposes one shared transform box with frozen members");
    reset();app.doc.layers[0].visible=false;sync();command(TransformControls);check(!app.handleEdit&&!transformOverlayVisible(),"hidden layer has no interactive handles or Ctrl T edit");
    reset();command(ShowTransformControls);check(!transformOverlayVisible()&&!app.showsTransformControls,"View can hide ordinary Move handles");command(TransformControls);check(transformOverlayVisible()&&app.handleEdit,"persistent Ctrl T exposes handles even when automatic Move controls are hidden");command(TransformCancel);
    bool hiddenRemembered=app.showsTransformControls;app.showsTransformControls=true;chrome::loadWidth();check(!app.showsTransformControls&&hiddenRemembered==false,"show-controls preference reloads alongside existing panel width without losing layout");command(ShowTransformControls);
    #include "extended_transform_ui_tests.h"
    #include "guide_ui_tests.h"
    #include "grid_ui_tests.h"
    #include "selection_snap_ui_tests.h"
    #include "levels_ui_tests.h"
    #include "curves_ui_tests.h"
    #include "hue_ui_tests.h"
#include "tonal_ui_tests.h"
#include "texture_ui_tests.h"
#include "finishing_ui_tests.h"
#include "spatial_ui_tests.h"
#include "dither_ui_tests.h"
#include "bloom_jpeg_ui_tests.h"
#include "gradient_ui_tests.h"
#include "clone_ui_tests.h"
#include "retouch_ui_tests.h"
#include "shape_ui_tests.h"
    reset();command(TransformControls);mouse(WM_LBUTTONDOWN,360,220);mouse(WM_MOUSEMOVE,400,245);mouse(WM_LBUTTONUP,400,245);check(waitForDisplay(),"native transform screenshot includes complete resized draft");
    check(text(app.window).find(tr(L" — Compositor Windows 1.0.0"))!=std::wstring::npos,"native screenshot window carries the current localized release title");
    RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".transform-handles.png",app.window,true);
    command(TransformCancel);reset();command(TransformControls);mouse(WM_LBUTTONDOWN,360,220);mouse(WM_MOUSEMOVE,420,245);app.renderer.reset();ReleaseCapture();
    check(!app.handleEdit&&!app.history.canUndo()&&samePlacement(app.doc.layers[0],item),"renderer shutdown then handle capture loss safely cancels preview");SendMessage(app.window,RenderReady,0,0);app.renderer=std::make_unique<Renderer>(app.window);
    finishHandleEdit(true);keys();app.doc=std::move(savedDoc);app.selection=std::move(savedSelection);app.maskTarget=savedTarget;app.tool=savedTool;app.showsTransformControls=savedControls;app.locksTransformRatio=savedRatio;app.history.clear();SetKeyboardState(handleTestsavedKeys);chrome::saveWidth();sync();fit();requestRender();
}
