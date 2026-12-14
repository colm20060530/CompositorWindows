#include "../src/navigation_ops.h"
static void navigationTests(const fs::path& root){
    check(keyboardZoomTarget(1,1)==1.25&&keyboardZoomTarget(1,-1)==2./3,"source keyboard zoom uses stable adjacent levels rather than repeated factors");
    check(keyboardZoomTarget(.72,1)==1&&keyboardZoomTarget(.72,-1)==2./3,"arbitrary percent zoom steps to neighboring source levels");
    check(keyboardZoomTarget(.001,-1)==.001&&keyboardZoomTarget(32,1)==32&&keyboardZoomTarget(16,1)==16,"source keyboard zoom preserves value beyond end of keyboard ladder");
    check(keyboardZoomTarget(1+1e-10,-1)==2./3&&keyboardZoomTarget(1-1e-10,1)==1.25,"source tolerance skips numerical duplicates at exact zoom levels");
    check(scrubZoom(1,100)==2&&scrubZoom(1,-100)==.5&&scrubZoom(2,0)==2,"source scrub doubles per 100 logical points independent of event count");
    check(scrubZoom(1,1e9)==32&&scrubZoom(1,-1e9)==.001,"extreme scrub clamps without exponential overflow");
    for(auto value:{.001,.1,1.,1.25,16.,32.})check(zoomPercent(zoomPercentText(value))==value,"zoom percent display round trips supported common levels");
    check(std::abs(zoomPercent(L" 166.67 % ").value_or(0)-1.6667)<1e-10&&zoomPercent(L"0.0001")==.001&&zoomPercent(L"9000")==32,"percent accepts optional unit and clamps to source 0.1 through 3200 percent range");
    for(auto invalid:{L"",L"0",L"-1",L"nan",L"inf",L"1e999",L"12junk",L"20%%",L"%"})check(!zoomPercent(invalid),"malformed nonfinite and nonpositive zoom never changes viewport");
    check(fitZoom(1096,896,1000,800,1)==1&&fitZoom(2192,1792,1000,800,2)==2,"fit uses source 96 point padding and accounts for monitor scale");
    check(fitZoom(0,0,16384,16384,1)==.001&&fitZoom(2000,2000,1,1,1)==32,"fit remains inside source zoom limits for tiny viewport or document");
    check(shortcutDefinitions().size()==178&&shortcutCommand({'H',0},{})==HandTool&&shortcutCommand({'Z',0},{})==ZoomTool&&shortcutProblem({}).empty(),"source H and Z tools coexist with Ctrl Z and customizable shortcuts");
    auto legacy=root/L"navigation-legacy.json";{std::ofstream out(legacy);out<<R"({"version":1,"overrides":{"brush-tool":{"key":72,"modifiers":0},"erase-tool":{"key":90,"modifiers":0}}})";}ShortcutOverrides values;
    check(loadShortcuts(legacy,values)&&shortcutCommand({'H',0},values)==BrushTool&&shortcutCommand({'Z',0},values)==EraseTool&&!shortcutChord(*shortcutDefinition(HandTool),values).key&&!shortcutChord(*shortcutDefinition(ZoomTool),values).key,"older explicit H and Z assignments survive new defaults without losing settings");
}
