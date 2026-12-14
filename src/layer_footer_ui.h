// MIT upstream UI/LayersPanel.swift, LayerMaskMenu.swift and
// Document/SelectionEdits.swift. Native Windows menus reuse the existing edits.
static bool layerFooterEditable();
static bool layerFooterControl(int id){return id==NewLayer||id==GroupActive||id==AddLayerMask||id==LayerEffectsMenu||id==NewAdjustmentMenu||id==DeleteLayer;}
static constexpr std::array<int,12> FooterAdjustments{{NewHueAdjustment,NewLevelsAdjustment,NewCurvesAdjustment,NewExposureAdjustment,NewGradientMapAdjustment,NewGrainAdjustment,NewNoiseAdjustment,NewGaussianAdjustment,NewMotionAdjustment,NewInvertAdjustment,NewBlackWhiteAdjustment,NewColorBalanceAdjustment}};
static constexpr std::array<AdjustmentKind,12> FooterAdjustmentKinds{{AdjustmentKind::Hue,AdjustmentKind::Levels,AdjustmentKind::Curves,AdjustmentKind::Exposure,AdjustmentKind::GradientMap,AdjustmentKind::Grain,AdjustmentKind::AddNoise,AdjustmentKind::GaussianBlur,AdjustmentKind::MotionBlur,AdjustmentKind::Invert,AdjustmentKind::BlackWhite,AdjustmentKind::ColorBalance}};
static std::wstring footerMenuCaption(const wchar_t* title){std::wstring result;for(auto ch:std::wstring(tr(title))){result+=ch;if(ch==L'&')result+=ch;}return result;}
static std::wstring footerAdjustmentCaption(AdjustmentKind kind){auto title=wide(adjustmentName(kind));if(kind==AdjustmentKind::Invert&&language()!=Language::English)title=tr(L"Invert Adjustment");return footerMenuCaption(title.c_str());}
static const wchar_t* footerDeleteTitle(){return effectSelected()?L"Delete selected effect":maskSelected()&&!multipleLayers()?L"Delete layer mask":multipleLayers()?L"Delete selected layers":L"Delete selected layer";}
static std::optional<std::wstring> layerFooterTooltip(int id){
    const wchar_t* title=id==DeleteLayer?footerDeleteTitle():id==NewLayer?L"New blank layer":id==GroupActive?L"Group selected layers":id==LayerEffectsMenu?L"Layer effects":id==NewAdjustmentMenu?L"New adjustment layer":nullptr;
    if(!title)return {};std::wstring label=tr(title);if(id!=DeleteLayer)if(auto definition=shortcutDefinition(id)){auto key=shortcutLabel(shortcutChord(*definition,app.shortcuts));if(!key.empty())label+=L" ("+key+L")";}return label;
}
static void refreshLayerFooter(){
    auto layer=app.active();bool editable=layerFooterEditable();
    auto enable=[](int id,bool value){if(bool(IsWindowEnabled(ctl(id)))!=value)EnableWindow(ctl(id),value);};
    enable(NewLayer,editable&&app.doc.layers.size()<256);enable(GroupActive,editable&&app.doc.layers.size()<256);
    enable(AddLayerMask,editable&&layer&&!layer->mask&&!multipleLayers());
    enable(LayerEffectsMenu,editable&&layer&&canStyleLayer(*layer)&&!multipleLayers());
    enable(NewAdjustmentMenu,editable&&app.doc.layers.size()<256);enable(DeleteLayer,editable&&layer);
    if(text(ctl(DeleteLayer))!=tr(footerDeleteTitle()))set(DeleteLayer,tr(footerDeleteTitle()));
}
static HMENU layerFooterMenu(int id){
    HMENU menu=CreatePopupMenu();if(!menu)throw std::runtime_error("Cannot create layer menu.");
    auto add=[&](int action,const std::wstring& caption){UINT state=GetMenuState(editorMenu(),action,MF_BYCOMMAND);AppendMenu(menu,MF_STRING|((state==UINT(-1)||state&(MF_DISABLED|MF_GRAYED))?MF_GRAYED:MF_ENABLED),action,caption.c_str());};
    if(id==LayerEffectsMenu){for(int i=0;i<6;++i){auto localized=std::wstring(tr(effectTitle(EffectKind(i))))+L"…";UINT state=GetMenuState(editorMenu(),EffectStroke+i,MF_BYCOMMAND);AppendMenu(menu,MF_STRING|((state==UINT(-1)||state&(MF_DISABLED|MF_GRAYED))?MF_GRAYED:MF_ENABLED),EffectStroke+i,localized.c_str());}}
    else if(id==NewAdjustmentMenu){for(int i=0;i<12;++i)add(FooterAdjustments[i],footerAdjustmentCaption(FooterAdjustmentKinds[i]));}
    darkmenu::apply(menu);return menu;
}
static void showLayerFooterMenu(int id){
    refreshLayerFooter();if((id!=LayerEffectsMenu&&id!=NewAdjustmentMenu)||!IsWindowEnabled(ctl(id)))return;
    struct MenuOwner {HMENU value;~MenuOwner(){darkmenu::forget(value);DestroyMenu(value);}} menu{layerFooterMenu(id)};
    const auto document=app.doc.id;const auto revision=app.doc.revision;const auto selection=app.selection.ids;const auto target=app.maskTarget;
    RECT anchor{};GetWindowRect(ctl(id),&anchor);SendMessage(app.tooltip,TTM_POP,0,0);SetFocus(app.canvas);
    int chosen=TrackPopupMenu(menu.value,TPM_RETURNCMD|TPM_NONOTIFY|TPM_LEFTALIGN|TPM_BOTTOMALIGN,anchor.left,anchor.top,0,app.window,nullptr);
    PostMessage(app.window,WM_NULL,0,0);
    if(app.doc.id!=document||app.doc.revision!=revision||app.selection.ids!=selection||app.maskTarget!=target||app.handleEdit)return;
    bool valid=id==LayerEffectsMenu?chosen>=EffectStroke&&chosen<=EffectInnerGlow:std::find(FooterAdjustments.begin(),FooterAdjustments.end(),chosen)!=FooterAdjustments.end();
    if(valid&&!(GetMenuState(editorMenu(),chosen,MF_BYCOMMAND)&(MF_DISABLED|MF_GRAYED)))command(chosen);
}
static bool layerFooterKey(MSG& message){
    auto focused=GetFocus();int id=GetDlgCtrlID(focused);if(message.message!=WM_KEYDOWN||!layerFooterControl(id)||focused!=ctl(id)||(GetKeyState(VK_CONTROL)&0x8000)||(GetKeyState(VK_MENU)&0x8000))return false;
    if(message.wParam==VK_RETURN){if(!(message.lParam&(LPARAM(1)<<30))&&IsWindowEnabled(focused))SendMessage(focused,BM_CLICK,0,0);return true;}
    if(message.wParam==VK_TAB){auto next=GetNextDlgTabItem(app.window,focused,(GetKeyState(VK_SHIFT)&0x8000)!=0);if(next)SetFocus(next);return true;}
    if(message.wParam==VK_LEFT||message.wParam==VK_RIGHT){constexpr int ids[]={NewLayer,GroupActive,AddLayerMask,LayerEffectsMenu,NewAdjustmentMenu,DeleteLayer};int current=int(std::find(std::begin(ids),std::end(ids),id)-std::begin(ids));int direction=message.wParam==VK_LEFT?-1:1;for(int step=1;step<6;++step){auto next=ctl(ids[(current+6+direction*step)%6]);if(IsWindowEnabled(next)){SetFocus(next);break;}}return true;}return false;
}
