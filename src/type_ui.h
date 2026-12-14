// TypeTool.swift / InlineTextEditor.swift / TypeControls.swift (MIT).
// A native RichEdit owns keyboard/IME input; DirectWrite owns the single layout
// used by raster output, pointer hit testing, selection and the visible caret.
#include <richedit.h>
#include <imm.h>
#pragma comment(lib,"imm32.lib")
struct TypeUndo {TextDraft draft;size_t anchor=0,caret=0;};
struct TypeUI {
    HWND input=nullptr;bool syncing=false,composing=false,selecting=false,creating=false,dragged=false,fontOpen=false,fontChosen=false;size_t anchor=0,caret=0;
    POINT start{},pointer{};int resize=-1;std::optional<TextDraft> resizeBefore,compositionBefore;std::optional<TextStyle> fontBefore;std::optional<TransformDrag> resizing;double resizeScaleX=1,resizeScaleY=1;COLORREF pickerColor=0;uint64_t pickerToken=0;
    std::vector<TypeUndo> past,future;std::shared_ptr<TextLayout> layout;std::optional<Layer> rendered;std::optional<TextDraft> renderedDraft;
    uint64_t inputTick=0,paintedTick=0;bool caretOn=true;int scrubID=0,scrubX=0;double scrubValue=0;std::optional<TypeUndo> scrubBefore;
} typeUI;
constexpr UINT_PTR TypeCaretTimer=121;
static bool finishTextEdit(bool cancel);
static void refreshTypeControls();
static void typeInputGeometry();
static void typeChanged(bool record=true);
static TextStyle currentTextStyle(){return app.typeDraft?app.typeDraft->style:app.active()&&liveText(*app.active())?app.active()->text->style:app.textDefaults;}
static bool typeBusy(){return app.handleEdit||app.pixelMoveBusy||app.pixelMove||app.brushBefore||app.shapeDraft||retouch||rangeEdit||app.levelsWindow||gradient||activeQuietTask;}
static TypeUndo typeState(){return {*app.typeDraft,typeUI.anchor,typeUI.caret};}
static void typePush(TypeUndo state){if(!typeUI.past.empty()&&typeUI.past.back().draft.style==state.draft.style&&samePlacement(typeUI.past.back().draft.placement,state.draft.placement))return;typeUI.past.push_back(std::move(state));if(typeUI.past.size()>100)typeUI.past.erase(typeUI.past.begin());typeUI.future.clear();}
static Placement typePlacement(){
    if(!app.typeDraft||!typeUI.layout)return {};auto p=app.typeDraft->placement;auto& d=*app.typeDraft;
    if(d.layerID.empty()&&!d.resized){p.width=typeUI.layout->width;p.height=typeUI.layout->height;}
    else if(!d.layerID.empty()&&(!d.resized||!d.style.box)){auto anchor=textPoint(p,0,0);p.width=double(typeUI.layout->width)*p.width/std::max(1,d.sourceWidth);p.height=double(typeUI.layout->height)*p.height/std::max(1,d.sourceHeight);auto moved=textPoint(p,0,0);p.x+=anchor.first-moved.first;p.y+=anchor.second-moved.second;}return p;
}
static D2D1_POINT_2F typeScreen(double x,double y){auto p=typePlacement();auto q=textPoint(p,x/std::max(1,typeUI.layout->width),y/std::max(1,typeUI.layout->height));double ox,oy;canvasOrigin(ox,oy);return D2D1::Point2F(float(ox+q.first*app.zoom),float(oy+q.second*app.zoom));}
static std::pair<double,double> typeLocal(POINT point){double x,y;documentPoint(point.x,point.y,x,y);auto p=typePlacement();Layer layer;static_cast<Placement&>(layer)=p;double sx,sy;localPoint(layer,x,y,sx,sy);return {sx*typeUI.layout->width/p.width,sy*typeUI.layout->height/p.height};}
static void typeSelection(size_t anchor,size_t caret,bool focus=true){
    if(!app.typeDraft)return;typeUI.anchor=std::min(anchor,app.typeDraft->style.content.size());typeUI.caret=std::min(caret,app.typeDraft->style.content.size());CHARRANGE range{LONG(std::min(typeUI.anchor,typeUI.caret)),LONG(std::max(typeUI.anchor,typeUI.caret))};
    typeUI.syncing=true;SendMessage(typeUI.input,EM_EXSETSEL,0,LPARAM(&range));typeUI.syncing=false;typeUI.caretOn=true;if(focus)SetFocus(typeUI.input);HideCaret(typeUI.input);typeInputGeometry();InvalidateRect(app.canvas,nullptr,FALSE);refreshTypeControls();
}
static void typeSetInput(){if(!typeUI.input||!app.typeDraft)return;typeUI.syncing=true;SETTEXTEX options{ST_DEFAULT,1200};SendMessage(typeUI.input,EM_SETTEXTEX,WPARAM(&options),LPARAM(app.typeDraft->style.content.c_str()));typeUI.syncing=false;typeSelection(typeUI.anchor,typeUI.caret,false);}
static std::wstring typeInputText(){GETTEXTLENGTHEX length{GTL_NUMCHARS,1200};auto n=SendMessage(typeUI.input,EM_GETTEXTLENGTHEX,WPARAM(&length),0);if(n<0||n>100000)throw std::runtime_error("Text exceeds the 100,000 character limit.");std::wstring s(size_t(n)+1,0);GETTEXTEX get{};get.cb=DWORD(s.size()*sizeof(wchar_t));get.codepage=1200;auto count=SendMessage(typeUI.input,EM_GETTEXTEX,WPARAM(&get),LPARAM(s.data()));s.resize(size_t(std::max<LRESULT>(0,count)));for(auto& c:s)if(c==L'\r')c=L'\n';return s;}
static void typeReadSelection(int direction=0){if(!app.typeDraft)return;CHARRANGE r{};SendMessage(typeUI.input,EM_EXGETSEL,0,LPARAM(&r));size_t a=size_t(std::max(0L,r.cpMin)),b=size_t(std::max(0L,r.cpMax));if(direction<0){typeUI.anchor=b;typeUI.caret=a;}else if(direction>0||typeUI.anchor<a||typeUI.anchor>b||typeUI.anchor==typeUI.caret){typeUI.anchor=a;typeUI.caret=b;}else typeUI.caret=typeUI.anchor==a?b:a;typeUI.caretOn=true;HideCaret(typeUI.input);typeInputGeometry();InvalidateRect(app.canvas,nullptr,FALSE);refreshTypeControls();}
static void typeQueue(bool rebuild=true){if(!app.typeDraft)return;if(rebuild)typeUI.layout=makeTextLayout(app.typeDraft->style);typeUI.inputTick=GetTickCount64();typeInputGeometry();requestRender(true);InvalidateRect(app.canvas,nullptr,FALSE);refreshTypeControls();}
static void typeChanged(bool record){
    if(typeUI.syncing||!app.typeDraft)return;auto content=typeInputText();if(content==app.typeDraft->style.content){typeReadSelection();return;}auto before=typeState();auto next=app.typeDraft->style;textChanged(next,content);
    // IMEs may temporarily contain an incomplete surrogate. Keep its native
    // composition alive, but never persist or send malformed UTF-16 to layout.
    if(!textStyleValid(next))return;auto layout=makeTextLayout(next);if(record&&!typeUI.composing)typePush(before);app.typeDraft->style=std::move(next);typeUI.layout=std::move(layout);typeReadSelection();typeQueue(false);
}
static void typeInputGeometry(){
    if(!app.typeDraft||!typeUI.layout||!typeUI.input)return;float x=0,y=0;auto caret=typeUI.layout->caret(std::min(typeUI.caret,app.typeDraft->style.content.size()),x,y);auto a=typeScreen(x,y+caret.height);POINT location{int(std::lround(a.x)),int(std::lround(a.y))};
    // The native window stays at the visual insertion point for TSF and IMM.
    // Its empty region leaves all glyphs and selections to the canvas renderer.
    SetWindowPos(typeUI.input,nullptr,location.x,location.y,2,std::max(2,int(std::ceil(caret.height*app.zoom))),SWP_NOZORDER|SWP_NOACTIVATE);
    if(auto context=ImmGetContext(typeUI.input)){COMPOSITIONFORM composition{};composition.dwStyle=CFS_POINT;composition.ptCurrentPos={0,0};ImmSetCompositionWindow(context,&composition);CANDIDATEFORM candidate{};candidate.dwStyle=CFS_CANDIDATEPOS;candidate.ptCurrentPos={0,2};ImmSetCandidateWindow(context,&candidate);ImmReleaseContext(typeUI.input,context);}
}
static void typeUndo(bool redo){if(!app.typeDraft||typeUI.composing)return;auto& from=redo?typeUI.future:typeUI.past;auto& to=redo?typeUI.past:typeUI.future;if(from.empty())return;to.push_back(typeState());auto state=std::move(from.back());from.pop_back();app.typeDraft=std::move(state.draft);typeUI.anchor=state.anchor;typeUI.caret=state.caret;typeSetInput();typeQueue();}
static void typeStyleChange(const std::function<void(TextStyle&)>& change,bool history=true){
    if(!app.typeDraft&&app.active()&&liveText(*app.active()))command(EditText);
    auto style=currentTextStyle();change(style);if(!textStyleValid(style))return;
    if(app.typeDraft){if(style==app.typeDraft->style)return;auto nextLayout=makeTextLayout(style);if(history)typePush(typeState());app.typeDraft->style=std::move(style);typeUI.layout=std::move(nextLayout);typeQueue(false);}
    else {app.textDefaults=std::move(style);refreshTypeControls();}
}
static LRESULT CALLBACK TypeInputProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    try{
        if(m==WM_PAINT){PAINTSTRUCT p;BeginPaint(w,&p);EndPaint(w,&p);return 0;}if(m==WM_ERASEBKGND)return 1;
        if(m==WM_IME_STARTCOMPOSITION){typeUI.composing=true;if(app.typeDraft)typeUI.compositionBefore=*app.typeDraft;typeInputGeometry();}
        if(m==WM_UNDO||m==EM_UNDO||m==EM_REDO){typeUndo(m==EM_REDO);return 0;}
        if(m==WM_PASTE){ // Never import RTF/HTML formatting from other programs.
            SendMessage(w,EM_PASTESPECIAL,CF_UNICODETEXT,0);return 0;
        }
        if((m==WM_KEYDOWN||m==WM_SYSKEYDOWN)&&!typeUI.composing){bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0,shift=(GetKeyState(VK_SHIFT)&0x8000)!=0,alt=(GetKeyState(VK_MENU)&0x8000)!=0;
            if(ctrl&&wp=='Z'){typeUndo(shift);return 0;}if(ctrl&&wp=='Y'){typeUndo(true);return 0;}if(ctrl&&wp=='A'){typeSelection(0,app.typeDraft->style.content.size());return 0;}
            if(wp==VK_ESCAPE){finishTextEdit(true);return 0;}if(ctrl&&wp==VK_RETURN){finishTextEdit(false);return 0;}
            if(alt&&wp>=VK_LEFT&&wp<=VK_DOWN){double step=shift?10:1;typeStyleChange([&](TextStyle& s){if(wp==VK_LEFT||wp==VK_RIGHT)s.tracking=std::clamp(s.tracking+(wp==VK_LEFT?-step:step),-100.,1000.);else s.leading=std::clamp(s.lineHeight()+(wp==VK_UP?-step:step),1.,5000.);});return 0;}
            if(!ctrl&&(wp==VK_UP||wp==VK_DOWN)&&app.typeDraft&&typeUI.layout){float x=0,y=0;auto c=typeUI.layout->caret(typeUI.caret,x,y);auto at=typeUI.layout->hit(x,y+c.height*.5+(wp==VK_UP?-1:1)*app.typeDraft->style.lineHeight());typeSelection(shift?typeUI.anchor:at,at);return 0;}
        }
        auto result=DefSubclassProc(w,m,wp,lp);
        if(m==WM_IME_ENDCOMPOSITION){typeUI.composing=false;typeChanged(false);if(typeUI.compositionBefore&&app.typeDraft&&typeUI.compositionBefore->style!=app.typeDraft->style)typePush({*typeUI.compositionBefore,typeUI.anchor,typeUI.caret});typeUI.compositionBefore.reset();}
        if(m==WM_CHAR||m==WM_KEYDOWN||m==WM_IME_COMPOSITION||m==EM_REPLACESEL||m==WM_CUT||m==EM_PASTESPECIAL){typeChanged();typeReadSelection(m==WM_KEYDOWN?(wp==VK_LEFT||wp==VK_HOME?-1:wp==VK_RIGHT||wp==VK_END?1:0):0);}
        if(m==WM_SETFOCUS)HideCaret(w);return result;
    }catch(const std::exception& e){app.notice=translatedError(e.what());title();return 0;}
}
static void createTypeInput(){
    if(typeUI.input)return;static HMODULE rich=LoadLibraryEx(L"Msftedit.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);if(!rich)throw std::runtime_error("Windows text input is unavailable.");
    typeUI.input=CreateWindowEx(0,MSFTEDIT_CLASS,L"",WS_CHILD|WS_VISIBLE|ES_MULTILINE|ES_WANTRETURN|ES_NOHIDESEL|ES_AUTOVSCROLL,0,0,2,2,app.canvas,HMENU(INT_PTR(TypeInput)),app.instance,nullptr);if(!typeUI.input)throw std::runtime_error("Windows text input is unavailable.");SetWindowRgn(typeUI.input,CreateRectRgn(0,0,0,0),FALSE);SendMessage(typeUI.input,EM_SETTEXTMODE,TM_PLAINTEXT,0);SendMessage(typeUI.input,EM_EXLIMITTEXT,0,100000);SendMessage(typeUI.input,EM_SETEVENTMASK,0,ENM_CHANGE|ENM_SELCHANGE);SetWindowSubclass(typeUI.input,TypeInputProc,84,0);
}
static void beginTextEdit(POINT point,int index=-1,std::optional<std::pair<double,double>> box={}){
    if(typeBusy()||app.typeDraft)return;TextDraft draft;draft.documentID=app.doc.id;double x,y;documentPoint(point.x,point.y,x,y);draft.style=app.textDefaults;draft.style.content.clear();draft.style.colors.clear();draft.style.fonts.clear();draft.style.box=box;draft.style.color={GetRValue(app.color)/255.,GetGValue(app.color)/255.,GetBValue(app.color)/255.};
    if(index>=0){auto& l=app.doc.layers.at(size_t(index));if(!liveText(l))return;draft.layerID=l.id;draft.style=l.text->style;draft.placement=l;draft.sourceWidth=l.image->width;draft.sourceHeight=l.image->height;app.doc.active=index;app.selection.ids={l.id};app.selection.primary=app.selection.anchor=l.id;}
    auto layout=makeTextLayout(draft.style);if(index<0){draft.placement.x=box?x:x-12;draft.placement.y=box?y:y-(12+draft.style.lineHeight()-layout->descent);draft.placement.width=layout->width;draft.placement.height=layout->height;}
    app.typeDraft=std::move(draft);typeUI.layout=std::move(layout);typeUI.past.clear();typeUI.future.clear();typeUI.rendered.reset();typeUI.renderedDraft.reset();typeUI.anchor=typeUI.caret=app.typeDraft->style.content.size();app.maskTarget.clear();app.viewsMaskAlone=false;app.tool=TypeTool;app.lastBrushEndpoint.reset();createTypeInput();typeSetInput();SetTimer(app.canvas,TypeCaretTimer,std::max(100u,GetCaretBlinkTime()),nullptr);app.notice=L"Type: Ctrl+Enter finishes; Esc cancels. Drag a box for paragraph text.";sync();typeQueue();SetFocus(typeUI.input);HideCaret(typeUI.input);title();
}
static bool finishTextEdit(bool cancel){
    if(!app.typeDraft)return true;if(typeUI.pickerToken)closeFloatingColorPicker(false);if(typeUI.composing){if(auto context=ImmGetContext(typeUI.input)){ImmNotifyIME(context,NI_COMPOSITIONSTR,cancel?CPS_CANCEL:CPS_COMPLETE,0);ImmReleaseContext(typeUI.input,context);}if(typeUI.composing&&!cancel)return false;}
    auto draft=*app.typeDraft;bool empty=draft.layerID.empty()&&std::all_of(draft.style.content.begin(),draft.style.content.end(),[](wchar_t c){return iswspace(c)!=0;});std::optional<Document> next;
    if(!cancel&&!empty){int i=layerIndex(app.doc,draft.layerID);bool unchanged=i>=0&&liveText(app.doc.layers[i])&&app.doc.layers[i].text->style==draft.style&&samePlacement(app.doc.layers[i],draft.placement);if(!unchanged){std::shared_ptr<Image> image;
        if(typeUI.rendered&&typeUI.renderedDraft&&typeUI.renderedDraft->style==draft.style)image=typeUI.rendered->image;
        else {auto layout=typeUI.layout;auto output=runQuietTask<std::shared_ptr<Image>>([draft,layout](const std::atomic<bool>* stop){return renderText(draft.style,layout,stop);});if(!output)return false;image=*output;}
        next=applyTextDraft(app.doc,draft,image);
    }}
    app.typeDraft.reset();typeUI.layout.reset();typeUI.rendered.reset();typeUI.renderedDraft.reset();typeUI.selecting=typeUI.creating=typeUI.composing=false;typeUI.resize=-1;typeUI.resizeBefore.reset();typeUI.resizing.reset();typeUI.fontBefore.reset();typeUI.fontOpen=false;KillTimer(app.canvas,TypeCaretTimer);if(GetCapture()==app.canvas)ReleaseCapture();auto input=typeUI.input;typeUI.input=nullptr;if(input)DestroyWindow(input);typeUI.past.clear();typeUI.future.clear();
    if(!cancel&&!empty){app.textDefaults=draft.style;app.textDefaults.colors.clear();app.textDefaults.fonts.clear();}if(next)commit(std::move(*next));else {sync();requestRender();}app.notice=L"Type: Ctrl+Enter finishes; Esc cancels. Drag a box for paragraph text.";SetFocus(app.canvas);title();return true;
}
static std::array<int,17> typeControls(){return {TypeSizeSlider,TypeTrackingSlider,TypeLeadingSlider,TypeFont,TypeSize,TypeSizeLabel,TypeColor,TypeLeft,TypeCenter,TypeRight,TypeTracking,TypeTrackingLabel,TypeLeading,TypeLeadingLabel,TypeDone,TypeCancel,EditText};}
#include "type_sliders_ui.h"
static void refreshTypeControls(){
    bool shown=app.tool==TypeTool;for(int id:typeControls()){auto w=ctl(id);if(!w)continue;bool visible=shown&&(id==EditText?!app.typeDraft:id==TypeDone||id==TypeCancel?bool(app.typeDraft):true);if(bool(GetWindowLongPtr(w,GWL_STYLE)&WS_VISIBLE)!=visible)ShowWindow(w,visible?SW_SHOW:SW_HIDE);}if(!shown||!ctl(TypeSize))return;
    bool old=app.updating;app.updating=true;auto s=currentTextStyle();auto setIf=[&](int id,const std::wstring& value){if(GetFocus()!=ctl(id)&&text(ctl(id))!=value)set(id,value);};setIf(TypeSize,number(s.size));setIf(TypeTracking,number(s.tracking));setIf(TypeLeading,s.leading?number(s.leading):L"");
    for(int id:{TypeSizeSlider,TypeTrackingSlider,TypeLeadingSlider}){auto slider=ctl(id);int pos=typeSliderPosition(id,s);if(slider&&SendMessage(slider,TBM_GETPOS,0,0)!=pos)SendMessage(slider,TBM_SETPOS,TRUE,pos);}
    if(!typeUI.fontOpen){std::wstring font=s.font;if(app.typeDraft)font=typeUI.anchor==typeUI.caret?textFontAt(s,typeUI.caret?typeUI.caret-1:0):textUniformFont(s,std::min(typeUI.anchor,typeUI.caret),std::max(typeUI.anchor,typeUI.caret)).value_or(L"");if(font.empty()){font=tr(L"(Multiple)");if(SendMessage(ctl(TypeFont),CB_GETITEMDATA,0,0)!=-2){SendMessage(ctl(TypeFont),CB_INSERTSTRING,0,LPARAM(font.c_str()));SendMessage(ctl(TypeFont),CB_SETITEMDATA,0,-2);}}else if(SendMessage(ctl(TypeFont),CB_GETITEMDATA,0,0)==-2)SendMessage(ctl(TypeFont),CB_DELETESTRING,0,0);int i=int(SendMessage(ctl(TypeFont),CB_FINDSTRINGEXACT,WPARAM(-1),LPARAM(font.c_str())));if(i<0&&!font.empty())i=int(SendMessage(ctl(TypeFont),CB_ADDSTRING,0,LPARAM(font.c_str())));if(SendMessage(ctl(TypeFont),CB_GETCURSEL,0,0)!=i)SendMessage(ctl(TypeFont),CB_SETCURSEL,i,0);}
    for(int id:{TypeColor,TypeLeft,TypeCenter,TypeRight})InvalidateRect(ctl(id),nullptr,FALSE);EnableWindow(ctl(EditText),app.active()&&liveText(*app.active()));EnableMenuItem(editorMenu(),EditText,MF_BYCOMMAND|(app.active()&&liveText(*app.active())?MF_ENABLED:MF_GRAYED));app.updating=old;
}
static void layoutTypeControls(){if(app.tool!=TypeTool)return;RECT client{};GetClientRect(app.window,&client);int width=int(client.right/app.dpi);place(TypeFont,94,43,180,280);place(TypeColor,94,71,30,18);place(TypeLeft,138,71,26,18);place(TypeCenter,168,71,26,18);place(TypeRight,198,71,26,18);
    int area=width-284-16-148-12;const int fields[]={TypeSize,TypeTracking,TypeLeading},labels[]={TypeSizeLabel,TypeTrackingLabel,TypeLeadingLabel},sliders[]={TypeSizeSlider,TypeTrackingSlider,TypeLeadingSlider};
    for(int i=0;i<3;++i){int x=284+area*i/3,end=284+area*(i+1)/3-8;place(labels[i],x,47,end-x-56,20);place(fields[i],end-52,45,52,23);place(sliders[i],x,70,end-x,17);}place(TypeDone,width-164,50,70,28);place(TypeCancel,width-86,50,70,28);place(EditText,width-164,50,148,28);
}
static void typeFontPreview(int index){if(index<0||!app.typeDraft||!typeUI.fontBefore||SendMessage(ctl(TypeFont),CB_GETITEMDATA,index,0)==-2)return;int n=int(SendMessage(ctl(TypeFont),CB_GETLBTEXTLEN,index,0));if(n<0||n>200)return;std::wstring name(size_t(n)+1,0);SendMessage(ctl(TypeFont),CB_GETLBTEXT,index,LPARAM(name.data()));name.resize(n);auto base=*typeUI.fontBefore;size_t a=std::min(typeUI.anchor,typeUI.caret),b=std::max(typeUI.anchor,typeUI.caret);textSetFont(base,name,a,b);typeStyleChange([&](TextStyle& s){s=base;},false);}
static LRESULT CALLBACK TypeFontListProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){try{if(m==WM_MOUSEMOVE&&typeUI.fontOpen){auto hit=DWORD(SendMessage(w,LB_ITEMFROMPOINT,0,lp));if(!HIWORD(hit))typeFontPreview(LOWORD(hit));}}catch(const std::exception& e){app.notice=translatedError(e.what());title();}return DefSubclassProc(w,m,wp,lp);}
static bool typeControl(int id,int notification){
    if(id==TypeInput){if(notification==EN_CHANGE)typeChanged();return true;}
    if(id==TypeFont){if(notification==CBN_DROPDOWN){typeUI.fontOpen=true;typeUI.fontChosen=false;typeUI.fontBefore=app.typeDraft?std::optional<TextStyle>(app.typeDraft->style):std::nullopt;COMBOBOXINFO info{sizeof(info)};if(GetComboBoxInfo(ctl(TypeFont),&info))SetWindowSubclass(info.hwndList,TypeFontListProc,84,0);}
        if(notification==CBN_SELCHANGE)typeFontPreview(int(SendMessage(ctl(TypeFont),CB_GETCURSEL,0,0)));
        if(notification==CBN_SELENDOK){int i=int(SendMessage(ctl(TypeFont),CB_GETCURSEL,0,0));if(i>=0&&SendMessage(ctl(TypeFont),CB_GETITEMDATA,i,0)==-2)return true;if(app.typeDraft&&typeUI.fontBefore){typeFontPreview(i);auto before=typeState();before.draft.style=*typeUI.fontBefore;typePush(std::move(before));}else {auto name=text(ctl(TypeFont));typeStyleChange([&](TextStyle& s){textSetFont(s,name,0,0);});}typeUI.fontChosen=true;}
        if(notification==CBN_CLOSEUP){if(!typeUI.fontChosen&&typeUI.fontBefore&&app.typeDraft)typeStyleChange([&](TextStyle& s){s=*typeUI.fontBefore;},false);typeUI.fontBefore.reset();typeUI.fontOpen=false;refreshTypeControls();if(typeUI.input)SetFocus(typeUI.input);}return true;}
    if(id!=TypeSize&&id!=TypeTracking&&id!=TypeLeading)return false;
    if(notification==EN_CHANGE||notification==EN_KILLFOCUS){try{auto input=text(ctl(id));double n=id==TypeLeading&&input.empty()?0:value(id);typeStyleChange([&](TextStyle& s){if(id==TypeSize)s.size=n;else if(id==TypeTracking)s.tracking=n;else s.leading=n;});}catch(...){if(notification==EN_KILLFOCUS)refreshTypeControls();}}return true;
}
static void typeColorPicker(){
    if(!app.typeDraft&&app.active()&&liveText(*app.active()))command(EditText);closeFloatingColorPicker(false);auto before=currentTextStyle();size_t a=std::min(typeUI.anchor,typeUI.caret),b=std::max(typeUI.anchor,typeUI.caret);auto color=app.typeDraft?textColorAt(before,a):before.color;
    typeUI.pickerColor=RGB(int(std::lround(color[0]*255)),int(std::lround(color[1]*255)),int(std::lround(color[2]*255)));openFloatingColorPicker(false);auto picker=floatingColor;typeUI.pickerToken=picker->token;picker->output=&typeUI.pickerColor;picker->original=picker->working=typeUI.pickerColor;picker->hsb.setRGB(picker->working);SetWindowText(picker->window,tr(L"Text color"));
    picker->previewColor=[before,a,b](COLORREF c){typeStyleChange([&](TextStyle& s){s=before;textSetColor(s,{GetRValue(c)/255.,GetGValue(c)/255.,GetBValue(c)/255.},a,b);},false);};
    picker->finished=[before](bool keep){typeUI.pickerToken=0;if(keep&&app.typeDraft){auto state=typeState();state.draft.style=before;typePush(std::move(state));}else if(!keep)typeStyleChange([&](TextStyle& s){s=before;},false);if(typeUI.input)SetFocus(typeUI.input);};refreshColorPicker(*picker);
}
static bool typeCommand(int id){
    if((id==Fill||id==FillBackground)&&!app.doc.pixelSelection&&!maskSelected()&&!multipleLayers()&&app.active()&&liveText(*app.active())){
        bool visible=false;for(const auto& e:layerEntries(app.doc))if(e.index==app.doc.active)visible=e.visible;if(!visible||app.pixelMoveBusy||app.pixelMove||app.handleEdit)return true;
        if(!finishTextEdit())return true;auto original=*app.active();auto style=original.text->style;COLORREF color=id==Fill?app.color:app.backgroundColor;textSetColor(style,{GetRValue(color)/255.,GetGValue(color)/255.,GetBValue(color)/255.},0,0);if(style==original.text->style)return true;
        auto rendered=runQuietTask<std::shared_ptr<Image>>([style](const std::atomic<bool>* cancel){return renderText(style,makeTextLayout(style),cancel);});if(!rendered)return true;auto next=app.doc;auto& layer=next.layers[next.active];layer.image=*rendered;layer.text=std::make_shared<TextLayer>(TextLayer{style,layer.image});commit(std::move(next),app.selection);return true;
    }
    if(id==TypeDone){finishTextEdit(false);return true;}if(id==TypeCancel){finishTextEdit(true);return true;}if(id==EditText){if(app.active()&&liveText(*app.active())&&!app.typeDraft)beginTextEdit({},app.doc.active);return true;}
    if(id==TypeColor){typeColorPicker();return true;}if(id==TypeLeft||id==TypeCenter||id==TypeRight){typeStyleChange([&](TextStyle& s){s.alignment=id==TypeLeft?TextAlign::Left:id==TypeCenter?TextAlign::Center:TextAlign::Right;});if(typeUI.input)SetFocus(typeUI.input);return true;}
    if(!app.typeDraft)return false;
    if(id==Undo||id==Redo){typeUndo(id==Redo);return true;}
    if(id==CopyClipboard||id==CutClipboard||id==PasteClipboard){SendMessage(typeUI.input,id==CopyClipboard?WM_COPY:id==CutClipboard?WM_CUT:WM_PASTE,0,0);return true;}
    if(id==TypeTool||id==Fit||id==Actual||id==ZoomIn||id==ZoomOut||id==Color||id==BackgroundColor)return false;
    if(typeUI.pickerToken)closeFloatingColorPicker(false);return !finishTextEdit(false);
}
static bool typeControlMessage(HWND w,UINT m,WPARAM wp,LPARAM lp){
    if(app.tool!=TypeTool)return false;if(typeSliderMessage(w,m,wp,lp))return true;int id=GetDlgCtrlID(w),field=id==TypeSizeLabel?TypeSize:id==TypeTrackingLabel?TypeTracking:id==TypeLeadingLabel?TypeLeading:0;
    if((id==TypeSize||id==TypeTracking||id==TypeLeading)&&m==WM_KEYDOWN&&(wp==VK_UP||wp==VK_DOWN||wp==VK_RETURN)){if(wp!=VK_RETURN){double step=(GetKeyState(VK_SHIFT)&0x8000)?10:1;auto s=currentTextStyle();double n=(id==TypeSize?s.size:id==TypeTracking?s.tracking:s.lineHeight())+(wp==VK_UP?step:-step);bool old=app.updating;app.updating=true;set(id,number(n));app.updating=old;}typeControl(id,EN_CHANGE);if(wp==VK_RETURN)SetFocus(typeUI.input?typeUI.input:app.canvas);return true;}
    if(!field)return false;if(m==WM_SETCURSOR){SetCursor(LoadCursor(nullptr,IDC_SIZEWE));return true;}
    if(m==WM_LBUTTONDOWN){if(!app.typeDraft&&app.active()&&liveText(*app.active()))command(EditText);auto s=currentTextStyle();typeUI.scrubID=field;typeUI.scrubX=GET_X_LPARAM(lp);typeUI.scrubValue=field==TypeSize?s.size:field==TypeTracking?s.tracking:s.lineHeight();if(app.typeDraft)typeUI.scrubBefore=typeState();SetCapture(w);return true;}
    if(typeUI.scrubID==field){if(m==WM_MOUSEMOVE){double n=typeUI.scrubValue+(GET_X_LPARAM(lp)-typeUI.scrubX)/app.dpi;typeStyleChange([&](TextStyle& s){if(field==TypeSize)s.size=std::clamp(n,1.,2000.);else if(field==TypeTracking)s.tracking=std::clamp(n,-100.,1000.);else s.leading=std::clamp(n,0.,5000.);},false);return true;}
        if(m==WM_LBUTTONUP||m==WM_CAPTURECHANGED||m==WM_CANCELMODE){if(typeUI.scrubBefore&&app.typeDraft)typePush(*typeUI.scrubBefore);typeUI.scrubBefore.reset();typeUI.scrubID=0;if(GetCapture()==w)ReleaseCapture();return true;}}
    return false;
}
static void createTypeControls(){
    child(L"BUTTON",L"Type tool",TypeTool,WS_TABSTOP);child(WC_COMBOBOX,L"",TypeFont,CBS_DROPDOWNLIST|CBS_OWNERDRAWFIXED|CBS_HASSTRINGS|WS_VSCROLL|WS_TABSTOP);
    child(L"EDIT",L"72",TypeSize,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);child(L"STATIC",L"Font size (px)",TypeSizeLabel,SS_NOTIFY);child(L"BUTTON",L"Text color",TypeColor,WS_TABSTOP);
    child(L"BUTTON",L"Align left",TypeLeft,WS_TABSTOP);child(L"BUTTON",L"Align center",TypeCenter,WS_TABSTOP);child(L"BUTTON",L"Align right",TypeRight,WS_TABSTOP);
    child(L"STATIC",L"Tracking",TypeTrackingLabel,SS_NOTIFY);child(L"EDIT",L"0",TypeTracking,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);child(L"STATIC",L"Leading",TypeLeadingLabel,SS_NOTIFY);child(L"EDIT",L"",TypeLeading,WS_BORDER|ES_AUTOHSCROLL|WS_TABSTOP);SendMessage(ctl(TypeLeading),EM_SETCUEBANNER,TRUE,LPARAM(tr(L"Auto")));
    child(L"BUTTON",L"Done",TypeDone,WS_TABSTOP);child(L"BUTTON",L"Cancel",TypeCancel,WS_TABSTOP);child(L"BUTTON",L"Edit Text",EditText,WS_TABSTOP);for(int id:{TypeSize,TypeTracking,TypeLeading})SendMessage(ctl(id),EM_SETLIMITTEXT,12,0);
    for(int id:{TypeSizeSlider,TypeTrackingSlider,TypeLeadingSlider}){child(TRACKBAR_CLASS,L"",id,TBS_NOTICKS|TBS_FIXEDLENGTH|WS_TABSTOP);SendMessage(ctl(id),TBM_SETRANGE,TRUE,MAKELONG(0,10000));SendMessage(ctl(id),TBM_SETLINESIZE,0,20);SendMessage(ctl(id),TBM_SETPAGESIZE,0,200);}
    // Populate once; choosing/typing never enumerates system fonts again.
    for(const auto& face:textFaces())SendMessage(ctl(TypeFont),CB_ADDSTRING,0,LPARAM(face.name.c_str()));
}

static TransformGeometry typeGeometry(){double x,y;canvasOrigin(x,y);auto g=TransformGeometry(typePlacement(),app.zoom,x,y,app.dpi);g.showsRotation=false;return g;}
static int typeHandle(POINT p){if(!app.typeDraft||!typeUI.layout)return -1;auto g=typeGeometry();for(int i=0;i<8;++i)if(std::hypot(g.handles[i].x-p.x,g.handles[i].y-p.y)<=7*app.dpi)return i;return -1;}
static bool typeCursor(POINT point){if(app.tool!=TypeTool)return false;int h=typeUI.resize>=0?typeUI.resize:typeHandle(point);if(h>=0){constexpr double offsets[]={45,90,135,0,45,90,135,0};int d=(int(std::round((typePlacement().rotation+offsets[h])/45))%4+4)%4;const wchar_t* names[]={IDC_SIZEWE,IDC_SIZENWSE,IDC_SIZENS,IDC_SIZENESW};SetCursor(LoadCursor(nullptr,names[d]));}else SetCursor(LoadCursor(nullptr,IDC_IBEAM));return true;}
static bool typeMouseDown(POINT p,bool doubleClick=false){
    if(app.tool!=TypeTool||typeBusy())return false;
    if(app.typeDraft&&typeUI.composing){if(auto context=ImmGetContext(typeUI.input)){ImmNotifyIME(context,NI_COMPOSITIONSTR,CPS_COMPLETE,0);ImmReleaseContext(typeUI.input,context);}if(typeUI.composing)return true;}
    if(app.typeDraft){int handle=typeHandle(p);if(handle>=0){typeUI.resizeBefore=*app.typeDraft;typeUI.resize=handle;typeUI.start=p;typeUI.resizing=TransformDrag{typePlacement(),{},TransformMode::Resize,handle};typeUI.resizeScaleX=typeUI.layout->width;typeUI.resizeScaleY=typeUI.layout->height;SetCapture(app.canvas);return true;}
        auto q=typeLocal(p);if(q.first>=0&&q.second>=0&&q.first<=typeUI.layout->width&&q.second<=typeUI.layout->height){auto at=typeUI.layout->hit(q.first,q.second);if(doubleClick){auto a=SendMessage(typeUI.input,EM_FINDWORDBREAK,WB_LEFT,LPARAM(at));auto b=SendMessage(typeUI.input,EM_FINDWORDBREAK,WB_RIGHT,LPARAM(at));typeSelection(size_t(std::max<LRESULT>(0,a)),size_t(std::max<LRESULT>(a,b)));return true;}typeSelection((GetKeyState(VK_SHIFT)&0x8000)?typeUI.anchor:at,at);typeUI.selecting=true;SetCapture(app.canvas);return true;}
        if(!finishTextEdit())return true;
    }
    double x,y;documentPoint(p.x,p.y,x,y);auto entries=layerEntries(app.doc,true);for(auto it=entries.begin();it!=entries.end();++it){const auto& l=app.doc.layers[it->index];if(!it->visible||!liveText(l))continue;double sx,sy;localPoint(l,x,y,sx,sy);if(sx>=0&&sy>=0&&sx<l.image->width&&sy<l.image->height){beginTextEdit(p,it->index);if(app.typeDraft){auto q=typeLocal(p);auto at=typeUI.layout->hit(q.first,q.second);typeSelection(at,at);typeUI.selecting=true;SetCapture(app.canvas);}return true;}}
    typeUI.creating=true;typeUI.start=typeUI.pointer=p;SetCapture(app.canvas);InvalidateRect(app.canvas,nullptr,FALSE);return true;
}
static bool typeMouseMove(POINT p){
    if(app.tool!=TypeTool)return false;typeUI.pointer=p;
    if(typeUI.creating){typeCursor(p);InvalidateRect(app.canvas,nullptr,FALSE);return true;}
    if(typeUI.resize>=0&&app.typeDraft&&typeUI.resizeBefore&&typeUI.resizing){
        auto before=*typeUI.resizeBefore;auto old=typeUI.resizing->original;double x,y,sx,sy;documentPoint(p.x,p.y,x,y);documentPoint(typeUI.start.x,typeUI.start.y,sx,sy);double a=old.rotation*3.141592653589793/180,dx=(x-sx)*std::cos(a)+(y-sy)*std::sin(a),dy=-(x-sx)*std::sin(a)+(y-sy)*std::cos(a);auto unit=TransformHandles[typeUI.resize];double left=0,top=0,right=old.width,bottom=old.height,minW=16*old.width/typeUI.resizeScaleX,minH=16*old.height/typeUI.resizeScaleY;
        if(unit.x==0)left=std::min(dx,right-minW);if(unit.x==1)right=std::max(minW,right+dx);if(unit.y==0)top=std::min(dy,bottom-minH);if(unit.y==1)bottom=std::max(minH,bottom+dy);before.style.box={{std::round((right-left)*typeUI.resizeScaleX/old.width),std::round((bottom-top)*typeUI.resizeScaleY/old.height)}};if(!textStyleValid(before.style))return true;
        auto placement=old;placement.width=before.style.box->first*old.width/typeUI.resizeScaleX;placement.height=before.style.box->second*old.height/typeUI.resizeScaleY;auto anchor=transformPoint(old,{left/old.width,top/old.height}),current=transformPoint(placement,{0,0});placement.x+=anchor.x-current.x;placement.y+=anchor.y-current.y;if(!validHandlePlacement(placement))return true;before.placement=placement;before.resized=true;app.typeDraft=std::move(before);typeQueue();typeCursor(p);return true;
    }
    if(typeUI.selecting&&app.typeDraft){typeCursor(p);auto q=typeLocal(p);typeSelection(typeUI.anchor,typeUI.layout->hit(q.first,q.second),false);return true;}return false;
}
static bool typeMouseUp(POINT p){
    if(typeUI.creating){auto start=typeUI.start;typeUI.creating=false;if(GetCapture()==app.canvas)ReleaseCapture();double x,y,sx,sy;documentPoint(p.x,p.y,x,y);documentPoint(start.x,start.y,sx,sy);double w=std::abs(x-sx),h=std::abs(y-sy);if(w<4&&h<4)beginTextEdit(start);else {POINT origin{std::min(p.x,start.x),std::min(p.y,start.y)};beginTextEdit(origin,-1,std::pair<double,double>{std::max(16.,w),std::max(16.,h)});}return true;}
    if(typeUI.resize>=0){typeMouseMove(p);if(app.typeDraft&&typeUI.resizeBefore)typePush({*typeUI.resizeBefore,typeUI.anchor,typeUI.caret});typeUI.resize=-1;typeUI.resizeBefore.reset();typeUI.resizing.reset();if(GetCapture()==app.canvas)ReleaseCapture();if(typeUI.input)SetFocus(typeUI.input);return true;}
    if(typeUI.selecting){typeMouseMove(p);typeUI.selecting=false;if(GetCapture()==app.canvas)ReleaseCapture();if(typeUI.input)SetFocus(typeUI.input);return true;}return false;
}
static void typeCaptureLost(){if(typeUI.resize>=0&&app.typeDraft&&typeUI.resizeBefore){app.typeDraft=*typeUI.resizeBefore;typeQueue();}typeUI.resize=-1;typeUI.resizeBefore.reset();typeUI.resizing.reset();typeUI.selecting=typeUI.creating=false;InvalidateRect(app.canvas,nullptr,FALSE);}
static bool typeKey(MSG& msg){if(app.tool==TypeTool&&typeControlMessage(msg.hwnd,msg.message,msg.wParam,msg.lParam))return true;if(!app.typeDraft)return false;if(msg.message!=WM_KEYDOWN&&msg.message!=WM_SYSKEYDOWN)return false;if(msg.wParam==VK_ESCAPE){finishTextEdit(true);return true;}if(msg.wParam==VK_RETURN&&(GetKeyState(VK_CONTROL)&0x8000)){finishTextEdit();return true;}return false;}
static void drawTypeOverlay(ID2D1RenderTarget* target,ID2D1SolidColorBrush* brush){
    if(typeUI.creating){brush->SetColor(D2D1::ColorF(.3f,.65f,1));target->DrawRectangle(D2D1::RectF(float(std::min(typeUI.start.x,typeUI.pointer.x)),float(std::min(typeUI.start.y,typeUI.pointer.y)),float(std::max(typeUI.start.x,typeUI.pointer.x)),float(std::max(typeUI.start.y,typeUI.pointer.y))),brush,float(app.dpi));}
    if(!app.typeDraft||!typeUI.layout)return;auto g=typeGeometry();brush->SetColor(D2D1::ColorF(.3f,.65f,1));for(int i=0;i<8;i+=2){auto a=g.handles[i],b=g.handles[(i+2)%8];target->DrawLine(D2D1::Point2F(float(a.x),float(a.y)),D2D1::Point2F(float(b.x),float(b.y)),brush,float(app.dpi));}for(auto p:g.handles){auto r=D2D1::RectF(float(p.x-3*app.dpi),float(p.y-3*app.dpi),float(p.x+3*app.dpi),float(p.y+3*app.dpi));target->FillRectangle(r,brush);}
    auto p0=typeScreen(0,0),px=typeScreen(1,0),py=typeScreen(0,1);D2D1_MATRIX_3X2_F previous;target->GetTransform(&previous);target->SetTransform(D2D1::Matrix3x2F(px.x-p0.x,px.y-p0.y,py.x-p0.x,py.y-p0.y,p0.x,p0.y));target->PushAxisAlignedClip(D2D1::RectF(0,0,float(typeUI.layout->width),float(typeUI.layout->height)),D2D1_ANTIALIAS_MODE_ALIASED);
    size_t a=std::min(typeUI.anchor,typeUI.caret),b=std::max(typeUI.anchor,typeUI.caret);if(a!=b){brush->SetColor(D2D1::ColorF(.25f,.6f,1,.35f));for(auto r:typeUI.layout->selection(a,b-a))target->FillRectangle(D2D1::RectF(r.left,r.top,r.left+r.width,r.top+r.height),brush);}
    else if(typeUI.caretOn){float x,y;auto r=typeUI.layout->caret(a,x,y);float width=float(app.dpi/std::max(.01,std::hypot(double(px.x-p0.x),double(px.y-p0.y))));brush->SetColor(D2D1::ColorF(0.f,0.f,0.f));target->DrawLine(D2D1::Point2F(x,y),D2D1::Point2F(x,y+r.height),brush,width*3);brush->SetColor(D2D1::ColorF(1.f,1.f,1.f));target->DrawLine(D2D1::Point2F(x,y),D2D1::Point2F(x,y+r.height),brush,width);}
    if(typeUI.composing&&typeUI.compositionBefore){auto& prior=typeUI.compositionBefore->style.content;auto& current=app.typeDraft->style.content;size_t start=0,oldEnd=prior.size(),end=current.size();while(start<oldEnd&&start<end&&prior[start]==current[start])++start;while(oldEnd>start&&end>start&&prior[oldEnd-1]==current[end-1]){--oldEnd;--end;}brush->SetColor(D2D1::ColorF(.2f,.55f,1));for(auto rect:typeUI.layout->selection(start,end-start))target->DrawLine(D2D1::Point2F(rect.left,rect.top+rect.height-1),D2D1::Point2F(rect.left+rect.width,rect.top+rect.height-1),brush);}
    target->PopAxisAlignedClip();target->SetTransform(previous);DWRITE_TEXT_METRICS metrics{};typeUI.layout->layout->GetMetrics(&metrics);if(metrics.height>typeUI.layout->height-24){auto p=g.handles[4];brush->SetColor(D2D1::ColorF(0.f,0.f,0.f));target->DrawLine(D2D1::Point2F(float(p.x-3*app.dpi),float(p.y)),D2D1::Point2F(float(p.x+3*app.dpi),float(p.y)),brush);target->DrawLine(D2D1::Point2F(float(p.x),float(p.y-3*app.dpi)),D2D1::Point2F(float(p.x),float(p.y+3*app.dpi)),brush);}if(typeUI.renderedDraft&&typeUI.renderedDraft->style==app.typeDraft->style)typeUI.paintedTick=GetTickCount64();
}
static HFONT typeMenuFont(const std::wstring& name,HDC dc){
    struct Cache{std::map<std::pair<std::wstring,int>,HFONT> fonts;~Cache(){for(auto& p:fonts)if(p.second)DeleteObject(p.second);}};static Cache cache;auto key=std::make_pair(name,app.u(12));auto found=cache.fonts.find(key);if(found!=cache.fonts.end())return found->second?found->second:app.font;auto& faces=textFaces();auto face=std::lower_bound(faces.begin(),faces.end(),name,[](const TextFace& f,const std::wstring& n){return f.name<n;});HFONT font=nullptr;
    if(face!=faces.end()&&face->name==name&&!face->symbol){LOGFONT lf{};lf.lfHeight=-app.u(12);lf.lfWeight=face->weight;lf.lfItalic=face->style!=DWRITE_FONT_STYLE_NORMAL;lf.lfCharSet=DEFAULT_CHARSET;lf.lfQuality=CLEARTYPE_QUALITY;wcsncpy_s(lf.lfFaceName,face->family.c_str(),_TRUNCATE);font=CreateFontIndirect(&lf);if(font){auto old=SelectObject(dc,font);std::vector<WORD> glyphs(name.size());auto result=GetGlyphIndicesW(dc,name.c_str(),int(name.size()),glyphs.data(),GGI_MARK_NONEXISTING_GLYPHS);SelectObject(dc,old);if(result==GDI_ERROR||std::find(glyphs.begin(),glyphs.end(),WORD(0xffff))!=glyphs.end()){DeleteObject(font);font=nullptr;}}}
    cache.fonts.emplace(std::move(key),font);return font?font:app.font;
}
static void typeFontDraw(const DRAWITEMSTRUCT& d){auto brush=CreateSolidBrush((d.itemState&ODS_SELECTED)?RGB(55,78,99):RGB(30,30,30));FillRect(d.hDC,&d.rcItem,brush);DeleteObject(brush);std::wstring name;if(d.itemID!=UINT(-1)){int n=int(SendMessage(d.hwndItem,CB_GETLBTEXTLEN,d.itemID,0));if(n>=0&&n<=200){name.resize(size_t(n)+1);SendMessage(d.hwndItem,CB_GETLBTEXT,d.itemID,LPARAM(name.data()));name.resize(n);}}SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,RGB(230,230,230));auto old=SelectObject(d.hDC,(d.itemState&ODS_COMBOBOXEDIT)?app.font:typeMenuFont(name,d.hDC));auto r=d.rcItem;r.left+=app.u(4);DrawText(d.hDC,name.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);SelectObject(d.hDC,old);}
