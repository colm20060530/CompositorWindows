#include "../src/color_palette.h"
static void colorPaletteTests(const fs::path& root){
    auto path=root/L"常用颜色.json";CommonColors colors{};
    check(loadCommonColors(path,colors)&&std::all_of(colors.begin(),colors.end(),[](auto c){return !c;}),"missing common color settings leave twenty empty slots");
    for(int i=0;i<20;++i)colors[i]=RGB(i*11,i*7,255-i*9);
    check(saveCommonColors(path,colors),"twenty common colors save atomically on Unicode path");CommonColors reloaded{};
    check(loadCommonColors(path,reloaded)&&colors==reloaded,"all twenty common colors reload in original order");
    colors[19]=RGB(194,224,252);colors[0].reset();check(saveCommonColors(path,colors)&&loadCommonColors(path,reloaded)&&colors==reloaded,"replace full last slot and clear first slot survive reload");
    auto saved=reloaded;auto good=nlohmann::json::parse(std::ifstream(path));
    for(int mode=0;mode<6;++mode){auto bad=good;if(mode==0)bad["version"]=2;if(mode==1)bad["colors"].erase(0);if(mode==2)bad["colors"][0]=123;if(mode==3)bad["colors"][0]="#GG0000";if(mode==4)bad["extra"]=1;if(mode==5)bad["colors"]=true;
        {std::ofstream out(path);out<<bad.dump();}check(!loadCommonColors(path,reloaded)&&reloaded==saved,"invalid palette rejects atomically without partially replacing live colors");}
    {std::ofstream out(path);out<<"{broken";}check(!loadCommonColors(path,reloaded)&&reloaded==saved,"truncated palette leaves current slots intact");
    {std::ofstream out(path);out<<std::string(8193,' ');}check(!loadCommonColors(path,reloaded),"oversized palette settings rejected");
    check(!saveCommonColors(root/L"missing"/L"colors.json",colors),"unwritable palette reports save failure");
    CommonColors invalid=colors;invalid[2]=0xff000000;check(!saveCommonColors(path,invalid),"out-of-range stored COLORREF rejected");
    check(saveCommonColors(path,colors),"valid palette recovers after malformed configuration");
    bool noTemps=true;for(const auto& entry:fs::directory_iterator(root))if(entry.path().filename().wstring().find(L".tmp-")!=std::wstring::npos)noTemps=false;check(noTemps,"palette save leaves no temporary files");
    check(parseColorHex(L"#C2E0FC")==RGB(194,224,252)&&parseColorHex(L"c2e0fc")==RGB(194,224,252),"hex entry accepts hash or plain case-insensitive six digits");
    check(parseColorHex(L" #abc ")==RGB(170,187,204)&&parseColorHex(L"F00")==RGB(255,0,0),"upstream shorthand hex expands three digits and trims whitespace");
    check(!parseColorHex(L"12")&&!parseColorHex(L"#1234567")&&!parseColorHex(L"12G456")&&!parseColorHex(L"12 456"),"invalid hex rejected without partial parsing");
    check(colorHex(RGB(194,224,252))==L"#C2E0FC","hex display uses RGB channel order rather than COLORREF byte order");
    for(auto color:{RGB(255,0,0),RGB(0,255,0),RGB(0,0,255),RGB(255,255,255),RGB(0,0,0),RGB(194,224,252),RGB(132,61,208)}){PickerHSB h;h.setRGB(color);check(h.rgb()==color,"HSB conversion round trips quantized reference color");}
    PickerHSB h{215,.8,.6};h.setRGB(RGB(100,100,100));check(h.hue==215&&h.saturation==0,"gray RGB input keeps original hue");h={215,.8,.6};h.setRGB(RGB(0,0,0));check(h.hue==215&&h.saturation==.8&&h.brightness==0,"black RGB input keeps hue and saturation for subsequent picker dragging");
    check(PickerHSB{360,1,1}.rgb()==RGB(255,0,0)&&PickerHSB{-120,1,1}.rgb()==RGB(0,0,255),"hue wraparound matches upstream source");
}
