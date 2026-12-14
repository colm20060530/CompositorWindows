// Selection.canModifySelection / EditorSession.canEditLayers: a pending
// transform is a transaction, not a normal editable layer. Navigation, tool
// changes and choosing another target keep their existing resolution paths.
static bool transformRestrictedCommand(int id){
    if(app.handleEdit&&app.handleEdit->corners&&(id==FlipX||id==FlipY||id==Rotate||id==TransformRatio))return true;
    if(id>=EffectStroke&&id<=ClearLayerEffects)return true;
    if(id>=NewLevelsAdjustment&&id<=EditAdjustment)return true;
    if(id>=NewExposureAdjustment&&id<=NewMotionAdjustment)return true;
    if(id>=OpacityDigit0&&id<=OpacityDigit9)return true;
    switch(id){
    case SelectSubject:case RemoveSubjectBackground:
    case LayerEffectsMenu:case NewAdjustmentMenu:case RenameLayer:
    case NewLayer:case NewPaintLayer:case NewGroup:case Duplicate:case DeleteLayer:
    case LayerUp:case LayerDown:case Visibility:case GroupActive:case Ungroup:case MoveOut:case MoveInto:
    case AddLayerMask:case AddRevealMask:case AddHideMask:case RevealSelectionMask:case HideSelectionMask:
    case ToggleMask:case DeleteMask:case ToggleMaskLink:case ToggleClipping:case MergeLayers:
    case Name:case BlendSelect:case Opacity:case LayerOpacityPercent:case PreviousBlend:case NextBlend:
    case Fill:case FillBackground:case Invert:case Brighten:case Darken:case ClearSelectedPixels:
    case PixelSelectAll:case PixelDeselect:case PixelInverse:case ExpandSelection:case ContractSelection:case FeatherSelection:
    case LoadLayerSelection:case LoadMaskSelection:case LayerViaCopy:case CopyClipboard:case CutClipboard:case PasteClipboard:case CopyMergedClipboard:
    case CanvasSize:case ImageSize:case TrimCanvas:case CanvasClockwise:case CanvasCounterclockwise:case CanvasFlipHorizontal:case CanvasFlipVertical:
    case Levels:case Curves:case HueSaturation:case ExposureAdjust:case GradientMap:case BlackWhite:case ColorBalance:
    case Grain:case AddNoise:case Vignette:case LensCorrection:case GaussianBlur:case MotionBlur:case TonalContrast:case Dither:case BloomGlow:case ContentAwareFill:case ColorRange:
        return true;
    default:return false;
    }
}
struct TransformMenuLock {HMENU menu;int id;UINT flags;};
struct TransformControlLock {HWND window;bool enabled;};
static std::vector<TransformMenuLock> transformMenuLocks;
static std::vector<TransformControlLock> transformControlLocks;
static void restoreTransformPermissions(){
    for(const auto& item:transformMenuLocks)if(IsMenu(item.menu)&&GetMenuState(item.menu,item.id,MF_BYCOMMAND)!=UINT(-1))EnableMenuItem(item.menu,item.id,MF_BYCOMMAND|item.flags);
    for(const auto& item:transformControlLocks)if(IsWindow(item.window))EnableWindow(item.window,item.enabled);
    transformMenuLocks.clear();transformControlLocks.clear();
}
static void refreshTransformPermissions(){
    if(!app.handleEdit){restoreTransformPermissions();return;}
    auto visit=[&](auto&& self,HMENU menu)->void{
        if(!IsMenu(menu))return;
        for(int i=0;i<GetMenuItemCount(menu);++i){auto sub=GetSubMenu(menu,i);if(sub){self(self,sub);continue;}int id=GetMenuItemID(menu,i);if(!transformRestrictedCommand(id))continue;
            if(std::none_of(transformMenuLocks.begin(),transformMenuLocks.end(),[&](const auto& item){return item.menu==menu&&item.id==id;}))transformMenuLocks.push_back({menu,id,GetMenuState(menu,id,MF_BYCOMMAND)&(MF_DISABLED|MF_GRAYED)});
            EnableMenuItem(menu,id,MF_BYCOMMAND|MF_GRAYED);
        }
    };visit(visit,editorMenu());
    for(auto child:app.children)if(transformRestrictedCommand(GetDlgCtrlID(child))){
        if(std::none_of(transformControlLocks.begin(),transformControlLocks.end(),[&](const auto& item){return item.window==child;}))transformControlLocks.push_back({child,IsWindowEnabled(child)!=0});
        EnableWindow(child,FALSE);
    }
}
