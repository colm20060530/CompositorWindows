{
    bool guideSavedRulers=app.showsRulers,guideSavedVisible=app.showsGuides,guideSavedLock=app.locksGuides;auto guideSavedSnap=app.snapPreference;bool guideSavedAuto=app.transformAutoSelect;
    auto guideInstall=[&](bool snapping=false){cancelGuideDrag();app.showsRulers=true;app.showsGuides=true;app.locksGuides=false;app.snapPreference={snapping,false,false,true};app.transformAutoSelect=false;reset();};
    auto rulerPress=[&](bool vertical){screenMouse(WM_LBUTTONDOWN,vertical?TransformPoint{double(app.u(9)),double(app.u(140))}:TransformPoint{double(app.u(200)),double(app.u(9))});};
    guideInstall();check(app.showsRulers&&rulerMajorStep(app.zoom/app.dpi)*app.zoom>=70*app.dpi,"native ruler ticks retain readable logical screen spacing");
    auto guidePixels=composite(app.doc);auto guideRevision=app.doc.revision;press('R',true);check(!app.showsRulers&&!app.history.canUndo()&&app.doc.revision==guideRevision,"Ctrl R toggles rulers without editing pixels or history");press('R',true);
    rulerPress(true);check(app.guideEdit&&app.guideEdit->isNew&&app.guideEdit->guide.axis==GuideAxis::Vertical&&GetCapture()==app.canvas&&GetCursor()==LoadCursor(nullptr,IDC_SIZEWE),"left ruler press begins captured vertical guide with resize cursor");mouse(WM_MOUSEMOVE,420,140);
    check(app.doc.guides.empty()&&!app.history.canUndo()&&std::abs(app.guideEdit->guide.position-420)<1/app.zoom,"guide drag preview preserves document until mouse release");auto guideVertical=app.guideEdit->guide;mouse(WM_LBUTTONUP,420,140);
    check(!app.guideEdit&&app.doc.guides==std::vector<CanvasGuide>{guideVertical}&&app.history.canUndo()&&sameImage(composite(app.doc),guidePixels),"ruler release commits guide but not flattened image pixels");
    command(Undo);check(app.doc.guides.empty()&&!app.history.canUndo(),"one undo removes created guide");command(Redo);check(app.doc.guides==std::vector<CanvasGuide>{guideVertical},"redo restores guide identity and fractional position");
    rulerPress(false);mouse(WM_MOUSEMOVE,200,280);auto guideHorizontal=app.guideEdit->guide;mouse(WM_LBUTTONUP,200,280);
    check(app.doc.guides.size()==2&&app.doc.guides.back().axis==GuideAxis::Horizontal&&std::abs(guideHorizontal.position-280)<1/app.zoom,"top ruler creates independent horizontal reference");
    screenMouse(WM_MOUSEMOVE,{double(app.u(9)),double(app.u(140))});check(GetCursor()==LoadCursor(nullptr,IDC_SIZEWE),"hover over left ruler preserves guide creation cursor");
    mouse(WM_MOUSEMOVE,420,140);check(GetCursor()==LoadCursor(nullptr,IDC_SIZEWE),"Move hover on vertical guide distinguishes line from four-arrow movement");
    check(waitForDisplay(),"guide fixture reaches native display");RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".guides.png",app.window,true);
    app.history.clear();mouse(WM_LBUTTONDOWN,420,140);mouse(WM_MOUSEMOVE,450,140);
    check(app.guideEdit&&!app.guideEdit->isNew&&app.doc.guides[0]==guideVertical&&!app.history.canUndo(),"Move tool drags guide as an uncommitted edit instead of moving image");auto guideMoved=app.guideEdit->guide;mouse(WM_LBUTTONUP,450,140);
    check(app.doc.guides[0]==guideMoved&&samePlacement(app.doc.layers[0],item)&&app.history.canUndo(),"guide move changes only reference and commits once");command(Undo);check(app.doc.guides[0]==guideVertical&&!app.history.canUndo(),"one undo restores guide move");
    mouse(WM_LBUTTONDOWN,420,140);mouse(WM_LBUTTONUP,420,140);check(!app.history.canUndo()&&app.doc.guides[0]==guideVertical,"guide click without displacement adds no history");
    mouse(WM_LBUTTONDOWN,422,140);mouse(WM_LBUTTONUP,422,140);check(!app.history.canUndo()&&app.doc.guides[0]==guideVertical,"click within guide hit tolerance does not nudge reference or add undo");
    mouse(WM_LBUTTONDOWN,420,140);screenMouse(WM_LBUTTONUP,{double(app.u(200)),double(app.u(9))});
    check(app.doc.guides==std::vector<CanvasGuide>{guideHorizontal}&&app.history.canUndo(),"drag existing guide onto either ruler deletes reference");command(Undo);check(app.doc.guides.size()==2,"undo guide deletion restores both references");app.history.clear();
    rulerPress(true);screenMouse(WM_LBUTTONUP,{double(app.u(9)),double(app.u(150))});check(app.doc.guides.size()==2&&!app.history.canUndo(),"new guide released back on ruler cancels without history");
    mouse(WM_LBUTTONDOWN,420,140);mouse(WM_MOUSEMOVE,470,140);press(VK_ESCAPE);check(!app.guideEdit&&app.doc.guides[0]==guideVertical&&!app.history.canUndo(),"Escape cancels existing guide draft");
    rulerPress(true);mouse(WM_MOUSEMOVE,480,140);ReleaseCapture();check(!app.guideEdit&&app.doc.guides.size()==2&&!app.history.canUndo(),"capture loss cancels new guide without modifying document");
    press(VK_OEM_1,true,true);check(app.locksGuides&&!app.history.canUndo(),"Ctrl Alt semicolon locks guides as a remembered UI preference");mouse(WM_LBUTTONDOWN,420,140);check(!app.guideEdit,"locked guide cannot begin movement");mouse(WM_LBUTTONUP,420,140);
    app.snapPreference.enabled=true;auto guideTargets=transformSnapTargets(app.doc,{0},app.snapPreference,app.showsGuides);check(guideTargets.xs==std::vector<double>{guideVertical.position},"locked visible guide continues to attract transforms");press(VK_OEM_1,true,true);
    press(VK_OEM_1,true);check(!app.showsGuides&&transformSnapTargets(app.doc,{0},app.snapPreference,app.showsGuides).xs.empty()&&!app.history.canUndo(),"Ctrl semicolon hides references and removes their snap targets without history");press(VK_OEM_1,true);
    app.transformAutoSelect=true;mouse(WM_LBUTTONDOWN,260,160);mouse(WM_MOUSEMOVE,317,160);
    check(app.handleEdit&&app.snapLines.x==guideVertical.position&&std::abs(app.handleEdit->draft.x+app.handleEdit->draft.width-guideVertical.position)<1e-8,"image movement snaps its right edge to stored fractional guide position");command(SnapToGuides);
    check(!app.snapPreference.guides&&!app.snapLines.x,"guide snap switch releases active transform attraction");command(SnapToGuides);check(app.snapLines.x==guideVertical.position,"guide snap switch reapplies active transform attraction");press(VK_ESCAPE);
    app.history.clear();command(ClearGuides);check(app.doc.guides.empty()&&app.history.canUndo()&&(GetMenuState(editorMenu(),ClearGuides,MF_BYCOMMAND)&MF_GRAYED),"Clear Guides removes all references in one undo and disables empty command");command(Undo);check(app.doc.guides.size()==2&&!app.history.canUndo(),"undo restores complete cleared guide set");
    auto guidePackage=app.smokePath;guidePackage+=L".guides.comp";saveProject(app.doc,guidePackage);check(loadProject(guidePackage).guides==app.doc.guides,"native-created guide coordinates survive saved project reopen");
    app.showsRulers=true;app.showsGuides=false;app.locksGuides=true;app.snapPreference.guides=false;chrome::saveWidth();app.showsRulers=false;app.showsGuides=true;app.locksGuides=false;app.snapPreference.guides=true;chrome::loadWidth();
    check(app.showsRulers&&!app.showsGuides&&app.locksGuides&&!app.snapPreference.guides,"all four guide workspace preferences reload independently");
    {std::ofstream old(chrome::layoutPath());old<<"312\n1\n0\n1\n1\n1\n";}app.showsRulers=false;app.showsGuides=true;app.locksGuides=false;app.snapPreference.guides=true;chrome::loadWidth();check(!app.showsRulers&&app.showsGuides&&!app.locksGuides&&app.snapPreference.guides,"old six-field settings retain source guide defaults");
    #include "guide_queue_ui_tests.h"
    app.showsRulers=guideSavedRulers;app.showsGuides=guideSavedVisible;app.locksGuides=guideSavedLock;app.snapPreference=guideSavedSnap;app.transformAutoSelect=guideSavedAuto;chrome::saveWidth();reset();
}
