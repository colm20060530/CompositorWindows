// MIT TransformInspector / LayerAppearanceControls: Win32 focus transactions.
struct InspectorUI {bool updating=false,finishing=false,composing=false,moved=false;HWND composingWindow=nullptr,scrubWindow=nullptr;int dragging=0;double base=0;POINT start{};} inspector;
static bool inspectorTransform(int id){return id==PosX||id==PosY||id==SizeW||id==SizeH||id==Angle||id==TransformScale;}
static std::optional<InspectorField> inspectorField(int id){
    switch(id){case PosX:return InspectorField::X;case PosY:return InspectorField::Y;case SizeW:return InspectorField::Width;case SizeH:return InspectorField::Height;case Angle:return InspectorField::Angle;case TransformScale:return InspectorField::Scale;case LayerOpacityPercent:return InspectorField::Opacity;default:return {};}
}
static int inspectorLabelField(int id){switch(id){case 1006:return PosX;case 1007:return PosY;case 1008:return SizeW;case 1009:return SizeH;case 1010:return Angle;case TransformScaleLabel:return TransformScale;case 1004:return LayerOpacityPercent;default:return 0;}}
static std::pair<double,double> inspectorPixels(){
    auto target=handleTarget(app.doc,maskSelected(),app.selection.ids);if(!target){
        // A hidden raster has no transform handle target, but its scale display
        // still refers to its real source pixels, never an artificial 1px image.
        if(auto l=app.active()){if(l->adjustment||maskSelected())return {l->width,l->height};if(l->image)return {l->image->width,l->image->height};}
        return {1,1};}
    auto p=app.handleEdit?app.handleEdit->original:target->placement;
    if(target->kind==HandleTargetKind::Layer&&app.active()->image)return {app.active()->image->width,app.active()->image->height};
    if(target->kind==HandleTargetKind::Mask)return {app.active()->width,app.active()->height};
    return {p.width,p.height};
}
static double inspectorCurrent(int id){if(id==LayerOpacityPercent)return app.active()?app.active()->opacity*100:100;auto p=activePlacement();return p?inspectorValue(*p,*inspectorField(id),inspectorPixels().first):0;}
static bool samplingTracking=false,samplingCreated=false;static LayerSampling samplingBefore=LayerSampling::High;
static void refreshInspector(bool force){
    if(!ctl(TransformScale))return;bool saved=inspector.updating;inspector.updating=true;
    // EnableWindow sends WM_CANCELMODE, even for a redundant enable. Do not
    // cancel a label's native capture while refreshing its live preview.
    auto enable=[](HWND window,bool enabled){if(bool(IsWindowEnabled(window))!=enabled)EnableWindow(window,enabled);};
    auto put=[&](int id,const std::wstring& value){if((force||GetFocus()!=ctl(id))&&text(ctl(id))!=value)set(id,value);};
    auto target=handleTarget(app.doc,maskSelected(),app.selection.ids);
    bool supportsSampling=target&&target->kind!=HandleTargetKind::Group&&!(app.handleEdit&&app.handleEdit->corners);
    auto samplingValue=app.handleEdit?app.handleEdit->draft.sampling:target?target->placement.sampling:LayerSampling::High;
    enable(ctl(TransformSampling),supportsSampling);enable(ctl(TransformSamplingLabel),target.has_value());
    if(text(ctl(TransformSamplingLabel))!=tr(L"Sampling"))set(TransformSamplingLabel,tr(L"Sampling"));
    wchar_t first[80]{};SendMessage(ctl(TransformSampling),CB_GETLBTEXT,0,LPARAM(first));
    if(SendMessage(ctl(TransformSampling),CB_GETCOUNT,0,0)!=3||std::wstring(first)!=tr(L"Nearest")){
        SendMessage(ctl(TransformSampling),CB_RESETCONTENT,0,0);for(auto title:{L"Nearest",L"Smooth",L"High quality"})SendMessage(ctl(TransformSampling),CB_ADDSTRING,0,LPARAM(tr(title)));
    }
    if(!samplingTracking)SendMessage(ctl(TransformSampling),CB_SETCURSEL,target&&target->kind!=HandleTargetKind::Group?int(samplingValue):-1,0);
    auto p=activePlacement();for(int id:{PosX,PosY,SizeW,SizeH,Angle,TransformScale}){enable(ctl(id),p.has_value()&&!(app.handleEdit&&app.handleEdit->corners));if(app.handleEdit||force||id==TransformScale){if(p)put(id,number(inspectorCurrent(id)));else put(id,L"");}}
    for(int id:std::initializer_list<int>{1006,1007,1008,1009,1010,TransformScaleLabel})enable(ctl(id),p.has_value());
    bool opacity=app.active()&&!multipleLayers()&&!app.handleEdit;enable(ctl(LayerOpacityPercent),opacity);enable(ctl(1004),opacity);
    put(LayerOpacityPercent,app.active()?number(app.active()->opacity*100):L"");
    if(text(ctl(1004))!=tr(L"Opacity"))set(1004,tr(L"Opacity"));inspector.updating=saved;
}
static bool updateInspector(int id,double numberValue){
    if(app.handleEdit&&app.handleEdit->corners)return false;
    if(inspector.updating||app.updating||!std::isfinite(numberValue))return false;
    if(id==LayerOpacityPercent){if(!app.active()||multipleLayers()||app.handleEdit)return false;previewOpacity(std::clamp(numberValue,0.,100.),TB_THUMBTRACK);refreshInspector();return true;}
    if(!inspectorTransform(id)||!IsWindowEnabled(ctl(id)))return false;
    if(!app.handleEdit&&!beginHandleEdit(false,true))return false;
    auto pixels=inspectorPixels();auto next=inspectorPlacement(app.handleEdit->draft,*inspectorField(id),numberValue,app.locksTransformRatio,pixels.first,pixels.second,inspector.dragging==id);if(!next)return false;
    if(!samePlacement(*next,app.handleEdit->draft)){auto candidate=*app.handleEdit;candidate.draft=*next;candidate.preview();app.handleEdit->draft=*next;requestRender(true);}
    refreshInspector();return true;
}
static void finishInspectorField(){
    if(inspector.finishing)return;inspector.finishing=true;
    try {
    if(app.handleEdit&&app.handleEdit->fromFields)finishHandleEdit();
    if(app.opacityBefore)finishOpacity();refreshInspector(true);
    }catch(...){inspector.finishing=false;throw;}inspector.finishing=false;
}
static void finishInspectorScrub(bool cancel=false){
    if(!inspector.dragging)return;auto captured=inspector.scrubWindow;inspector.dragging=0;inspector.scrubWindow=nullptr;
    if(cancel&&app.handleEdit)finishHandleEdit(true);else finishInspectorField();
    if(captured&&GetCapture()==captured)ReleaseCapture();SetCursor(LoadCursor(nullptr,IDC_ARROW));
}
static bool inspectorControl(int id,int event){
    // SS_NOTIFY labels share notification code zero with buttons. A readonly
    // label is not an editor command and must never implicitly apply a draft.
    if(inspectorLabelField(id))return true;
    if(!inspectorField(id))return false;if(inspector.updating||inspector.finishing)return true;
    if(event==EN_CHANGE&&GetFocus()==ctl(id)&&!inspector.composing){auto value=inspectorNumber(text(ctl(id)),id==TransformScale||id==LayerOpacityPercent);if(value)updateInspector(id,*value);}
    if(event==EN_KILLFOCUS&&!inspector.composing){finishInspectorField();}return true;
}
static bool samplingControl(int id,int event){
    if(id!=TransformSampling)return false;if(inspector.updating||app.handleEdit&&app.handleEdit->corners)return true;
    if(event==CBN_DROPDOWN){samplingTracking=true;samplingCreated=!app.handleEdit;auto target=handleTarget(app.doc,maskSelected(),app.selection.ids);samplingBefore=app.handleEdit?app.handleEdit->draft.sampling:target?target->placement.sampling:LayerSampling::High;}
    if(event==CBN_SELCHANGE){int mode=int(SendMessage(ctl(id),CB_GETCURSEL,0,0));auto target=handleTarget(app.doc,maskSelected(),app.selection.ids);
        if(mode<0||mode>2||!target||target->kind==HandleTargetKind::Group)return true;
        auto current=app.handleEdit?app.handleEdit->draft.sampling:target->placement.sampling;
        if(current!=LayerSampling(mode)&&beginHandleEdit(false,true)){app.handleEdit->draft.sampling=LayerSampling(mode);requestRender(true);refreshInspector();if(!samplingTracking&&app.handleEdit->fromFields)finishInspectorField();}
    }
    if(event==CBN_SELENDOK){samplingTracking=false;if(app.handleEdit&&app.handleEdit->fromFields)finishInspectorField();else refreshInspector();}
    if(event==CBN_SELENDCANCEL){samplingTracking=false;if(app.handleEdit){if(samplingCreated&&app.handleEdit->fromFields)finishHandleEdit(true);else {app.handleEdit->draft.sampling=samplingBefore;refreshInspector();requestRender();}}else refreshInspector();}
    return true;
}
static bool samplingKey(MSG& msg){
    if(msg.message!=WM_KEYDOWN||SendMessage(ctl(TransformSampling),CB_GETDROPPEDSTATE,0,0))return false;
    if(msg.wParam==VK_TAB){auto next=GetNextDlgTabItem(app.window,GetFocus(),(GetKeyState(VK_SHIFT)&0x8000)!=0);if(next)SetFocus(next);return true;}
    if(msg.wParam==VK_RETURN){finishInspectorField();SetFocus(app.canvas);return true;}
    if(msg.wParam==VK_ESCAPE){if(app.handleEdit)finishHandleEdit(true);SetFocus(app.canvas);return true;}return false;
}
static void moveInspectorScrub(int field,int x){
    double delta=(x-inspector.start.x)/app.dpi;if(std::abs(delta)>=1)inspector.moved=true;if(!inspector.moved)return;
    double proposed=inspector.base+delta;if(field!=LayerOpacityPercent)proposed=std::round(proposed);updateInspector(field,proposed);
}
static bool inspectorKey(MSG& message){
    if(message.message!=WM_KEYDOWN)return false;int id=GetDlgCtrlID(GetFocus());bool edit=bool(inspectorField(id))&&GetFocus()==ctl(id);
    if(inspector.dragging&&message.wParam==VK_ESCAPE){finishInspectorScrub(true);SetFocus(app.canvas);return true;}
    if(!edit||inspector.composing)return false;
    if(message.wParam==VK_UP||message.wParam==VK_DOWN){if(GetKeyState(VK_CONTROL)&0x8000||GetKeyState(VK_MENU)&0x8000)return false;double step=(GetKeyState(VK_SHIFT)&0x8000)?10:1;
        if(updateInspector(id,inspectorCurrent(id)+(message.wParam==VK_UP?step:-step))){inspector.updating=true;set(id,number(inspectorCurrent(id)));inspector.updating=false;SendMessage(ctl(id),EM_SETSEL,0,-1);}return true;}
    if(message.wParam==VK_TAB){auto next=GetNextDlgTabItem(app.window,GetFocus(),(GetKeyState(VK_SHIFT)&0x8000)!=0);if(next)SetFocus(next);return true;}
    if(message.wParam==VK_ESCAPE){if(app.handleEdit)finishHandleEdit(true);else finishInspectorField();SetFocus(app.canvas);return true;}
    if(message.wParam==VK_RETURN){if(app.handleEdit&&!app.handleEdit->fromFields){
        auto typed=inspectorNumber(text(ctl(id)),id==TransformScale);auto pixels=inspectorPixels();auto next=typed?inspectorPlacement(app.handleEdit->draft,*inspectorField(id),*typed,app.locksTransformRatio,pixels.first,pixels.second):std::nullopt;
        // Commit the last valid focused draft, including wrapped angles. Keep
        // legacy pending text in other fields for the existing Apply path.
        if(!next||id==Angle){inspector.updating=true;set(id,number(next&&id==Angle?next->rotation:inspectorCurrent(id)));inspector.updating=false;}
        applyHandleFields();
    }else {finishInspectorField();SetFocus(app.canvas);}return true;}return false;
}
static LRESULT CALLBACK inspectorProc(HWND window,UINT message,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    try {
    int id=GetDlgCtrlID(window),field=inspectorLabelField(id);
    if(inspectorField(id)){
        if(message==WM_IME_STARTCOMPOSITION){inspector.composing=true;inspector.composingWindow=window;}
        if(message==WM_IME_ENDCOMPOSITION){inspector.composing=false;inspector.composingWindow=nullptr;inspectorControl(id,EN_CHANGE);}
        if(message==WM_KILLFOCUS&&inspector.composingWindow==window){inspector.composing=false;inspector.composingWindow=nullptr;}
    }
    if(field){
        if(!IsWindowEnabled(ctl(field))&&(message==WM_LBUTTONDOWN||message==WM_LBUTTONDBLCLK||message==WM_LBUTTONUP||message==WM_MOUSEMOVE))return 0;
        if(message==WM_SETCURSOR&&IsWindowEnabled(ctl(field))){SetCursor(LoadCursor(nullptr,IDC_SIZEWE));return TRUE;}
        if((message==WM_LBUTTONDOWN||message==WM_LBUTTONDBLCLK)&&IsWindowEnabled(ctl(field))){SetFocus(window);inspector.dragging=field;inspector.scrubWindow=window;inspector.moved=false;inspector.base=inspectorCurrent(field);inspector.start={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};SetCapture(window);SetCursor(LoadCursor(nullptr,IDC_SIZEWE));return 0;}
        if(message==WM_MOUSEMOVE&&inspector.dragging==field){moveInspectorScrub(field,GET_X_LPARAM(lp));SetCursor(LoadCursor(nullptr,IDC_SIZEWE));return 0;}
        if(message==WM_LBUTTONUP&&inspector.dragging==field){moveInspectorScrub(field,GET_X_LPARAM(lp));finishInspectorScrub();return 0;}
        if(inspector.dragging==field&&(message==WM_CAPTURECHANGED||message==WM_CANCELMODE||message==WM_KILLFOCUS))finishInspectorScrub();
    }
    }catch(const std::exception& e){
        auto captured=inspector.scrubWindow;inspector.dragging=0;inspector.scrubWindow=nullptr;inspector.finishing=false;
        if(captured&&GetCapture()==captured)ReleaseCapture();
        if(app.smoke){std::ofstream out(app.smokePath.wstring()+L".error.txt");out<<e.what();PostQuitMessage(2);}else error(e);return 0;
    }
    return DefSubclassProc(window,message,wp,lp);
}
