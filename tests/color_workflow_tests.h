static void colorWorkflowTests(const fs::path& root){
    Image split(4,4);for(int y=0;y<4;++y)for(int x=0;x<4;++x)split.at(x,y)=y<2?solid(255,0,0):solid(0,0,255);
    check(sampleCompositeColor(split,2,0)==RGB(255,0,0)&&sampleCompositeColor(split,2,3)==RGB(0,0,255),"upstream canvas sampling uses top-left document coordinates");
    check(sampleCompositeColor(split,2.99,1.99)==RGB(255,0,0),"sampling floors fractional document coordinates without interpolating screen pixels");
    check(!sampleCompositeColor(split,-.01,1)&&!sampleCompositeColor(split,4,1)&&!sampleCompositeColor(split,1,4)&&!sampleCompositeColor(split,1,-.01),"sampling outside every canvas edge returns no color");
    check(!sampleCompositeColor(split,NAN,1)&&!sampleCompositeColor(split,1,INFINITY),"nonfinite sampling coordinates are rejected");
    split.at(0,0)={0,0,0,0};check(!sampleCompositeColor(split,0,0),"fully transparent pixels do not sample checkerboard or black");
    split.at(0,0)=solid(194,224,252,128);auto partial=sampleCompositeColor(split,0,0);check(partial&&closeTo(GetRValue(*partial),194)&&closeTo(GetGValue(*partial),224)&&closeTo(GetBValue(*partial),252),"partially transparent samples unpremultiply their actual color");
    split.at(0,0)={255,200,180,128};check(sampleCompositeColor(split,0,0)==RGB(255,255,255),"premultiplied channels are clamped to alpha before unpremultiplication");
    Document d;d.id=newID();d.width=4;d.height=4;d.active=1;auto blue=layer(4,4,solid(0,0,255)),red=layer(4,4,solid(255,0,0));red.opacity=.5;d.layers={blue,red};
    check(sampleCompositeColor(composite(d),1,1)==RGB(128,0,127),"eyedropper samples both visible layers after opacity composition");
    d.layers[1].visible=false;check(sampleCompositeColor(composite(d),1,1)==RGB(0,0,255),"hidden layers never contaminate sampled color");d.layers[1].visible=true;
    d.layers[1].mask=std::make_shared<GrayImage>(4,4,uint8_t(0));check(sampleCompositeColor(composite(d),1,1)==RGB(0,0,255),"masked-out pixels reveal the underlying sampled color");
    d.layers[1].maskEnabled=false;check(sampleCompositeColor(composite(d),1,1)==RGB(128,0,127),"disabled masks no longer alter sampled color");
    d.layers[1].blend=Blend::Multiply;check(sampleCompositeColor(composite(d),1,1)==RGB(0,0,128),"eyedropper applies blend modes before returning a color");
    d.layers[1].x=3;check(sampleCompositeColor(composite(d),1,1)==RGB(0,0,255),"sampling uses transformed layer placement rather than source image coordinates");
    COLORREF foreground=RGB(12,34,56),background=RGB(70,80,90);bool white=false;
    swapPaletteColors(foreground,background,false,white);check(foreground==RGB(70,80,90)&&background==RGB(12,34,56),"X swaps the two image painting colors");
    resetPaletteColors(foreground,background,false,white);check(foreground==RGB(0,0,0)&&background==RGB(255,255,255),"D restores black foreground and white background");
    foreground=RGB(12,34,56);background=RGB(70,80,90);swapPaletteColors(foreground,background,true,white);
    check(white&&foreground==RGB(12,34,56)&&background==RGB(70,80,90),"mask X swaps only mask white black while image colors are retained");
    check(paletteColor(foreground,background,true,white,false)==RGB(255,255,255)&&paletteColor(foreground,background,true,white,true)==RGB(0,0,0),"mask background swatch is the opposite of its foreground");
    resetPaletteColors(foreground,background,true,white);check(!white&&foreground==RGB(12,34,56)&&background==RGB(70,80,90),"mask D restores black hide without overwriting normal image palette");
    check(paletteColor(foreground,background,false,white,true)==background,"normal background color is independent from foreground");
    check(shortcutCommand({'I',0},{})==EyedropperTool&&shortcutCommand({'D',0},{})==DefaultColors&&shortcutCommand({'X',0},{})==SwapColors,"I D X match pinned upstream color shortcuts");
    auto path=root/L"old-color-shortcuts.json";{std::ofstream file(path);file<<R"({"version":1,"overrides":{"brush-tool":{"key":73,"modifiers":0},"move-tool":{"key":68,"modifiers":0}}})";}
    ShortcutOverrides restored;check(loadShortcuts(path,restored)&&shortcutCommand({'I',0},restored)==BrushTool&&shortcutCommand({'D',0},restored)==MoveTool&&!shortcutChord(*shortcutDefinition(EyedropperTool),restored).key&&!shortcutChord(*shortcutDefinition(DefaultColors),restored).key,"older custom I D assignments take precedence over newly added defaults");
    restored["eyedropper"]={VK_F7,0};restored["default-colors"]={VK_F8,0};check(saveShortcuts(path,restored),"new color actions support valid custom shortcuts");
    ShortcutOverrides again;check(loadShortcuts(path,again)&&again==restored&&shortcutCommand({VK_F7,0},again)==EyedropperTool&&shortcutCommand({VK_F8,0},again)==DefaultColors,"custom eyedropper and reset keys survive settings reload");
}
