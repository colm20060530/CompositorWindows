// Documented Win32 owner-draw menus; retain native navigation and command routing.
namespace darkmenu {
constexpr COLORREF background=RGB(40,40,40),foreground=RGB(222,222,222),highlight=RGB(57,78,100);
struct Item {std::wstring label;bool bar=false,separator=false;};
struct Resources {
    HBRUSH brush=CreateSolidBrush(background);
    std::map<HMENU,std::vector<std::unique_ptr<Item>>> items;
    ~Resources(){DeleteObject(brush);}
};
static Resources resources;
static void label(HMENU menu,UINT command,const wchar_t* text){
    MENUITEMINFO mi{sizeof(mi)};mi.fMask=MIIM_DATA;GetMenuItemInfo(menu,command,FALSE,&mi);
    if(mi.dwItemData)reinterpret_cast<Item*>(mi.dwItemData)->label=text;
    mi.fMask=MIIM_STRING;mi.dwTypeData=const_cast<wchar_t*>(text);SetMenuItemInfo(menu,command,FALSE,&mi);
}
static void apply(HMENU menu,bool bar=false){
    if(resources.items.count(menu))return;
    MENUINFO info{sizeof(info)};info.fMask=MIM_BACKGROUND;info.hbrBack=resources.brush;SetMenuInfo(menu,&info);
    auto& items=resources.items[menu];
    for(int i=0;i<GetMenuItemCount(menu);++i){
        wchar_t label[512]={};MENUITEMINFO mi{sizeof(mi)};mi.fMask=MIIM_FTYPE|MIIM_STRING|MIIM_SUBMENU;mi.dwTypeData=label;mi.cch=512;GetMenuItemInfo(menu,i,TRUE,&mi);
        auto item=std::make_unique<Item>();item->label=label;item->bar=bar;item->separator=(mi.fType&MFT_SEPARATOR)!=0;
        HMENU sub=mi.hSubMenu;mi.fMask=MIIM_FTYPE|MIIM_DATA;mi.fType|=MFT_OWNERDRAW;mi.dwItemData=ULONG_PTR(item.get());SetMenuItemInfo(menu,i,TRUE,&mi);items.push_back(std::move(item));
        if(sub)apply(sub);
    }
}
static void forget(HMENU menu){for(int i=0;i<GetMenuItemCount(menu);++i)if(auto sub=GetSubMenu(menu,i))forget(sub);resources.items.erase(menu);}
static void measure(MEASUREITEMSTRUCT& m){
    auto item=reinterpret_cast<Item*>(m.itemData);if(!item)return;
    HDC dc=GetDC(app.window);auto old=SelectObject(dc,app.font?app.font:GetStockObject(DEFAULT_GUI_FONT));
    auto label=item->label;auto tab=label.find(L'\t');if(tab!=std::wstring::npos)label.replace(tab,1,L"     ");
    RECT r{};DrawText(dc,label.c_str(),-1,&r,DT_SINGLELINE|DT_CALCRECT);
    m.itemWidth=r.right+app.u(item->bar?12:64);m.itemHeight=item->separator?app.u(8):std::max(app.u(item->bar?22:28),int(r.bottom)+app.u(4));
    SelectObject(dc,old);ReleaseDC(app.window,dc);
}
static void draw(const DRAWITEMSTRUCT& d){
    auto item=reinterpret_cast<Item*>(d.itemData);if(!item)return;
    int saved=SaveDC(d.hDC);SetDCBrushColor(d.hDC,(d.itemState&(ODS_SELECTED|ODS_HOTLIGHT))?highlight:background);FillRect(d.hDC,&d.rcItem,HBRUSH(GetStockObject(DC_BRUSH)));
    RECT r=d.rcItem;SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,d.itemState&(ODS_DISABLED|ODS_GRAYED)?RGB(140,140,140):foreground);SelectObject(d.hDC,app.font?app.font:GetStockObject(DEFAULT_GUI_FONT));
    if(item->separator){r.left+=app.u(28);r.right-=app.u(8);r.top=(r.top+r.bottom)/2;r.bottom=r.top+1;SetDCBrushColor(d.hDC,RGB(65,65,65));FillRect(d.hDC,&r,HBRUSH(GetStockObject(DC_BRUSH)));}
    else{
        auto tab=item->label.find(L'\t');auto label=item->label.substr(0,tab);r.left+=app.u(item->bar?6:30);r.right-=app.u(item->bar?6:18);
        UINT flags=DT_SINGLELINE|DT_VCENTER;if(d.itemState&ODS_NOACCEL)flags|=DT_HIDEPREFIX;
        DrawText(d.hDC,label.c_str(),-1,&r,flags);
        if(tab!=std::wstring::npos)DrawText(d.hDC,item->label.c_str()+tab+1,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_RIGHT|DT_NOPREFIX);
        if(!item->bar&&(d.itemState&ODS_CHECKED)){RECT check=d.rcItem;check.left+=app.u(7);check.right=check.left+app.u(18);DrawText(d.hDC,L"✓",-1,&check,DT_SINGLELINE|DT_VCENTER|DT_CENTER);}
    }
    RestoreDC(d.hDC,saved);
}
static LRESULT mnemonic(HMENU menu,wchar_t key){
    std::vector<int> matches;int selected=-1;
    for(int i=0;i<GetMenuItemCount(menu);++i){MENUITEMINFO mi{sizeof(mi)};mi.fMask=MIIM_DATA|MIIM_STATE;GetMenuItemInfo(menu,i,TRUE,&mi);if(mi.fState&MFS_HILITE)selected=i;if(mi.fState&(MFS_DISABLED|MFS_GRAYED))continue;
        auto item=reinterpret_cast<Item*>(mi.dwItemData);if(!item)continue;for(size_t j=0;j+1<item->label.size();++j)if(item->label[j]==L'&'){if(item->label[j+1]==L'&'){++j;continue;}if(towupper(item->label[j+1])==towupper(key))matches.push_back(i);break;}}
    if(matches.empty())return MAKELRESULT(0,MNC_IGNORE);
    if(matches.size()==1)return MAKELRESULT(matches.front(),MNC_EXECUTE);
    auto next=std::find_if(matches.begin(),matches.end(),[&](int n){return n>selected;});return MAKELRESULT(next==matches.end()?matches.front():*next,MNC_SELECT);
}
}
