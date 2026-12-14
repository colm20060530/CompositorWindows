#pragma once
#include "commands.h"
#include "core.h"
#include "../vendor/json.hpp"
#include <windows.h>
#include <fstream>
#include <map>
#include <set>
namespace comp {
// UI/KeyboardShortcuts.swift: stable identities, draft overrides, conflicts,
// and settings reload. Windows VK codes replace AppKit key equivalents.
enum ShortcutModifier {ShortcutCtrl=1,ShortcutAlt=2,ShortcutShift=4};
struct ShortcutChord {int key=0,modifiers=0;bool operator==(const ShortcutChord& r)const{return key==r.key&&modifiers==r.modifiers;}bool operator<(const ShortcutChord& r)const{return std::tie(key,modifiers)<std::tie(r.key,r.modifiers);}};
struct ShortcutDefinition {const char* stableID;int command;const wchar_t* title;ShortcutChord original;};
inline const std::vector<ShortcutDefinition>& shortcutDefinitions(){
    static const std::vector<ShortcutDefinition> definitions={
        {"select-subject",SelectSubject,L"Select Subject",{'A',ShortcutCtrl|ShortcutAlt}},{"remove-background",RemoveSubjectBackground,L"Remove Background",{}},
        {"type-tool",TypeTool,L"Type tool",{'T',0}},{"edit-text",EditText,L"Edit Text",{}},
        {"camera-raw",CameraRaw,L"Camera Raw Filter",{'A',5}},
        {"close-project",CloseProject,L"Close Project",{'W',1}},
        {"rename-layer",RenameLayer,L"Rename Layer…",{}},
        {"effect-stroke",EffectStroke,L"Stroke",{}},{"effect-shadow",EffectShadow,L"Drop Shadow",{}},{"effect-overlay",EffectOverlay,L"Color Overlay",{}},{"effect-inner-shadow",EffectInnerShadow,L"Inner Shadow",{}},{"effect-outer-glow",EffectOuterGlow,L"Outer Glow",{}},{"effect-inner-glow",EffectInnerGlow,L"Inner Glow",{}},{"clear-layer-effects",ClearLayerEffects,L"Clear layer effects",{}},
        {"hand-tool",HandTool,L"Hand tool",{'H',0}},{"zoom-tool",ZoomTool,L"Zoom tool",{'Z',0}},
        {"canvas-only",CanvasOnly,L"Canvas Only",{'F',0}},{"command-palette",CommandPalette,L"Command Palette",{'F',1}},{"pixel-grid",ShowPixelGrid,L"Pixel Grid (800% and above)",{}},
        {"new",New,L"New canvas",{'N',1}},{"open",Open,L"Open image / project",{'O',1}},
        {"import",Import,L"Import layer",{'O',5}},{"save",Save,L"Save project",{'S',1}},
        {"save-as",SaveAs,L"Save project as",{'S',5}},{"export-png",Export,L"Export PNG",{'E',5}},
        {"undo",Undo,L"Undo",{'Z',1}},{"redo",Redo,L"Redo",{'Z',5}},
        {"new-layer",NewLayer,L"New transparent layer",{'N',5}},{"paint-layer",NewPaintLayer,L"New paint layer",{'B',5}},
        {"duplicate",Duplicate,L"Duplicate layers",{'J',1}},{"delete",DeleteLayer,L"Delete layers",{VK_DELETE,0}},
        {"up",LayerUp,L"Move up",{VK_OEM_6,1}},{"down",LayerDown,L"Move down",{VK_OEM_4,1}},
        {"visibility",Visibility,L"Show / hide",{}},{"new-group",NewGroup,L"New folder",{}},
        {"group",GroupActive,L"Group layers",{'G',1}},{"ungroup",Ungroup,L"Ungroup",{'G',5}},
        {"move-into",MoveInto,L"Move into folder",{}},{"move-out",MoveOut,L"Move out of folder",{}},
        {"expand",ToggleGroup,L"Expand / collapse folder",{}},
        {"flip-x",FlipX,L"Flip horizontally",{}},{"flip-y",FlipY,L"Flip vertically",{}},{"rotate",Rotate,L"Rotate 90 degrees",{}},
        {"fill",Fill,L"Fill with current color",{VK_DELETE,2}},{"levels",Levels,L"Levels",{'L',1}},{"curves",Curves,L"Curves",{'M',1}},{ "hue-saturation",HueSaturation,L"Hue/Saturation",{'U',1}},{"exposure-adjust",ExposureAdjust,L"Exposure",{}},{"gradient-map",GradientMap,L"Gradient Map",{}},{"black-white",BlackWhite,L"Black & White",{'B',7}},{"color-balance",ColorBalance,L"Color Balance",{'B',1}},{"gaussian-blur",GaussianBlur,L"Gaussian Blur",{}},{"motion-blur",MotionBlur,L"Motion Blur",{}},{"tonal-contrast",TonalContrast,L"Tonal Contrast",{}},{"dither",Dither,L"Dither",{}},{"bloom-glow",BloomGlow,L"Bloom / Glow",{}},{"export-jpeg",ExportJPEG,L"Export JPEG",{'S',7}},{"vignette",Vignette,L"Vignette",{}},{"lens-correction",LensCorrection,L"Lens Correction",{}},{"grain",Grain,L"Grain",{}},{"add-noise",AddNoise,L"Add Noise",{}},{"invert",Invert,L"Invert colors",{'I',1}},
        {"exposure-up",Brighten,L"Exposure +0.25",{}},{"exposure-down",Darken,L"Exposure -0.25",{}},
        {"mask-add",AddLayerMask,L"Add layer mask",{}},
        {"mask-reveal",AddRevealMask,L"Add reveal-all mask",{}},{"mask-hide",AddHideMask,L"Add hide-all mask",{}},
        {"mask-select",SelectMask,L"Edit mask",{}},{"pixels-select",SelectPixels,L"Edit layer pixels",{}},
        {"mask-enable",ToggleMask,L"Enable / disable mask",{}},{"mask-link",ToggleMaskLink,L"Link layer and mask",{}},{"mask-delete",DeleteMask,L"Delete mask",{}},
        {"clip",ToggleClipping,L"Create / release clipping mask",{'G',3}},{"merge",MergeLayers,L"Merge layers",{'E',1}},
        {"fit",Fit,L"Fit canvas",{'0',1}},{"actual",Actual,L"Actual pixels",{'1',1}},
        {"zoom-in",ZoomIn,L"Zoom in",{VK_OEM_PLUS,1}},{"zoom-out",ZoomOut,L"Zoom out",{VK_OEM_MINUS,1}},
        {"move-tool",MoveTool,L"Move tool",{'V',0}},{"brush-tool",BrushTool,L"Brush tool",{'B',0}},{"erase-tool",EraseTool,L"Eraser tool",{'E',0}},
        {"transform",TransformControls,L"Free Transform",{'T',1}},{"swap",SwapColors,L"Swap foreground / background",{'X',0}},
        {"eyedropper",EyedropperTool,L"Eyedropper tool",{'I',0}},{"default-colors",DefaultColors,L"Default colors",{'D',0}},
        {"foreground-color",Color,L"Foreground color",{}},{"background-color",BackgroundColor,L"Background color",{}},{"sample-ring",ToggleSampleRing,L"Sample Ring",{}},
        {"brush-smaller",SmallerBrush,L"Decrease brush size",{VK_OEM_4,0}},{"brush-larger",LargerBrush,L"Increase brush size",{VK_OEM_6,0}},
        {"blend-prev",PreviousBlend,L"Previous blend mode",{VK_OEM_MINUS,4}},{"blend-next",NextBlend,L"Next blend mode",{VK_OEM_PLUS,4}},
        {"nudge-left",NudgeLeft,L"Move left 1 px",{VK_LEFT,0}},{"nudge-right",NudgeRight,L"Move right 1 px",{VK_RIGHT,0}},
        {"nudge-up",NudgeUp,L"Move up 1 px",{VK_UP,0}},{"nudge-down",NudgeDown,L"Move down 1 px",{VK_DOWN,0}},
        {"nudge-left10",NudgeLeft10,L"Move left 10 px",{VK_LEFT,4}},{"nudge-right10",NudgeRight10,L"Move right 10 px",{VK_RIGHT,4}},
        {"nudge-up10",NudgeUp10,L"Move up 10 px",{VK_UP,4}},{"nudge-down10",NudgeDown10,L"Move down 10 px",{VK_DOWN,4}},
        {"shortcuts",KeyboardShortcuts,L"Keyboard shortcuts",{'K',7}},
        {"opacity-digit-0",OpacityDigit0,L"Opacity digit 0 (type two for exact %)",{'0',0}},
        {"opacity-digit-1",OpacityDigit1,L"Opacity digit 1 (type two for exact %)",{'1',0}},
        {"opacity-digit-2",OpacityDigit2,L"Opacity digit 2 (type two for exact %)",{'2',0}},
        {"opacity-digit-3",OpacityDigit3,L"Opacity digit 3 (type two for exact %)",{'3',0}},
        {"opacity-digit-4",OpacityDigit4,L"Opacity digit 4 (type two for exact %)",{'4',0}},
        {"opacity-digit-5",OpacityDigit5,L"Opacity digit 5 (type two for exact %)",{'5',0}},
        {"opacity-digit-6",OpacityDigit6,L"Opacity digit 6 (type two for exact %)",{'6',0}},
        {"opacity-digit-7",OpacityDigit7,L"Opacity digit 7 (type two for exact %)",{'7',0}},
        {"opacity-digit-8",OpacityDigit8,L"Opacity digit 8 (type two for exact %)",{'8',0}},
        {"opacity-digit-9",OpacityDigit9,L"Opacity digit 9 (type two for exact %)",{'9',0}}
        ,{"brush-softer",SofterBrush,L"Decrease brush hardness",{VK_OEM_4,4}},
        {"brush-harder",HarderBrush,L"Increase brush hardness",{VK_OEM_6,4}},
        {"canvas-size",CanvasSize,L"Canvas Size",{'C',3}},
        {"canvas-clockwise",CanvasClockwise,L"Rotate Canvas 90° Clockwise",{}},
        {"canvas-counterclockwise",CanvasCounterclockwise,L"Rotate Canvas 90° Counterclockwise",{}},
        {"canvas-flip-horizontal",CanvasFlipHorizontal,L"Flip Canvas Horizontal",{}},
        {"canvas-flip-vertical",CanvasFlipVertical,L"Flip Canvas Vertical",{}},
        {"shape-tool",ShapeTool,L"Shape tool",{'U',0}},{"shape-cycle",CycleShape,L"Cycle shape kind",{'U',4}},{"healing-tool",HealingTool,L"Spot Healing",{'J',0}},{"smear-tool",SmearTool,L"Smear",{'R',0}},{"cycle-tool-mode",CycleToolMode,L"Cycle tool mode",{VK_TAB,0}},{"clone-tool",CloneTool,L"Clone Stamp",{'S',0}},{"gradient-tool",GradientTool,L"Gradient tool",{'G',0}},{"wand-tool",WandTool,L"Magic Wand",{'W',0}},{"color-range",ColorRange,L"Color Range",{}},
        {"lasso-tool",LassoTool,L"Lasso tool",{'L',0}},
        {"marquee-tool",MarqueeTool,L"Marquee tool",{'M',0}},
        {"select-all",PixelSelectAll,L"Select All",{'A',1}},{"deselect",PixelDeselect,L"Deselect",{'D',1}},{"inverse-selection",PixelInverse,L"Inverse Selection",{'I',5}},
        {"adjustment-levels",NewLevelsAdjustment,L"New Levels Adjustment",{}},{"adjustment-curves",NewCurvesAdjustment,L"New Curves Adjustment",{}},{"adjustment-hue",NewHueAdjustment,L"New Hue/Saturation Adjustment",{}},{"adjustment-exposure",NewExposureAdjustment,L"New Exposure Adjustment",{}},{"adjustment-invert",NewInvertAdjustment,L"New Invert Adjustment",{}},{"adjustment-black-white",NewBlackWhiteAdjustment,L"New Black & White Adjustment",{}},{"adjustment-color-balance",NewColorBalanceAdjustment,L"New Color Balance Adjustment",{}},{"adjustment-gradient-map",NewGradientMapAdjustment,L"New Gradient Map Adjustment",{}},{"adjustment-grain",NewGrainAdjustment,L"New Grain Adjustment",{}},{"adjustment-noise",NewNoiseAdjustment,L"New Add Noise Adjustment",{}},{"adjustment-gaussian",NewGaussianAdjustment,L"New Gaussian Blur Adjustment",{}},{"adjustment-motion",NewMotionAdjustment,L"New Motion Blur Adjustment",{}},{"adjustment-edit",EditAdjustment,L"Edit Adjustment...",{}},
        {"content-aware-fill",ContentAwareFill,L"Content-Aware Fill",{VK_BACK,4}},
        {"fill-background",FillBackground,L"Fill with Background",{VK_DELETE,1}},{"clear-selection",ClearSelectedPixels,L"Clear selected pixels",{}},
        {"crop-tool",CropTool,L"Crop tool",{'C',0}},
        {"image-size",ImageSize,L"Image Size",{'I',3}},{"trim",TrimCanvas,L"Trim",{}},
        {"load-layer-selection",LoadLayerSelection,L"Layer's Pixels",{}},{"load-mask-selection",LoadMaskSelection,L"Mask's Black Areas",{}},
        {"mask-reveal-selection",RevealSelectionMask,L"Reveal Selection",{}},{"mask-hide-selection",HideSelectionMask,L"Hide Selection",{}},
        {"show-mask-alone",ShowMaskAlone,L"Show Layer Mask Alone",{}},{"return-composite",ReturnComposite,L"Show image",{}},{"layer-via-copy",LayerViaCopy,L"Layer via Copy",{}},
        {"expand-selection",ExpandSelection,L"Expand Selection",{}},{"contract-selection",ContractSelection,L"Contract Selection",{}},{"feather-selection",FeatherSelection,L"Feather Selection",{VK_F6,4}},
        {"copy",CopyClipboard,L"Copy",{'C',1}},{"cut",CutClipboard,L"Cut",{'X',1}},{"paste",PasteClipboard,L"Paste",{'V',1}},{"copy-merged",CopyMergedClipboard,L"Copy Merged",{'C',5}},
        {"transform-controls",ShowTransformControls,L"Show Transform Controls",{}},
        {"auto-select",ToggleAutoSelect,L"Auto Select",{}},
        {"snap",ToggleTransformSnap,L"Snap",{VK_OEM_1,5}},
        {"snap-layers",SnapToLayers,L"Snap to Layers",{}},{"snap-bounds",SnapToBounds,L"Snap to Document Bounds",{}}
        ,{"rulers",ShowRulers,L"Show Rulers",{'R',1}},{"guides",ShowGuides,L"Show Guides",{VK_OEM_1,1}},
        {"lock-guides",LockGuides,L"Lock Guides",{VK_OEM_1,3}},{"clear-guides",ClearGuides,L"Clear Guides",{}},{"snap-guides",SnapToGuides,L"Snap to Guides",{}}
        ,{"grid",ShowGrid,L"Show Grid",{VK_OEM_7,1}},{"grid-settings",GridSettings,L"Grid Settings",{}},{"snap-grid",SnapToGrid,L"Snap to Grid",{}}
    };return definitions;
}
using ShortcutOverrides=std::map<std::string,ShortcutChord>;
inline ShortcutChord shortcutChord(const ShortcutDefinition& d,const ShortcutOverrides& values){auto i=values.find(d.stableID);return i==values.end()?d.original:i->second;}
inline const ShortcutDefinition* shortcutDefinition(int command){for(const auto& d:shortcutDefinitions())if(d.command==command)return &d;return nullptr;}
inline bool supportedShortcutKey(int k){return (k>='A'&&k<='Z')||(k>='0'&&k<='9')||(k>=VK_F1&&k<=VK_F12)||k==VK_TAB||k==VK_DELETE||k==VK_BACK||k==VK_LEFT||k==VK_RIGHT||k==VK_UP||k==VK_DOWN||k==VK_HOME||k==VK_END||k==VK_PRIOR||k==VK_NEXT||k==VK_OEM_PLUS||k==VK_OEM_MINUS||k==VK_OEM_4||k==VK_OEM_6||k==VK_OEM_1||k==VK_OEM_7||k==VK_OEM_COMMA||k==VK_OEM_PERIOD||k==VK_OEM_2||k==VK_OEM_5||k==VK_OEM_3;}
inline bool reservedShortcut(ShortcutChord c){
    // Fixed native list/dialog navigation and OS chords cannot be reassigned.
    return (c.modifiers==0&&(c.key==VK_HOME||c.key==VK_END||c.key==VK_PRIOR||c.key==VK_NEXT))||
        ((c.key==VK_UP||c.key==VK_DOWN)&&(c.modifiers&ShortcutCtrl))||
        (c.modifiers==1&&c.key=='A')||
        (c.key==VK_F4&&(c.modifiers&ShortcutAlt))||(c.key==VK_DELETE&&(c.modifiers&3)==3)||
        ((c.modifiers&3)==3&&c.key>='A'&&c.key<='Z'&&c.key!='A'&&c.key!='G'&&c.key!='C'&&c.key!='I'&&c.modifiers!=7);
}
inline std::wstring shortcutProblem(const ShortcutOverrides& values){
    for(const auto& p:values){bool known=false;for(const auto& d:shortcutDefinitions())known|=p.first==d.stableID;if(!known)return L"Unknown shortcut command.";}
    std::map<ShortcutChord,std::wstring> assigned;
    for(const auto& d:shortcutDefinitions()){
        auto c=shortcutChord(d,values);if(c.modifiers<0||c.modifiers>7||(!c.key&&c.modifiers)|| (c.key&&!supportedShortcutKey(c.key)))return L"Choose a supported key with optional Ctrl, Alt or Shift.";
        if(!c.key)continue;if(reservedShortcut(c)&&!(d.command==PixelSelectAll&&c==ShortcutChord{'A',1}))return L"This key combination is reserved for Windows or navigation.";
        auto it=assigned.find(c);if(it!=assigned.end())return L"Shortcut conflict: "+it->second+L" / "+d.title;
        assigned.emplace(c,d.title);
    }return {};
}
inline std::wstring shortcutLabel(ShortcutChord c){
    if(!c.key)return L"";std::wstring key;
    switch(c.key){case VK_OEM_PLUS:key=L"+";break;case VK_OEM_MINUS:key=L"-";break;case VK_OEM_4:key=L"[";break;case VK_OEM_6:key=L"]";break;case VK_DELETE:key=L"Delete";break;case VK_BACK:key=L"Backspace";break;case VK_LEFT:key=L"Left";break;case VK_RIGHT:key=L"Right";break;case VK_UP:key=L"Up";break;case VK_DOWN:key=L"Down";break;
        default:if(c.key>=VK_F1&&c.key<=VK_F12)key=L"F"+std::to_wstring(c.key-VK_F1+1);else if((c.key>='A'&&c.key<='Z')||(c.key>='0'&&c.key<='9'))key=wchar_t(c.key);else {wchar_t b[64]={};UINT scan=MapVirtualKey(UINT(c.key),MAPVK_VK_TO_VSC);GetKeyNameText(LONG(scan<<16),b,64);key=b;if(key.empty())key=L"VK "+std::to_wstring(c.key);}}
    return std::wstring(c.modifiers&1?L"Ctrl+":L"")+(c.modifiers&2?L"Alt+":L"")+(c.modifiers&4?L"Shift+":L"")+key;
}
inline int shortcutCommand(ShortcutChord chord,const ShortcutOverrides& values){if(!chord.key)return 0;for(const auto& d:shortcutDefinitions())if(shortcutChord(d,values)==chord)return d.command;return 0;}
inline ShortcutChord currentShortcut(int key){return {key,((GetKeyState(VK_CONTROL)&0x8000)?1:0)|((GetKeyState(VK_MENU)&0x8000)?2:0)|((GetKeyState(VK_SHIFT)&0x8000)?4:0)};}
inline bool saveShortcuts(const std::filesystem::path& path,const ShortcutOverrides& values){
    if(!shortcutProblem(values).empty())return false;nlohmann::json j;j["version"]=1;j["overrides"]=nlohmann::json::object();for(const auto& p:values)j["overrides"][p.first]={{"key",p.second.key},{"modifiers",p.second.modifiers}};
    auto temp=path;temp+=L".tmp-"+wide(newID());bool ok=false;
    try{std::ofstream out(temp,std::ios::binary);out<<j.dump(2)<<'\n';out.flush();ok=bool(out);out.close();if(ok)ok=MoveFileEx(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;}catch(...){ok=false;}
    if(!ok){std::error_code e;std::filesystem::remove(temp,e);}return ok;
}
inline bool loadShortcuts(const std::filesystem::path& path,ShortcutOverrides& values){
    try{if(!std::filesystem::exists(path))return true;if(std::filesystem::file_size(path)>65536)return false;
        std::ifstream in(path,std::ios::binary);auto j=nlohmann::json::parse(in);if(!j.is_object()||j.size()!=2||!j.contains("version")||!j["version"].is_number_integer()||j["version"]!=1||!j.contains("overrides")||!j["overrides"].is_object())return false;
        ShortcutOverrides candidate;for(auto it=j["overrides"].begin();it!=j["overrides"].end();++it){const auto& v=it.value();if(!v.is_object()||v.size()!=2||!v.contains("key")||!v.contains("modifiers")||!v["key"].is_number_integer()||!v["modifiers"].is_number_integer())return false;
            auto k=v["key"].get<int64_t>(),m=v["modifiers"].get<int64_t>();if(k<0||k>255||m<0||m>7)return false;candidate[it.key()]={int(k),int(m)};}
        // Added digit defaults must not invalidate a user's older explicit binding.
        // Clear only a newly introduced default that is occupied by an override.
        for(const auto& d:shortcutDefinitions())if(((d.command>=OpacityDigit0&&d.command<=OpacityDigit9)||d.command==SelectSubject||d.command==EyedropperTool||d.command==DefaultColors||d.command==SofterBrush||d.command==HarderBrush||d.command==HandTool||d.command==ZoomTool||d.command==CanvasOnly||d.command==CommandPalette||d.command==HealingTool||d.command==SmearTool||d.command==CycleToolMode||d.command==CloseProject||d.command==CloneTool||d.command==GradientTool||d.command==ExportJPEG||d.command==WandTool||d.command==LassoTool||d.command==MarqueeTool||d.command==PixelSelectAll||d.command==PixelDeselect||d.command==PixelInverse||d.command==ContentAwareFill||d.command==FillBackground||d.command==Fill||d.command==FeatherSelection||d.command==CopyClipboard||d.command==CutClipboard||d.command==PasteClipboard||d.command==CopyMergedClipboard)&&!candidate.count(d.stableID)){
            for(const auto& p:candidate)if(p.second.key&&p.second==d.original){candidate[d.stableID]={};break;}
        }
        if(!shortcutProblem(candidate).empty())return false;values=std::move(candidate);return true;
    }catch(...){return false;}
}
}
