// Windows regression: parent-hidden is not the child's WS_VISIBLE state.
// Run before creating test layers, then exercise hidden-parent tool changes.
static bool toolHeaderMatches(int tool,bool effective,std::ostream& log){
    const std::vector<int> navigationFields={NavigationZoom,NavigationUnit,NavigationHelp};
    const std::vector<int> shapeFields={ShapeMode,ShapeParameter,ShapeParameterLabel,ShapeParameterSlider,ShapeFill,ShapeFillLabel};
    const std::vector<int> retouchFields={RetouchMode,RetouchHardnessSlider,RetouchOpacitySlider,RetouchRadius,RetouchRadiusLabel,RetouchRadiusSlider};
    const std::vector<int> cloneFields={1001,BrushSize,1011,BrushOpacity,1014,BrushHardness,CloneAligned,CloneSampleLayers,CloneSourceInfo};
    const std::vector<int> gradientFields={GradientShapeSelect,GradientStyleSelect,GradientReverse,GradientOpacity,GradientOpacityLabel,GradientApply,GradientCancel};
    const std::vector<int> move={1006,PosX,1007,PosY,1008,SizeW,1009,SizeH,1010,Angle,Apply,TransformRatio,ToggleAutoSelect,TransformScale,TransformScaleLabel};
    const std::vector<int> brushSliders={BrushSizeSlider,BrushHardnessSlider,BrushOpacitySlider,BrushSmoothingSlider};
    const std::vector<int> brush={1001,BrushSize,1011,BrushOpacity,1013,BrushSmoothing,1014,BrushHardness,NewPaintLayer,MaskPaintPicker};
    const std::vector<int> eye={ToggleSampleRing,1012},cropFields={CropRatio,CropDimensions,CropApply,CropCancel,CropSnapping};
    const std::vector<int> selection={MarqueeShapeSelect,MarqueeModeSelect,MarqueeAntialias,PixelDeselect,MarqueeInfo},wandFields={WandTolerance,WandToleranceLabel,WandSampleSize,WandLayers,WandContiguous};
    std::set<int> expected={1005};auto add=[&](const std::vector<int>& ids){expected.insert(ids.begin(),ids.end());};
    if(tool==MoveTool&&app.handleEdit)expected.insert(TransformCancel);
    switch(tool){case HandTool:expected.insert(NavigationHelp);break;case ZoomTool:add(navigationFields);break;case ShapeTool:expected.insert({ShapeMode,ShapeFill,ShapeFillLabel});if(app.shapeKind!=ShapeKind::Ellipse)expected.insert({ShapeParameter,ShapeParameterLabel,ShapeParameterSlider});break;case HealingTool:case SmearTool:expected.insert({1001,BrushSize,BrushSizeSlider,1011,BrushOpacity,1014,BrushHardness,RetouchMode,RetouchHardnessSlider,RetouchOpacitySlider});if(tool==SmearTool&&smearMode==SmearMode::Blur)expected.insert({RetouchRadius,RetouchRadiusLabel,RetouchRadiusSlider});break;case CloneTool:add(cloneFields);expected.insert({BrushSizeSlider,BrushHardnessSlider,BrushOpacitySlider});break;case GradientTool:add(gradientFields);break;case MoveTool:add(move);break;case BrushTool:case EraseTool:add(brush);expected.erase(maskSelected()?NewPaintLayer:MaskPaintPicker);add(brushSliders);break;case EyedropperTool:add(eye);break;case CropTool:add(cropFields);break;
        case MarqueeTool:expected.insert({MarqueeShapeSelect,MarqueeModeSelect,PixelDeselect,MarqueeInfo});if(marquee.shape==MarqueeShape::Ellipse)expected.insert(MarqueeAntialias);break;
        case LassoTool:add(selection);break;case WandTool:add(wandFields);expected.insert({MarqueeModeSelect,MarqueeAntialias,PixelDeselect});break;}
    bool correct=true;for(const auto& group:{navigationFields,shapeFields,retouchFields,cloneFields,gradientFields,move,brush,brushSliders,eye,cropFields,selection,wandFields,std::vector<int>{1005,TransformCancel}})for(int id:group){
        bool shown=effective?IsWindowVisible(ctl(id))!=FALSE:(GetWindowLongPtr(ctl(id),GWL_STYLE)&WS_VISIBLE)!=0;
        if(shown!=bool(expected.count(id))){correct=false;log<<"HEADER visibility mismatch tool="<<tool<<" control="<<id<<" expected="<<bool(expected.count(id))<<" actual="<<shown<<" effective="<<effective<<"\n";}
    }return correct;
}
static void smokeStartupHeader(bool shown){
    std::ofstream log(app.smokePath.wstring()+L".startup.checks.txt",shown?std::ios::app:std::ios::out);
    auto check=[&](bool correct,const char* label){if(!correct){log.flush();throw std::runtime_error(std::string("UI startup test failed: ")+label);}++app.startupHeaderChecks;log<<"PASS "<<label<<"\n";};
    check(app.doc.layers.empty()&&!app.active()&&app.tool==MoveTool&&bool(IsWindowVisible(app.window))==shown,shown?"shown startup has an untouched empty document and Move tool":"pre-show startup has an untouched empty document and hidden parent");
    check(toolHeaderMatches(MoveTool,shown,log),shown?"first displayed blank startup exposes ONLY Move parameters":"before first show inactive tool controls have their own visibility cleared");
    if(shown){
        // Exercise the untouched launch BEFORE fixture setup or any test's fit().
        // The older auto-fit regression first called fit(), masking this path.
        auto launchFits=[](){RECT area{};GetClientRect(app.canvas,&area);double inset=effectiveRulers()?app.u(18):0;return app.autoFit&&std::abs(app.zoom-fitZoom(area.right-inset,area.bottom-inset,app.doc.width,app.doc.height,app.dpi))<1e-10&&app.panX==0&&app.panY==0;};
        WINDOWPLACEMENT placement{sizeof(placement)};GetWindowPlacement(app.window,&placement);auto revision=app.doc.revision;
        check(launchFits(),"untouched fresh launch starts in automatic fit without using Fit command");
        SendMessage(app.window,WM_SYSCOMMAND,SC_MAXIMIZE,0);check(IsZoomed(app.window)&&launchFits(),"first direct maximize of fresh launch recalculates fit without preparatory Fit call");
        SendMessage(app.window,WM_SYSCOMMAND,SC_RESTORE,0);check(!IsZoomed(app.window)&&launchFits(),"fresh launch restore retains automatic fit without preparatory Fit call");
        check(app.doc.revision==revision&&!app.history.canUndo(),"fresh startup maximize and restore leave empty document history untouched");SetWindowPlacement(app.window,&placement);
        RedrawWindow(app.window,nullptr,nullptr,RDW_INVALIDATE|RDW_ALLCHILDREN|RDW_UPDATENOW);smokeCapture(app.smokePath.wstring()+L".startup.png");
    }
}
static void smokeHiddenToolHeaders(const std::function<void(bool,const char*)>& check,std::ostream& log){
    int savedTool=app.tool;auto savedShape=marquee.shape;auto revision=app.doc.revision;auto layerCount=app.doc.layers.size();
    marquee.shape=MarqueeShape::Rectangle;
    for(int tool:{MoveTool,BrushTool,EraseTool,EyedropperTool,CropTool,MarqueeTool,LassoTool,WandTool,GradientTool,CloneTool,HealingTool,SmearTool,ShapeTool,HandTool,ZoomTool}){
        ShowWindow(app.window,SW_HIDE);app.tool=tool;refreshTools();check(toolHeaderMatches(tool,false,log),"tool refresh under hidden parent sets exactly its own header controls");
        ShowWindow(app.window,SW_SHOWNOACTIVATE);check(toolHeaderMatches(tool,true,log),"showing parent after tool refresh exposes no inactive tool controls");
    }
    ShowWindow(app.window,SW_HIDE);app.tool=MarqueeTool;marquee.shape=MarqueeShape::Ellipse;refreshTools();check(toolHeaderMatches(MarqueeTool,false,log),"hidden-parent ellipse refresh includes anti-alias and excludes crop controls");
    ShowWindow(app.window,SW_SHOWNOACTIVATE);check(toolHeaderMatches(MarqueeTool,true,log),"ellipse anti-alias remains correctly visible after parent shows");
    app.tool=savedTool;marquee.shape=savedShape;refreshTools();check(app.doc.revision==revision&&app.doc.layers.size()==layerCount,"header visibility regression checks never edit the document");
}
