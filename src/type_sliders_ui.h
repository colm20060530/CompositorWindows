static bool typeSliderID(int id){return id==TypeSizeSlider||id==TypeTrackingSlider||id==TypeLeadingSlider;}
static double typeSliderValue(int id,int position){double t=std::clamp(position/10000.,0.,1.);return id==TypeSizeSlider?std::round(std::exp(t*std::log(2000.))*100)/100:id==TypeTrackingSlider?std::round((-100+1100*t)*100)/100:std::round(t*500000)/100;}
static int typeSliderPosition(int id,const TextStyle& s){double t=id==TypeSizeSlider?std::log(s.size)/std::log(2000.):id==TypeTrackingSlider?(s.tracking+100)/1100:s.leading/5000;return int(std::lround(std::clamp(t,0.,1.)*10000));}
struct TypeSliderDrag {HWND window=nullptr;int grab=0;TextStyle original;std::optional<TypeUndo> before;};
static TypeSliderDrag typeSliderDrag;
static void typeSliderFinish(bool cancel){if(!typeSliderDrag.window)return;auto saved=std::move(typeSliderDrag);typeSliderDrag={};
    if(cancel)typeStyleChange([&](TextStyle& s){s=saved.original;},false);else if(saved.before&&app.typeDraft)typePush(*saved.before);
    if(GetCapture()==saved.window)ReleaseCapture();
}
static void typeSliderApply(HWND w,int x){auto g=brushSliderGeometry(w);double t=std::clamp((x-typeSliderDrag.grab-g.left)/double(g.right-g.left),0.,1.);int position=int(std::lround(t*10000));int id=GetDlgCtrlID(w);double value=typeSliderValue(id,position);
    try{typeStyleChange([&](TextStyle& s){if(id==TypeSizeSlider)s.size=value;else if(id==TypeTrackingSlider)s.tracking=value;else s.leading=value;},false);}catch(const std::exception& e){app.notice=translatedError(e.what());title();}
    SendMessage(w,TBM_SETPOS,FALSE,typeSliderPosition(id,currentTextStyle()));InvalidateRect(w,nullptr,FALSE);UpdateWindow(w);
}
static bool typeSliderScroll(HWND w){int id=GetDlgCtrlID(w);if(!typeSliderID(id))return false;if(!app.updating){double n=typeSliderValue(id,int(SendMessage(w,TBM_GETPOS,0,0)));typeStyleChange([&](TextStyle& s){if(id==TypeSizeSlider)s.size=n;else if(id==TypeTrackingSlider)s.tracking=n;else s.leading=n;});}return true;}
static bool typeSliderMessage(HWND w,UINT m,WPARAM wp,LPARAM lp){if(!typeSliderID(GetDlgCtrlID(w)))return false;
    if(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK){if(typeBusy()||typeUI.composing)return true;if(!app.typeDraft&&app.active()&&liveText(*app.active()))command(EditText);typeSliderFinish(false);SetFocus(w);auto g=brushSliderGeometry(w);POINT p{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};bool hit=PtInRect(&g.thumb,p)!=FALSE;typeSliderDrag.window=w;typeSliderDrag.grab=hit?p.x-g.center:0;typeSliderDrag.original=currentTextStyle();if(app.typeDraft)typeSliderDrag.before=typeState();SetCapture(w);if(!hit)typeSliderApply(w,p.x);return true;}
    if(typeSliderDrag.window!=w)return false;if(m==WM_MOUSEMOVE){if(GetCapture()==w)typeSliderApply(w,GET_X_LPARAM(lp));return true;}
    if(m==WM_LBUTTONUP){typeSliderApply(w,GET_X_LPARAM(lp));typeSliderFinish(false);return true;}
    if(m==WM_KEYDOWN&&wp==VK_ESCAPE){typeSliderFinish(true);return true;}
    if(m==WM_CAPTURECHANGED||m==WM_CANCELMODE||m==WM_KILLFOCUS)typeSliderFinish(false);return false;
}
