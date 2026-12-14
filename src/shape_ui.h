// ShapeTool.swift / ShapeControls.swift / EditorCanvas.swift (MIT).
static const wchar_t* shapeNotice(){return L"Shape: drag to create a layer. Shift constrains; Alt centers boxes; Esc cancels.";}
static void cancelShape(){if(!app.shapeDraft)return;app.shapeDraft.reset();clearSnapLines();if(GetCapture()==app.canvas)ReleaseCapture();requestRender();}
static void refreshShapeControls(){
    bool shown=app.tool==ShapeTool,parameter=shown&&app.shapeKind!=ShapeKind::Ellipse;
    for(int id:{ShapeMode,ShapeFill,ShapeFillLabel})if(bool(GetWindowLongPtr(ctl(id),GWL_STYLE)&WS_VISIBLE)!=shown)ShowWindow(ctl(id),shown?SW_SHOW:SW_HIDE);
    for(int id:{ShapeParameter,ShapeParameterLabel,ShapeParameterSlider})if(bool(GetWindowLongPtr(ctl(id),GWL_STYLE)&WS_VISIBLE)!=parameter)ShowWindow(ctl(id),parameter?SW_SHOW:SW_HIDE);
    if(!shown)return;bool old=app.updating;app.updating=true;
    if(SendMessage(ctl(ShapeMode),CB_GETCOUNT,0,0)!=3||text(ctl(ShapeMode))!=tr(shapeName(app.shapeKind))){SendMessage(ctl(ShapeMode),CB_RESETCONTENT,0,0);for(auto kind:{ShapeKind::Rectangle,ShapeKind::Ellipse,ShapeKind::Line})SendMessage(ctl(ShapeMode),CB_ADDSTRING,0,LPARAM(tr(shapeName(kind))));SendMessage(ctl(ShapeMode),CB_SETCURSEL,int(app.shapeKind),0);}
    auto label=tr(app.shapeKind==ShapeKind::Line?L"Width":L"Radius");if(text(ctl(ShapeParameterLabel))!=label)set(ShapeParameterLabel,label);
    double n=app.shapeKind==ShapeKind::Line?app.shapeLineWidth:app.shapeCornerRadius;if(GetFocus()!=ctl(ShapeParameter))set(ShapeParameter,std::to_wstring(int(std::lround(n))));
    SendMessage(ctl(ShapeParameterSlider),TBM_SETRANGE,FALSE,MAKELPARAM(app.shapeKind==ShapeKind::Line?1:0,app.shapeKind==ShapeKind::Line?100:200));int position=int(std::min(n,app.shapeKind==ShapeKind::Line?100.:200.));if(SendMessage(ctl(ShapeParameterSlider),TBM_GETPOS,0,0)!=position)SendMessage(ctl(ShapeParameterSlider),TBM_SETPOS,TRUE,position);
    InvalidateRect(ctl(ShapeFill),nullptr,FALSE);app.updating=old;
}
static void layoutShapeControls(){if(app.tool!=ShapeTool)return;place(ShapeMode,100,50,156,180);place(ShapeParameterLabel,272,55,52,24);place(ShapeParameter,330,50,66,28);place(ShapeParameterSlider,410,50,130,28);int x=app.shapeKind==ShapeKind::Ellipse?272:558;place(ShapeFillLabel,x,55,46,24);place(ShapeFill,x+54,50,40,28);}
static double shapeParameter(){return app.shapeKind==ShapeKind::Line?app.shapeLineWidth:app.shapeCornerRadius;}
static void setShapeParameter(double n){n=std::clamp(n,app.shapeKind==ShapeKind::Line?1.:0.,5000.);if(app.shapeKind==ShapeKind::Line)app.shapeLineWidth=n;else app.shapeCornerRadius=n;bool old=app.updating;app.updating=true;set(ShapeParameter,std::to_wstring(int(std::lround(n))));app.updating=old;refreshShapeControls();}
static bool shapeControl(int id,int notification){
    if(id==ShapeMode){if(notification==CBN_SELCHANGE){cancelShape();int n=int(SendMessage(ctl(id),CB_GETCURSEL,0,0));if(n>=0&&n<3)app.shapeKind=ShapeKind(n);refreshShapeControls();layout();SetFocus(app.canvas);}return true;}
    if(id!=ShapeParameter)return false;if(notification==EN_CHANGE||notification==EN_KILLFOCUS){try{double n=value(id);if(notification==EN_KILLFOCUS)setShapeParameter(n);else if(n>=(app.shapeKind==ShapeKind::Line?1:0)&&n<=5000){if(app.shapeKind==ShapeKind::Line)app.shapeLineWidth=n;else app.shapeCornerRadius=n;refreshShapeControls();}}catch(...){if(notification==EN_KILLFOCUS)setShapeParameter(shapeParameter());}}return true;
}
struct ShapeScrub {HWND window;int x;double value;};static std::optional<ShapeScrub> shapeScrub;
static bool shapeControlMessage(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(app.tool!=ShapeTool)return false;int id=GetDlgCtrlID(w);
    if(id==ShapeParameter&&m==WM_KEYDOWN&&(wp==VK_UP||wp==VK_DOWN||wp==VK_RETURN)){try{setShapeParameter(value(id)+(wp==VK_RETURN?0:wp==VK_UP?1:-1));}catch(...){setShapeParameter(shapeParameter());}if(wp==VK_RETURN)SetFocus(app.canvas);return true;}
    if(id!=ShapeParameterLabel)return false;if(m==WM_SETCURSOR){SetCursor(LoadCursor(nullptr,IDC_SIZEWE));return true;}
    if(m==WM_LBUTTONDOWN&&!app.shapeDraft){shapeScrub=ShapeScrub{w,GET_X_LPARAM(lp),shapeParameter()};SetCapture(w);return true;}
    if(shapeScrub&&shapeScrub->window==w){if(m==WM_MOUSEMOVE){setShapeParameter(shapeScrub->value+(GET_X_LPARAM(lp)-shapeScrub->x)/app.dpi);return true;}if(m==WM_LBUTTONUP||m==WM_CAPTURECHANGED||m==WM_CANCELMODE){shapeScrub.reset();if(GetCapture()==w)ReleaseCapture();return true;}}return false;
}
static void cycleShape(){cancelShape();if(app.tool!=ShapeTool){command(ShapeTool);return;}app.shapeKind=ShapeKind((int(app.shapeKind)+1)%3);refreshShapeControls();layout();SetFocus(app.canvas);}
static ShapePoint shapePoint(POINT p){double x,y;documentPoint(p.x,p.y,x,y);app.snapLines={};if(app.snapPreference.enabled&&!(GetKeyState(VK_CONTROL)&0x8000)){auto point=snappedSelectionPoint({x,y},selectionSnapTargets(app.doc,app.snapPreference,app.showsGuides,app.showsGrid,app.layoutGrid),10*app.dpi/std::max(.0001,app.zoom),app.snapLines);x=point.x;y=point.y;}return {x,y};}
static void updateShape(POINT p){if(!app.shapeDraft)return;auto point=shapePoint(p);auto old=*app.shapeDraft;app.shapeDraft->update(point,(GetKeyState(VK_SHIFT)&0x8000)!=0,(GetKeyState(VK_MENU)&0x8000)!=0);const auto& next=*app.shapeDraft;if(old.x!=next.x||old.y!=next.y||old.width!=next.width||old.height!=next.height||old.end.x!=next.end.x||old.end.y!=next.end.y)requestRender(true);}
static void beginShape(POINT p){
    if(app.pixelMoveBusy||app.brushBefore||app.pixelMove||app.handleEdit||crop.rect||rangeEdit)return;
    auto point=shapePoint(p);app.shapeDraft.emplace(app.shapeKind,point,app.shapeCornerRadius);app.viewsMaskAlone=false;app.notice=shapeNotice();title();SetCapture(app.canvas);
}
static void finishShape(POINT p){
    if(!app.shapeDraft)return;updateShape(p);auto draft=*app.shapeDraft;app.shapeDraft.reset();clearSnapLines();if(GetCapture()==app.canvas)ReleaseCapture();
    auto output=std::make_shared<std::optional<Layer>>();std::array<double,3> color{GetRValue(app.color)/255.,GetGValue(app.color)/255.,GetBValue(app.color)/255.};double width=app.shapeLineWidth;app.pixelMoveBusy=true;
    try{bool done=runRetouchTask([output,draft,color,width](const std::atomic<bool>* stop){levelsCancelled(stop);*output=shapeLayer(draft,color,width);levelsCancelled(stop);},L"Rendering shape; Esc cancels.");app.pixelMoveBusy=false;
        if(done&&*output){auto layer=std::move(**output);std::wstring base=tr(shapeName(draft.kind));int number=1;for(;;++number){auto name=base+L" "+std::to_wstring(number);if(std::none_of(app.doc.layers.begin(),app.doc.layers.end(),[&](const Layer& l){return l.name==name;})){layer.name=std::move(name);break;}}
            auto next=app.doc;insertLayer(next,std::move(layer));app.maskTarget.clear();app.viewsMaskAlone=false;app.lastBrushEndpoint.reset();app.lastBrushDocument.clear();commit(std::move(next));app.notice=shapeNotice();title();
        }else requestRender();
    }catch(...){app.pixelMoveBusy=false;requestRender();throw;}
}
static bool shapeKey(MSG& msg){
    if(!app.shapeDraft)return false;
    if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE){cancelShape();return true;}
    if((msg.message==WM_KEYDOWN||msg.message==WM_KEYUP||msg.message==WM_SYSKEYDOWN||msg.message==WM_SYSKEYUP)&&(msg.wParam==VK_SHIFT||msg.wParam==VK_MENU)){
        double ox,oy;canvasOrigin(ox,oy);const auto p=app.shapeDraft->pointer;updateShape({int(std::lround(ox+p.x*app.zoom)),int(std::lround(oy+p.y*app.zoom))});return true;
    }return false;
}
