// Native editor chrome. Included by app.cpp after command dispatch; document edits
// continue to use the existing command/history/render pipeline.
namespace chrome {
constexpr COLORREF panel=RGB(40,40,40),field=RGB(30,30,30),edge=RGB(60,60,60);
constexpr COLORREF text=RGB(222,222,222),muted=RGB(156,156,156),selected=RGB(57,78,100);
static void fillRect(HDC dc,RECT r,COLORREF color){HBRUSH b=CreateSolidBrush(color);FillRect(dc,&r,b);DeleteObject(b);}
static void line(HDC dc,int x,int y,int xx,int yy){MoveToEx(dc,x,y,nullptr);LineTo(dc,xx,yy);}
static fs::path layoutPath(){auto p=app.settingsPath;p+=L".layout";return p;}
static void loadWidth(){std::ifstream in(layoutPath());int width,value;if(in>>width){app.panelWidth=std::clamp(width,202,352);for(bool* flag:{&app.showsTransformControls,&app.transformAutoSelect,&app.snapPreference.enabled,&app.snapPreference.layers,&app.snapPreference.bounds,&app.showsRulers,&app.showsGuides,&app.locksGuides,&app.snapPreference.guides,&app.showsGrid,&app.snapPreference.grid}){if(!(in>>value))break;if(value>=0&&value<=1)*flag=value!=0;}int gap,parts,preset,style,opacity;uint32_t custom;if(in>>gap>>parts>>preset>>style>>opacity>>custom){GridAppearance appearance;appearance.preset=GridPreset(preset);appearance.style=GridStyle(style);appearance.opacity=opacity;appearance.custom=custom;if(validGridDraft(gap,parts)&&appearance.valid()){app.layoutGrid=LayoutGrid(gap,parts);app.gridAppearance=appearance;}int pixel;if(in>>pixel&&pixel>=0&&pixel<=1)app.showsPixelGrid=pixel!=0;}}}
static void saveWidth(){std::ofstream out(layoutPath());if(out){out<<app.panelWidth<<'\n';for(bool flag:{app.showsTransformControls,app.transformAutoSelect,app.snapPreference.enabled,app.snapPreference.layers,app.snapPreference.bounds,app.showsRulers,app.showsGuides,app.locksGuides,app.snapPreference.guides,app.showsGrid,app.snapPreference.grid})out<<int(flag)<<'\n';out<<app.layoutGrid.spacing<<'\n'<<app.layoutGrid.subdivisions<<'\n'<<int(app.gridAppearance.preset)<<'\n'<<int(app.gridAppearance.style)<<'\n'<<app.gridAppearance.opacity<<'\n'<<app.gridAppearance.custom<<'\n'<<int(app.showsPixelGrid)<<'\n';}}
struct Thumbnail {
    std::weak_ptr<Image> source;std::weak_ptr<GrayImage> maskSource;
    uint64_t sourceVersion=0,maskVersion=0;Placement sourcePlace{},maskPlace{};
    int canvasWidth=0,canvasHeight=0;bool imageReady=false,maskReady=false,sourcePresent=false,maskPresent=false;
    Image image{56,44},maskImage{32,40};
};
static std::map<std::string,Thumbnail> thumbnails;
static const Image& thumbnail(const Layer& layer){
    auto& t=thumbnails[layer.id];
    const auto version=layer.image?layer.image->contentVersion:0;
    if(t.imageReady&&t.sourcePresent==bool(layer.image)&&t.canvasWidth==app.doc.width&&t.canvasHeight==app.doc.height&&t.source.lock()==layer.image&&t.sourceVersion==version&&samePlacement(t.sourcePlace,layer))return t.image;
    if(t.canvasWidth!=app.doc.width||t.canvasHeight!=app.doc.height)t.maskReady=false;
    t.canvasWidth=app.doc.width;t.canvasHeight=app.doc.height;t.source=layer.image;t.sourceVersion=version;t.sourcePlace=layer;t.sourcePresent=bool(layer.image);t.imageReady=true;
    t.image=canvasthumb::layer(layer,app.doc.width,app.doc.height);
    return t.image;
}
static const Image& maskThumbnail(const Layer& layer){
    auto& t=thumbnails[layer.id];const auto place=maskTransform(layer);const auto version=layer.mask?layer.mask->contentVersion:0;
    if(t.maskReady&&t.maskPresent==bool(layer.mask)&&t.canvasWidth==app.doc.width&&t.canvasHeight==app.doc.height&&t.maskSource.lock()==layer.mask&&t.maskVersion==version&&samePlacement(t.maskPlace,place))return t.maskImage;
    if(t.canvasWidth!=app.doc.width||t.canvasHeight!=app.doc.height)t.imageReady=false;
    t.canvasWidth=app.doc.width;t.canvasHeight=app.doc.height;t.maskSource=layer.mask;t.maskVersion=version;t.maskPlace=place;t.maskPresent=bool(layer.mask);t.maskReady=true;
    t.maskImage=canvasthumb::mask(layer,app.doc.width,app.doc.height);return t.maskImage;
}
static void pruneThumbnails(){for(auto i=thumbnails.begin();i!=thumbnails.end();){bool found=false;for(const auto& l:app.doc.layers)if(l.id==i->first){found=true;break;}if(!found)i=thumbnails.erase(i);else ++i;}}
#include "layer_drag_ui.h"
#include "mask_drag_ui.h"
#include "effect_list_ui.h"
static int maskThumbnailLeft(const Layer& layer,int depth){return app.u((layer.isGroup?94:101)+std::min(depth,4)*10);}
static void toggleRowMaskLink(std::string layerID){
    if(app.handleEdit||app.pixelMoveBusy||app.pixelMove||retouch||app.levelsWindow)return;
    cancelBlend();finishVisibility();finishOpacity();finishDrag();int index=layerIndex(app.doc,layerID);
    if(index<0||!app.doc.layers[index].mask||app.doc.layers[index].isGroup||app.doc.layers[index].adjustment)return;
    Document next=app.doc;next.layers[index].maskLinked=!next.layers[index].maskLinked;commit(std::move(next),app.selection);
}
// NativeLayerList.swift: identify the actual clipping base and distinguish
// displayed geometry from the retained source resolution.
static std::wstring layerDetail(const Layer& layer){
    std::wstring label;
    int base=layerIndex(app.doc,layer.maskSourceID);
    if(!layer.maskSourceID.empty()&&base>=0)label=std::wstring(tr(L"Clipped to "))+app.doc.layers[size_t(base)].name;
    else if(liveText(layer))label=tr(L"Text · Double-click to edit");
    else if(layer.adjustment)label=tr(L"Adjustment · Double-click to edit");
    else if(layer.isGroup)label=tr(L"Folder");
    else {
        label=std::to_wstring(std::lround(layer.width))+L" × "+std::to_wstring(std::lround(layer.height))+L" px";
        if(layer.image&&layer.image->width>0){double percent=layer.width/layer.image->width*100;
            if(std::abs(percent-100)>=.05){long tenth=std::lround(percent*10);label+=L" · "+std::to_wstring(tenth/10);if(tenth%10)label+=L"."+std::to_wstring(std::abs(tenth%10));label+=L"%";}}
    }
    label+=L" · "+std::to_wstring(int(std::lround(layer.opacity*100)))+L"%";
    if(layer.effects&&!layer.effects->empty())label+=L" · fx";
    label+=L" · "+std::wstring(layer.isGroup?tr(L"Pass through"):tr(wide(BlendNames[int(layer.blend)]).c_str()));
    return label;
}
static void drawLayer(const DRAWITEMSTRUCT& d){
    if(d.itemID==UINT(-1)||d.itemID>=app.listItems.size()){fillRect(d.hDC,d.rcItem,panel);return;}
    const auto& item=app.listItems[d.itemID];if(item.effect){drawEffectRow(d,item);return;}
    bool selectedRow=!effectSelected()&&app.selection.ids.count(app.doc.layers[app.rows[item.layerRow].index].id)!=0;fillRect(d.hDC,d.rcItem,selectedRow?selected:panel);
    const auto& entry=app.rows[item.layerRow];const auto& l=app.doc.layers[entry.index];int x=d.rcItem.left,y=d.rcItem.top,indent=std::min(entry.depth,4)*10;
    HPEN pen=CreatePen(PS_SOLID,app.u(1),l.visible?text:muted);auto oldPen=SelectObject(d.hDC,pen);auto oldBrush=SelectObject(d.hDC,GetStockObject(NULL_BRUSH));
    int cy=y+app.u(29);Ellipse(d.hDC,x+app.u(8),cy-app.u(4),x+app.u(24),cy+app.u(4));
    if(l.visible){auto b=CreateSolidBrush(text);SelectObject(d.hDC,b);Ellipse(d.hDC,x+app.u(14),cy-app.u(2),x+app.u(18),cy+app.u(2));SelectObject(d.hDC,oldBrush);DeleteObject(b);}
    else line(d.hDC,x+app.u(9),cy+app.u(7),x+app.u(23),cy-app.u(7));
    SelectObject(d.hDC,oldBrush);SelectObject(d.hDC,oldPen);DeleteObject(pen);
    if(!l.maskSourceID.empty()){HPEN arrow=CreatePen(PS_SOLID,app.u(1),muted);auto previous=SelectObject(d.hDC,arrow);line(d.hDC,x+app.u(27+indent),y+app.u(10),x+app.u(27+indent),y+app.u(19));line(d.hDC,x+app.u(27+indent),y+app.u(19),x+app.u(31+indent),y+app.u(19));SelectObject(d.hDC,previous);DeleteObject(arrow);}
    if(l.isGroup){
        int left=x+app.u(32+indent);HPEN outline=CreatePen(PS_SOLID,app.u(1),entry.visible?text:muted);auto previous=SelectObject(d.hDC,outline);auto previousBrush=SelectObject(d.hDC,GetStockObject(NULL_BRUSH));
        bool closed=app.collapsedGroups.count(l.id)!=0;POINT arrow[3];if(closed){arrow[0]={left,cy-app.u(4)};arrow[1]={left+app.u(5),cy};arrow[2]={left,cy+app.u(4)};}else{arrow[0]={left,cy-app.u(2)};arrow[1]={left+app.u(4),cy+app.u(3)};arrow[2]={left+app.u(8),cy-app.u(2)};}Polyline(d.hDC,arrow,3);
        Rectangle(d.hDC,left+app.u(16),cy-app.u(7),left+app.u(47),cy+app.u(11));line(d.hDC,left+app.u(16),cy-app.u(7),left+app.u(16),cy-app.u(11));line(d.hDC,left+app.u(16),cy-app.u(11),left+app.u(29),cy-app.u(11));line(d.hDC,left+app.u(29),cy-app.u(11),left+app.u(34),cy-app.u(7));
        SelectObject(d.hDC,previousBrush);SelectObject(d.hDC,previous);DeleteObject(outline);
    }else if(l.adjustment){
        RECT icon{x+app.u(32+indent),y+app.u(8),x+app.u(88+indent),y+app.u(52)};fillRect(d.hDC,icon,field);HPEN border=CreatePen(PS_SOLID,app.u(1),selectedRow?RGB(101,173,255):muted);auto p=SelectObject(d.hDC,border);auto b=SelectObject(d.hDC,GetStockObject(NULL_BRUSH));Rectangle(d.hDC,icon.left,icon.top,icon.right,icon.bottom);
        if(l.adjustment->kind==AdjustmentKind::Levels){for(int j=0;j<3;++j){int yy=icon.top+app.u(11+j*11),xx=icon.left+app.u(j==1?35:20);line(d.hDC,icon.left+app.u(9),yy,icon.right-app.u(9),yy);Rectangle(d.hDC,xx-app.u(2),yy-app.u(3),xx+app.u(3),yy+app.u(4));}}
        else if(l.adjustment->kind==AdjustmentKind::Curves){POINT points[]={{icon.left+app.u(9),icon.bottom-app.u(9)},{icon.left+app.u(26),icon.bottom-app.u(9)},{icon.left+app.u(27),icon.top+app.u(9)},{icon.right-app.u(9),icon.top+app.u(9)}};PolyBezier(d.hDC,points,4);}
        else if(l.adjustment->kind==AdjustmentKind::Exposure){int gx=(icon.left+icon.right)/2,gy=(icon.top+icon.bottom)/2;Ellipse(d.hDC,gx-app.u(16),gy-app.u(16),gx+app.u(16),gy+app.u(16));line(d.hDC,gx-app.u(11),gy,gx-app.u(3),gy);line(d.hDC,gx-app.u(7),gy-app.u(4),gx-app.u(7),gy+app.u(4));line(d.hDC,gx+app.u(3),gy,gx+app.u(11),gy);}
        else if(l.adjustment->kind==AdjustmentKind::ColorBalance){int gx=(icon.left+icon.right)/2,gy=(icon.top+icon.bottom)/2;line(d.hDC,gx,gy-app.u(14),gx,gy+app.u(14));line(d.hDC,gx-app.u(17),gy-app.u(8),gx+app.u(17),gy-app.u(8));line(d.hDC,gx-app.u(8),gy+app.u(14),gx+app.u(8),gy+app.u(14));for(int side:{-1,1}){int xx=gx+side*app.u(13);POINT pan[]={{xx-app.u(6),gy+app.u(3)},{xx,gy-app.u(8)},{xx+app.u(6),gy+app.u(3)},{xx-app.u(6),gy+app.u(3)}};Polyline(d.hDC,pan,4);}}
        else if(l.adjustment->kind==AdjustmentKind::GradientMap){int gx=(icon.left+icon.right)/2,gy=(icon.top+icon.bottom)/2;Ellipse(d.hDC,gx-app.u(18),gy-app.u(14),gx+app.u(18),gy+app.u(14));for(int j=0;j<4;++j){int xx=gx+app.u(-11+j*7),yy=gy+app.u(j==1||j==2?-7:1);Ellipse(d.hDC,xx-app.u(2),yy-app.u(2),xx+app.u(3),yy+app.u(3));}Ellipse(d.hDC,gx-app.u(3),gy+app.u(4),gx+app.u(4),gy+app.u(11));}
        else if(l.adjustment->kind==AdjustmentKind::Grain){for(int yy=0;yy<3;++yy)for(int xx=0;xx<3;++xx){int gx=icon.left+app.u(15+xx*12),gy=icon.top+app.u(10+yy*12);Ellipse(d.hDC,gx-app.u(2),gy-app.u(2),gx+app.u(3),gy+app.u(3));}}
        else if(l.adjustment->kind==AdjustmentKind::AddNoise){int gx=(icon.left+icon.right)/2,gy=(icon.top+icon.bottom)/2;for(int j=0;j<12;++j){double angle=j*3.141592653589793/6;int xx=gx+int(app.u(15)*std::cos(angle)),yy=gy+int(app.u(15)*std::sin(angle));Ellipse(d.hDC,xx-1,yy-1,xx+2,yy+2);}}
        else if(l.adjustment->kind==AdjustmentKind::GaussianBlur){int gx=(icon.left+icon.right)/2,gy=(icon.top+icon.bottom)/2;POINT drop[]={{gx,gy-app.u(15)},{gx-app.u(15),gy+app.u(8)},{gx+app.u(15),gy+app.u(8)},{gx,gy-app.u(15)}};PolyBezier(d.hDC,drop,4);Ellipse(d.hDC,gx-app.u(6),gy-app.u(1),gx+app.u(6),gy+app.u(11));}
        else if(l.adjustment->kind==AdjustmentKind::MotionBlur){for(int j=0;j<3;++j){int yy=icon.top+app.u(10+j*11);line(d.hDC,icon.left+app.u(8+j*3),yy,icon.right-app.u(8),yy);Arc(d.hDC,icon.right-app.u(17),yy-app.u(6),icon.right-app.u(5),yy+app.u(6),icon.right-app.u(11),yy+app.u(6),icon.right-app.u(11),yy-app.u(6));}}
        else if(l.adjustment->kind==AdjustmentKind::BlackWhite){RECT tile{icon.left+app.u(10),icon.top+app.u(9),icon.right-app.u(10),icon.bottom-app.u(9)};auto hatch=CreateHatchBrush(HS_FDIAGONAL,text);FillRect(d.hDC,&tile,hatch);DeleteObject(hatch);tile.right=(tile.left+tile.right)/2;fillRect(d.hDC,tile,text);Rectangle(d.hDC,icon.left+app.u(10),icon.top+app.u(9),icon.right-app.u(10),icon.bottom-app.u(9));}
        else {int cx=(icon.left+icon.right)/2,glyphY=(icon.top+icon.bottom)/2,rr=app.u(14);Ellipse(d.hDC,cx-rr,glyphY-rr,cx+rr,glyphY+rr);auto half=CreateSolidBrush(text);SelectObject(d.hDC,half);bool inverted=l.adjustment->kind==AdjustmentKind::Invert;Pie(d.hDC,cx-rr,glyphY-rr,cx+rr,glyphY+rr,cx,glyphY+(inverted?rr:-rr),cx,glyphY+(inverted?-rr:rr));SelectObject(d.hDC,b);DeleteObject(half);}
        SelectObject(d.hDC,b);SelectObject(d.hDC,p);DeleteObject(border);
    }else{
        const auto& image=thumbnail(l);BITMAPINFO info={};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=image.width;info.bmiHeader.biHeight=-image.height;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        StretchDIBits(d.hDC,x+app.u(32+indent),y+app.u(8),app.u(56),app.u(44),0,0,56,44,image.pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);
    }
    if(l.mask){
        const auto& preview=maskThumbnail(l);
        BITMAPINFO info={};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=32;info.bmiHeader.biHeight=-40;info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        int mx=x+maskThumbnailLeft(l,entry.depth),my=y+app.u(10);StretchDIBits(d.hDC,mx,my,app.u(32),app.u(40),0,0,32,40,preview.pixels.data(),&info,DIB_RGB_COLORS,SRCCOPY);
        HPEN border=CreatePen(PS_SOLID,app.u(2),selectedRow&&maskSelected()?(maskAloneIndex()>=0?RGB(255,255,255):RGB(101,173,255)):muted);auto p=SelectObject(d.hDC,border);auto b=SelectObject(d.hDC,GetStockObject(NULL_BRUSH));Rectangle(d.hDC,mx-1,my-1,mx+app.u(32)+1,my+app.u(40)+1);
        if(!l.maskEnabled){line(d.hDC,mx,my,mx+app.u(32),my+app.u(40));line(d.hDC,mx+app.u(32),my,mx,my+app.u(40));}SelectObject(d.hDC,b);SelectObject(d.hDC,p);DeleteObject(border);
    }
    if(l.mask&&!l.isGroup&&!l.adjustment&&l.maskLinked){int cx=x+app.u(94+indent);HPEN linkPen=CreatePen(PS_SOLID,app.u(1),muted);auto previous=SelectObject(d.hDC,linkPen);auto brush=SelectObject(d.hDC,GetStockObject(NULL_BRUSH));RoundRect(d.hDC,cx-app.u(4),cy-app.u(5),cx+app.u(1),cy+app.u(2),app.u(4),app.u(4));RoundRect(d.hDC,cx-app.u(1),cy-app.u(2),cx+app.u(4),cy+app.u(5),app.u(4),app.u(4));SelectObject(d.hDC,brush);SelectObject(d.hDC,previous);DeleteObject(linkPen);}
    SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,entry.visible?text:muted);SelectObject(d.hDC,app.font);
    RECT name={x+app.u((l.mask?(l.isGroup?136:143):98)+indent),y+app.u(10),d.rcItem.right-app.u(8),y+app.u(32)};DrawText(d.hDC,l.name.c_str(),-1,&name,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
    SetTextColor(d.hDC,muted);RECT detail={name.left,y+app.u(32),name.right,y+app.u(51)};
    auto description=layerDetail(l);DrawText(d.hDC,description.c_str(),-1,&detail,DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
    if(d.itemState&ODS_FOCUS){RECT focus=d.rcItem;InflateRect(&focus,-2,-2);DrawFocusRect(d.hDC,&focus);}
}
static void drawButton(const DRAWITEMSTRUCT& d){
    int id=int(d.CtlID);bool tool=id==TypeTool||id==HandTool||id==ZoomTool||id==ShapeTool||id==HealingTool||id==SmearTool||id==CloneTool||id==GradientTool||id==MoveTool||id==BrushTool||id==EraseTool||id==EyedropperTool||id==CropTool||id==MarqueeTool||id==LassoTool||id==WandTool;
    bool selectedTool=tool&&id==app.tool,hover=app.hover==d.hwndItem,disabled=(d.itemState&ODS_DISABLED)!=0;
    bool action=!tool&&id!=Color&&id!=BackgroundColor&&id!=SwapColors&&id!=DefaultColors;
    COLORREF bg=selectedTool?RGB(67,67,67):(d.itemState&ODS_SELECTED)?RGB(76,76,76):hover?RGB(62,62,62):action?(disabled?RGB(44,44,44):RGB(52,52,52)):panel;
    fillRect(d.hDC,d.rcItem,bg);if(action){auto border=CreateSolidBrush(id==New&&oleDropHighlight==-3?RGB(100,180,255):disabled?RGB(65,65,65):hover?RGB(120,120,120):RGB(94,94,94));FrameRect(d.hDC,&d.rcItem,border);DeleteObject(border);}HPEN p=CreatePen(PS_SOLID,app.u(tool?1.5:1),disabled?RGB(93,93,93):text);auto oldPen=SelectObject(d.hDC,p);auto oldBrush=SelectObject(d.hDC,GetStockObject(NULL_BRUSH));
    RECT r=d.rcItem;int cx=(r.left+r.right)/2,cy=(r.top+r.bottom)/2,s=app.u(8);
    if(id==TypeTool){line(d.hDC,cx-s,cy-s,cx+s,cy-s);line(d.hDC,cx,cy-s,cx,cy+s);line(d.hDC,cx-app.u(3),cy+s,cx+app.u(3),cy+s);}
    else if(id==TypeLeft||id==TypeCenter||id==TypeRight){for(int i=0;i<4;++i){int width=i%2?s:s*2,left=id==TypeLeft?cx-s:id==TypeRight?cx+s-width:cx-width/2;line(d.hDC,left,cy-app.u(6)+i*app.u(4),left+width,cy-app.u(6)+i*app.u(4));}if(int(currentTextStyle().alignment)==id-TypeLeft){RECT underline=r;underline.top=underline.bottom-app.u(2);fillRect(d.hDC,underline,RGB(84,166,232));}}
    else if(id==TypeColor){auto style=currentTextStyle();auto c=app.typeDraft?textColorAt(style,std::min(typeUI.anchor,typeUI.caret)):style.color;RECT swatch=d.rcItem;InflateRect(&swatch,-app.u(3),-app.u(3));fillRect(d.hDC,swatch,RGB(int(c[0]*255),int(c[1]*255),int(c[2]*255)));}
    else if(id==MoveTool){line(d.hDC,cx-s,cy,cx+s,cy);line(d.hDC,cx,cy-s,cx,cy+s);for(int sign:{-1,1}){line(d.hDC,cx+sign*s,cy,cx+sign*(s-app.u(3)),cy-app.u(3));line(d.hDC,cx+sign*s,cy,cx+sign*(s-app.u(3)),cy+app.u(3));line(d.hDC,cx,cy+sign*s,cx-app.u(3),cy+sign*(s-app.u(3)));line(d.hDC,cx,cy+sign*s,cx+app.u(3),cy+sign*(s-app.u(3)));}}
    else if(id==ZoomTool){Ellipse(d.hDC,cx-s,cy-s,cx+app.u(4),cy+app.u(4));line(d.hDC,cx+app.u(3),cy+app.u(3),cx+s,cy+s);}
    else if(id==HandTool){POINT points[]={{cx-s,cy},{cx-app.u(4),cy+app.u(5)},{cx-app.u(3),cy-app.u(7)},{cx,cy-app.u(8)},{cx+app.u(1),cy},{cx+app.u(3),cy-app.u(6)},{cx+app.u(6),cy-app.u(5)},{cx+s,cy+app.u(1)},{cx+app.u(5),cy+s},{cx-app.u(3),cy+s},{cx-s,cy}};Polyline(d.hDC,points,int(std::size(points)));}
    else if(id==AddLayerMask){Rectangle(d.hDC,cx-s,cy-app.u(6),cx+s,cy+app.u(6));Ellipse(d.hDC,cx-app.u(3),cy-app.u(3),cx+app.u(3),cy+app.u(3));}
    else if(id==NewLayer){Rectangle(d.hDC,cx-s,cy-s,cx+s,cy+s);line(d.hDC,cx-app.u(4),cy,cx+app.u(4),cy);line(d.hDC,cx,cy-app.u(4),cx,cy+app.u(4));}
    else if(id==GroupActive){Rectangle(d.hDC,cx-s,cy-app.u(4),cx+s,cy+s);line(d.hDC,cx-s,cy-app.u(4),cx-s,cy-s);line(d.hDC,cx-s,cy-s,cx-app.u(1),cy-s);line(d.hDC,cx-app.u(1),cy-s,cx+app.u(3),cy-app.u(4));line(d.hDC,cx-app.u(3),cy+app.u(2),cx+app.u(4),cy+app.u(2));line(d.hDC,cx,cy-app.u(1),cx,cy+app.u(5));}
    else if(id==NewAdjustmentMenu){Ellipse(d.hDC,cx-s,cy-s,cx+s,cy+s);auto half=CreateSolidBrush(disabled?RGB(93,93,93):text);SelectObject(d.hDC,half);Pie(d.hDC,cx-s,cy-s,cx+s,cy+s,cx,cy-s,cx,cy+s);SelectObject(d.hDC,oldBrush);DeleteObject(half);}
    else if(id==DeleteLayer){Rectangle(d.hDC,cx-app.u(5),cy-app.u(4),cx+app.u(5),cy+s);line(d.hDC,cx-s,cy-app.u(6),cx+s,cy-app.u(6));line(d.hDC,cx-app.u(3),cy-app.u(6),cx-app.u(3),cy-s);line(d.hDC,cx-app.u(3),cy-s,cx+app.u(3),cy-s);line(d.hDC,cx+app.u(3),cy-s,cx+app.u(3),cy-app.u(6));for(int sign:{-1,1})line(d.hDC,cx+sign*app.u(2),cy-app.u(1),cx+sign*app.u(2),cy+app.u(5));}
    else if(id==LayerUp||id==LayerDown){int direction=id==LayerUp?-1:1;line(d.hDC,cx,cy-direction*s,cx,cy+direction*s);line(d.hDC,cx,cy+direction*s,cx-app.u(5),cy+direction*app.u(3));line(d.hDC,cx,cy+direction*s,cx+app.u(5),cy+direction*app.u(3));}
    else if(id==LayerEffectsMenu){SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,disabled?RGB(93,93,93):text);SelectObject(d.hDC,app.font);DrawText(d.hDC,L"fx",-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_NOPREFIX);}
    else if(id==ShapeTool){Rectangle(d.hDC,cx-s,cy-s,cx+app.u(3),cy+app.u(3));Ellipse(d.hDC,cx-app.u(3),cy-app.u(3),cx+s,cy+s);}
    else if(id==HealingTool){RoundRect(d.hDC,cx-s,cy-app.u(5),cx+s,cy+app.u(5),app.u(5),app.u(5));line(d.hDC,cx-app.u(3),cy-app.u(5),cx-app.u(3),cy+app.u(5));line(d.hDC,cx+app.u(3),cy-app.u(5),cx+app.u(3),cy+app.u(5));SetPixel(d.hDC,cx,cy,text);}
    else if(id==SmearTool){POINT points[]={{cx,cy-s},{cx+s,cy+app.u(3)},{cx+app.u(5),cy+s},{cx-app.u(5),cy+s},{cx-s,cy+app.u(3)},{cx,cy-s}};Polyline(d.hDC,points,6);}
    else if(id==CloneTool){Ellipse(d.hDC,cx-app.u(4),cy-s,cx+app.u(4),cy);line(d.hDC,cx,cy,cx,cy+app.u(3));Rectangle(d.hDC,cx-s,cy+app.u(3),cx+s,cy+s);line(d.hDC,cx-s,cy+s+app.u(2),cx+s,cy+s+app.u(2));}
    else if(id==GradientTool){RECT icon{cx-s,cy-s,cx+s,cy+s};for(int i=0;i<16;++i){RECT stripe{icon.left+(icon.right-icon.left)*i/16,icon.top,icon.left+(icon.right-icon.left)*(i+1)/16,icon.bottom};fillRect(d.hDC,stripe,RGB(i*17,i*17,i*17));}FrameRect(d.hDC,&icon,static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));}
    else if(id==WandTool){line(d.hDC,cx-s,cy+s,cx+app.u(3),cy-app.u(3));line(d.hDC,cx+app.u(4),cy-s-app.u(2),cx+app.u(4),cy-app.u(4));line(d.hDC,cx,cy-s+app.u(1),cx+s,cy-s+app.u(1));}
    else if(id==LassoTool){if(marquee.lassoKind==LassoKind::Polygonal){POINT points[]={{cx-s,cy-app.u(3)},{cx,cy-s},{cx+s,cy-app.u(2)},{cx+app.u(4),cy+app.u(4)},{cx-s,cy-app.u(3)}};Polyline(d.hDC,points,5);}else Ellipse(d.hDC,cx-s,cy-s,cx+s,cy+app.u(4));line(d.hDC,cx+app.u(4),cy+app.u(2),cx+app.u(2),cy+s);line(d.hDC,cx+app.u(2),cy+s,cx-app.u(3),cy+s);}
    else if(id==MarqueeTool){Rectangle(d.hDC,cx-s,cy-s,cx+s,cy+s);}
    else if(id==CropTool){line(d.hDC,cx-s,cy-s-app.u(3),cx-s,cy+s);line(d.hDC,cx-s,cy+s,cx+s+app.u(3),cy+s);line(d.hDC,cx-s-app.u(3),cy-s,cx+s,cy-s);line(d.hDC,cx+s,cy-s,cx+s,cy+s+app.u(3));}
    else if(id==BrushTool){POINT pts[]={{cx-s,cy+s},{cx-app.u(4),cy-app.u(2)},{cx+app.u(5),cy-s},{cx+s,cy-app.u(5)},{cx+app.u(2),cy+app.u(4)},{cx-s,cy+s}};Polyline(d.hDC,pts,6);line(d.hDC,cx-app.u(4),cy-app.u(2),cx+app.u(2),cy+app.u(4));}
    else if(id==EraseTool){POINT pts[]={{cx-s,cy+app.u(2)},{cx+app.u(2),cy-s},{cx+s,cy-app.u(2)},{cx-app.u(2),cy+s},{cx-s,cy+app.u(2)}};Polyline(d.hDC,pts,5);line(d.hDC,cx-app.u(4),cy-app.u(2),cx+app.u(2),cy+app.u(4));line(d.hDC,cx-app.u(2),cy+s,cx+s,cy+s);}
    else if(id==EyedropperTool){POINT pts[]={{cx-s,cy+s},{cx-app.u(5),cy},{cx+app.u(3),cy-s},{cx+s,cy-app.u(3)},{cx,cy+app.u(5)},{cx-s,cy+s}};Polyline(d.hDC,pts,6);line(d.hDC,cx,cy-s,cx+s,cy);}
    else if(id==Color||id==BackgroundColor||id==ShapeFill){RECT swatch=r;InflateRect(&swatch,-app.u(1),-app.u(1));fillRect(d.hDC,swatch,id==ShapeFill?app.color:paletteColor(app.color,app.backgroundColor,maskSelected(),app.maskPaintWhite,id==BackgroundColor));Rectangle(d.hDC,swatch.left,swatch.top,swatch.right,swatch.bottom);}
    else if(id==SwapColors){int a=app.u(4);line(d.hDC,cx-a,cy-a,cx+a,cy+a);line(d.hDC,cx+a,cy+a,cx+a,cy);line(d.hDC,cx+a,cy+a,cx,cy+a);line(d.hDC,cx-a,cy+a,cx+a,cy-a);line(d.hDC,cx+a,cy-a,cx,cy-a);}
    else if(id==DefaultColors){RECT back{r.left+app.u(4),r.top+app.u(4),r.right,r.bottom},front{r.left,r.top,r.right-app.u(4),r.bottom-app.u(4)};fillRect(d.hDC,back,RGB(255,255,255));fillRect(d.hDC,front,RGB(0,0,0));Rectangle(d.hDC,front.left,front.top,front.right,front.bottom);}
    else {SetBkMode(d.hDC,TRANSPARENT);SetTextColor(d.hDC,disabled?RGB(93,93,93):text);SelectObject(d.hDC,app.font);auto caption=::text(d.hwndItem);InflateRect(&r,-app.u(3),0);DrawText(d.hDC,caption.c_str(),-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);}
    SelectObject(d.hDC,oldBrush);SelectObject(d.hDC,oldPen);DeleteObject(p);
    if((d.itemState&ODS_FOCUS)&&!(d.itemState&ODS_NOFOCUSRECT)){RECT focus=d.rcItem;InflateRect(&focus,-3,-3);DrawFocusRect(d.hDC,&focus);}
}
static void drawOpacity(HWND w,HDC dc){
    RECT client{},channel{},thumb{};GetClientRect(w,&client);fillRect(dc,client,panel);
    if(brushSliderID(GetDlgCtrlID(w))||typeSliderID(GetDlgCtrlID(w))){
        // Use the logical value, never the native trackbar's cached thumb RECT:
        // TBM_SETPOS(FALSE) need not refresh that rectangle during custom paint.
        auto g=brushSliderGeometry(w);channel={g.left,client.bottom/2-1,g.right+1,client.bottom/2+1};fillRect(dc,channel,RGB(87,87,87));
        fillRect(dc,g.thumb,IsWindowEnabled(w)?RGB(100,165,231):muted);
        if(GetFocus()==w){InflateRect(&client,-1,-1);DrawFocusRect(dc,&client);}return;
    }
    SendMessage(w,TBM_GETCHANNELRECT,0,LPARAM(&channel));SendMessage(w,TBM_GETTHUMBRECT,0,LPARAM(&thumb));
    channel.top=(thumb.top+thumb.bottom)/2-1;channel.bottom=channel.top+2;fillRect(dc,channel,RGB(87,87,87));
    InflateRect(&thumb,-app.u(2),-app.u(3));fillRect(dc,thumb,IsWindowEnabled(w)?RGB(100,165,231):muted);
    if(GetFocus()==w){InflateRect(&client,-1,-1);DrawFocusRect(dc,&client);}
}
// Keep the semantic target of a click which merges/removes a floating row.
// Both native DBLCLK and a second DOWN honor Windows timing/distance settings.
#include "layer_context_ui.h"
static bool openLayerRowEditor(int row,bool thumbnailHit){
    if(app.handleEdit||effectListBusy()||row<0||row>=int(app.rows.size()))return false;
    chooseLayerRow(row);auto layer=app.active();if(!layer)return false;
    if(thumbnailHit&&liveText(*layer))command(EditText);
    else if(thumbnailHit&&layer->adjustment&&layer->adjustment->editable())command(EditAdjustment);
    else beginLayerRename(row);return true;
}
struct MergedLayerClick {std::string document,owner;uint64_t revision;DWORD tick;POINT point;std::optional<EffectKind> effect;bool mask=false,pixels=false;};
static std::optional<MergedLayerClick> mergedLayerClick;
static bool openMergedLayerDouble(POINT point){
    if(!mergedLayerClick)return false;auto clicked=*mergedLayerClick;mergedLayerClick.reset();
    if((GetKeyState(VK_CONTROL)&0x8000)||(GetKeyState(VK_SHIFT)&0x8000)||(GetKeyState(VK_MENU)&0x8000)||app.doc.id!=clicked.document||app.doc.revision!=clicked.revision||DWORD(GetTickCount()-clicked.tick)>GetDoubleClickTime()||std::abs(point.x-clicked.point.x)>std::max(1,GetSystemMetrics(SM_CXDOUBLECLK)/2)||std::abs(point.y-clicked.point.y)>std::max(1,GetSystemMetrics(SM_CYDOUBLECLK)/2))return false;
    for(int row=0;row<int(app.rows.size());++row)if(app.doc.layers[app.rows[row].index].id==clicked.owner){
        if(clicked.effect){selectListEffect(row,*clicked.effect,true);return true;}
        if(clicked.mask){chooseLayerRow(row);command(SelectMask);return true;}return openLayerRowEditor(row,clicked.pixels);
    }return false;
}
static std::wstring layerTooltip(POINT point){
    auto hit=SendMessage(app.list,LB_ITEMFROMPOINT,0,MAKELPARAM(point.x,point.y));int row=HIWORD(hit)?-1:layerListRow(LOWORD(hit));
    if(row<0||row>=int(app.rows.size()))return tr(L"Layers: select an image, mask or effect.");const auto& entry=app.rows[row];const auto& layer=app.doc.layers[entry.index];
    if(app.handleEdit)return tr(pendingTransformHint());
    if(effectListRow(LOWORD(hit)))return tr(L"Effect: click selects; double-click edits. Alt-drag copies this effect.");
    if(point.x<app.u(29))return tr(L"Click to show or hide. Drag across eyes to toggle several layers.");
    int indent=std::min(entry.depth,4)*10,mx=maskThumbnailLeft(layer,entry.depth),px=app.u(32+indent);auto rect=layerListBodyRect(app.list,row);int y=point.y-rect.top;
    if(layer.mask&&point.x>=mx&&point.x<mx+app.u(32)&&y>=app.u(10)&&y<app.u(50))return tr(L"Mask: Alt-click to view; Alt-drag to copy. Shift-click toggles. Ctrl-click loads selection. Click the chain to link or unlink.");
    if(layer.mask&&!layer.isGroup&&!layer.adjustment&&point.x>=app.u(88+indent)&&point.x<mx&&y>=app.u(10)&&y<app.u(50))return tr(L"Click the chain to link or unlink the layer and mask.");
    if(layer.isGroup)return tr(L"Folder: double-click its name to rename; click the arrow to expand or collapse.");
    if(layer.adjustment&&layer.adjustment->editable()&&point.x>=px&&point.x<app.u(88+indent)&&y>=app.u(8)&&y<app.u(52))return tr(L"Adjustment thumbnail: double-click to edit settings.");
    if(liveText(layer))return tr(L"Text thumbnail: double-click to edit text; double-click its name to rename.");
    return tr(L"Image layer: click selects; double-click renames.");
}
static LRESULT CALLBACK controlProc(HWND w,UINT m,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR){
    try {
    if(typeControlMessage(w,m,wp,lp))return 0;
    int id=GetDlgCtrlID(w);
    if(id==BrushSizeSlider&&retouchTool()&&(retouch||retouchTaskStop)&&(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK||m==WM_KEYDOWN))return 0;
    if(brushSliderMessage(w,m,wp,lp))return 0;
    if(shapeControlMessage(w,m,wp,lp)||retouchControlMessage(w,m,wp,lp))return 0;
    if(id==Opacity||brushSliderID(id)||typeSliderID(id)||id==ShapeParameterSlider||id==RetouchHardnessSlider||id==RetouchOpacitySlider||id==RetouchRadiusSlider){
        // Custom draw alone is too late: the native trackbar can erase white
        // before CDDS_PREPAINT. Retain the previous frame until fully painted.
        if(m==WM_ERASEBKGND)return 1;
        if(m==WM_PRINTCLIENT){drawOpacity(w,HDC(wp));return 0;}
        if(m==WM_PAINT){
            PAINTSTRUCT paint{};HDC dc=BeginPaint(w,&paint);RECT client{};GetClientRect(w,&client);
            if(dc&&client.right>0&&client.bottom>0){
                HDC memory=CreateCompatibleDC(dc);HBITMAP bitmap=memory?CreateCompatibleBitmap(dc,client.right,client.bottom):nullptr;
                HGDIOBJ old=bitmap?SelectObject(memory,bitmap):nullptr;drawOpacity(w,bitmap?memory:dc);
                if(bitmap){BitBlt(dc,0,0,client.right,client.bottom,memory,0,0,SRCCOPY);SelectObject(memory,old);DeleteObject(bitmap);}if(memory)DeleteDC(memory);
            }
            EndPaint(w,&paint);return 0;
        }
    }
    // Cover the whole context gesture. Blocking DOWN alone leaves UP free to
    // enter the ordinary layer menu and silently merge the floating draft.
    if(id==LayerList&&app.handleEdit&&(m==WM_RBUTTONDOWN||m==WM_RBUTTONUP||m==WM_RBUTTONDBLCLK||m==WM_CONTEXTMENU)){
        mergedLayerClick.reset();SetFocus(app.canvas);app.notice=pendingTransformHint();title();return 0;
    }
    if(app.handleEdit&&(id==Opacity||id==BlendSelect)&&(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK||m==WM_KEYDOWN))return 0;
    if(id==LayerList&&app.handleEdit&&(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK||m==WM_RBUTTONDOWN)){
        auto pendingHit=SendMessage(w,LB_ITEMFROMPOINT,0,lp);int pendingRow=HIWORD(pendingHit)?-1:layerListRow(LOWORD(pendingHit));
        if(pendingRow>=0){const auto& entry=app.rows[pendingRow];const auto& layer=app.doc.layers[entry.index];int x=GET_X_LPARAM(lp);bool control=(GetKeyState(VK_CONTROL)&0x8000)!=0,shift=(GetKeyState(VK_SHIFT)&0x8000)!=0;
            int px=app.u(32+std::min(entry.depth,4)*10),mx=maskThumbnailLeft(layer,entry.depth);auto rect=layerListBodyRect(w,pendingRow);int y=GET_Y_LPARAM(lp)-rect.top;
            bool sourceHit=y>=app.u(8)&&y<app.u(52)&&(x>=px&&x<px+app.u(56)||layer.mask&&x>=mx&&x<mx+app.u(32));
            bool maskHit=layer.mask&&x>=mx&&x<mx+app.u(32)&&y>=app.u(10)&&y<app.u(50);
            bool own=layer.id==app.active()->id&&app.selection.ids.size()<=1&&(maskSelected()?maskHit:!maskHit);
            if(effectListRow(LOWORD(pendingHit))||x<app.u(29)||((control||shift)&&sourceHit)||own&&!control&&!shift){
                SetFocus(app.canvas);app.notice=pendingTransformHint();title();return 0;
            }
        }
    }
    if(id==LayerList&&(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK)&&openMergedLayerDouble({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)}))return 0;
    if(id==LayerList&&mergedLayerClick&&(m==WM_RBUTTONDOWN||m==WM_MBUTTONDOWN||m==WM_KEYDOWN||m==WM_MOUSEWHEEL||m==WM_VSCROLL||m==WM_CANCELMODE||m==WM_KILLFOCUS))mergedLayerClick.reset();
    if(id==LayerList&&app.handleEdit&&app.handleEdit->floating&&(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK||m==WM_RBUTTONDOWN)){
        auto hit=SendMessage(w,LB_ITEMFROMPOINT,0,lp);int row=HIWORD(hit)?-1:layerListRow(LOWORD(hit));
        bool mask=false,pixels=false;auto effect=!HIWORD(hit)&&effectListRow(LOWORD(hit))?app.listItems[LOWORD(hit)].effect:std::optional<EffectKind>{};std::string owner;DWORD tick=GetTickCount();
        if(row>=0){const auto& entry=app.rows[row];const auto& layer=app.doc.layers[entry.index];owner=layer.id;int x=GET_X_LPARAM(lp),mx=maskThumbnailLeft(layer,entry.depth),px=app.u(32+std::min(entry.depth,4)*10);auto rect=layerListBodyRect(w,row);int y=GET_Y_LPARAM(lp)-rect.top;mask=layer.mask&&x>=mx&&x<mx+app.u(32)&&y>=app.u(10)&&y<app.u(50);pixels=!layer.isGroup&&x>=px&&x<px+app.u(56)&&y>=app.u(8)&&y<app.u(52);}
        if(!finishGradient())return 0;
        if(row>=0)chooseLayerRow(row,(GetKeyState(VK_CONTROL)&0x8000)!=0,(GetKeyState(VK_SHIFT)&0x8000)!=0);else finishHandleEdit();
        if(mask)command(SelectMask);
        if(effect)for(int i=0;i<int(app.rows.size());++i)if(app.doc.layers[app.rows[i].index].id==owner){selectListEffect(i,*effect,m==WM_LBUTTONDBLCLK);break;}
        SetFocus(w);
        if(!owner.empty()&&m==WM_LBUTTONDOWN&&!(GetKeyState(VK_CONTROL)&0x8000)&&!(GetKeyState(VK_SHIFT)&0x8000)&&!(GetKeyState(VK_MENU)&0x8000))mergedLayerClick=MergedLayerClick{app.doc.id,owner,app.doc.revision,tick,{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},effect,mask,pixels};
        return 0;
    }
    if(id==LayerList&&layerContextMessage(w,m,wp,lp))return 0;
    if((id==LayerList||id==Opacity||id==BlendSelect)&&(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK||m==WM_RBUTTONDOWN||m==WM_KEYDOWN)){if(!finishGradient())return 0;finishHandleEdit();}
    if(id==AddLayerMask&&m==WM_LBUTTONDOWN&&(GetKeyState(VK_MENU)&0x8000))suppressAltMenu=true;
    if(id==LayerList){
        if(m==WM_ERASEBKGND)return 1;
        if(m==WM_PAINT){
            PAINTSTRUCT paint{};HDC dc=BeginPaint(w,&paint);RECT client{};GetClientRect(w,&client);
            if(dc&&client.right>0&&client.bottom>0){
                HDC memory=CreateCompatibleDC(dc);HBITMAP bitmap=memory?CreateCompatibleBitmap(dc,client.right,client.bottom):nullptr;
                HDC target=bitmap?memory:dc;HGDIOBJ old=bitmap?SelectObject(memory,bitmap):nullptr;
                fillRect(target,client,field);DefSubclassProc(w,WM_PRINTCLIENT,WPARAM(target),PRF_CLIENT);
                drawLayerDrop(w,target);drawMaskDrop(w,target);drawEffectDrop(w,target);
                if(bitmap){BitBlt(dc,0,0,client.right,client.bottom,memory,0,0,SRCCOPY);SelectObject(memory,old);DeleteObject(bitmap);}
                if(memory)DeleteDC(memory);
            }
            EndPaint(w,&paint);return 0;
        }
        if(effectListMessage(w,m,wp,lp))return m==WM_SETCURSOR?TRUE:0;
        if(maskDrag.pending){
            if(m==WM_MOUSEMOVE){moveMaskDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(m==WM_LBUTTONUP){endMaskDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
            if(m==WM_CAPTURECHANGED||m==WM_CANCELMODE||m==WM_KILLFOCUS){cancelMaskDrag();return 0;}
            if(m==WM_TIMER&&wp==95){scrollMaskDrag();return 0;}
            if(m==WM_KEYDOWN&&wp==VK_ESCAPE){cancelMaskDrag();return 0;}
            if(m==WM_SETCURSOR){SetCursor(LoadCursor(nullptr,!maskDrag.active?IDC_ARROW:maskDrag.target.empty()?IDC_NO:IDC_CROSS));return TRUE;}
        }
        if(app.visibilityBefore){
            if(m==WM_MOUSEMOVE){app.swipePoint={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};auto hit=SendMessage(w,LB_ITEMFROMPOINT,0,lp);if(!HIWORD(hit)&&!effectListRow(LOWORD(hit)))swipeVisibilityRow(layerListRow(LOWORD(hit)));return 0;}
            if(m==WM_TIMER&&wp==94){RECT r;GetClientRect(w,&r);if(app.swipePoint.y<0||app.swipePoint.y>=r.bottom){int top=int(SendMessage(w,LB_GETTOPINDEX,0,0));SendMessage(w,LB_SETTOPINDEX,std::max(0,top+(app.swipePoint.y<0?-1:1)),0);auto hit=SendMessage(w,LB_ITEMFROMPOINT,0,MAKELPARAM(app.u(15),app.swipePoint.y<0?0:r.bottom-1));if(!effectListRow(LOWORD(hit)))swipeVisibilityRow(layerListRow(LOWORD(hit)));}return 0;}
            if(m==WM_LBUTTONUP||m==WM_CAPTURECHANGED||m==WM_CANCELMODE||m==WM_KILLFOCUS){finishVisibility();return 0;}
        }
        if((m==WM_PAINT||m==WM_PRINTCLIENT)&&layerDrag.active){auto result=DefSubclassProc(w,m,wp,lp);drawLayerDrop(w,m==WM_PRINTCLIENT?HDC(wp):nullptr);return result;}
        if(m==WM_MOUSEMOVE&&layerDrag.pending){moveLayerDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
        if(m==WM_LBUTTONUP&&layerDrag.pending){endLayerDrag({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});return 0;}
        if((m==WM_CAPTURECHANGED||m==WM_CANCELMODE||m==WM_KILLFOCUS)&&layerDrag.pending){cancelLayerDrag();return 0;}
        if(m==WM_TIMER&&wp==93){scrollLayerDrag();return 0;}
        if(m==WM_SETCURSOR&&layerDrag.active){SetCursor(LoadCursor(nullptr,layerDrag.target?(layerDrag.copying?IDC_CROSS:IDC_SIZEALL):IDC_NO));return TRUE;}
        if(m==WM_KEYDOWN&&wp==VK_ESCAPE&&layerDrag.pending){cancelLayerDrag();return 0;}
    }
    if(id==LayerList&&m==WM_RBUTTONDOWN){auto hit=SendMessage(w,LB_ITEMFROMPOINT,0,lp);if(!HIWORD(hit)){SetFocus(w);chooseLayerRow(layerListRow(LOWORD(hit)),false,false,true);}return 0;}
    if(id==LayerList&&m==WM_KEYDOWN){
        bool control=(GetKeyState(VK_CONTROL)&0x8000)!=0,shift=(GetKeyState(VK_SHIFT)&0x8000)!=0;
        int row=layerListRow(int(SendMessage(w,LB_GETCURSEL,0,0)));
        if(control&&wp=='A'){cancelBlend();finishOpacity();finishDrag();selectAllLayerRows(app.doc,app.selection,app.rows);app.maskTarget.clear();app.effectSelection.reset();sync();return 0;}
        if(control&&wp==VK_SPACE){chooseLayerRow(row,true);return 0;}
        if(wp==VK_ESCAPE&&multipleLayers()){for(int i=0;i<int(app.rows.size());++i)if(app.rows[i].index==app.doc.active){chooseLayerRow(i);break;}return 0;}
        if(wp==VK_UP||wp==VK_DOWN||wp==VK_HOME||wp==VK_END){
            int next=wp==VK_HOME?0:wp==VK_END?int(app.rows.size())-1:row+(wp==VK_UP?-1:1);
            if(!app.rows.empty()){next=std::clamp(next,0,int(app.rows.size())-1);
                if(control&&!shift){app.effectSelection.reset();SendMessage(w,LB_SETCURSEL,layerListItem(next),0);InvalidateRect(w,nullptr,FALSE);}
                else chooseLayerRow(next,control,shift);
            }return 0;
        }
    }
    if(id==PanelDivider){
        if(m==WM_SETCURSOR){SetCursor(LoadCursor(nullptr,IDC_SIZEWE));return TRUE;}
        if(m==WM_LBUTTONDOWN){finishDrag();finishOpacity();app.resizingPanel=true;app.resizeWidth=app.panelWidth;app.resizeStart={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ClientToScreen(w,&app.resizeStart);SetCapture(w);return 0;}
        if(m==WM_MOUSEMOVE&&app.resizingPanel){POINT now={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ClientToScreen(w,&now);app.panelWidth=std::clamp(app.resizeWidth-int((now.x-app.resizeStart.x)/app.dpi),202,352);layout();return 0;}
        if((m==WM_LBUTTONUP||m==WM_CAPTURECHANGED)&&app.resizingPanel){app.resizingPanel=false;if(GetCapture()==w)ReleaseCapture();saveWidth();return 0;}
    }
    if(id==LayerList&&(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK||m==WM_RBUTTONUP)){
        auto hit=SendMessage(w,LB_ITEMFROMPOINT,0,lp);if(!HIWORD(hit)){
            int row=layerListRow(LOWORD(hit));if(row<0)return 0;if(m==WM_LBUTTONDOWN&&GET_X_LPARAM(lp)<app.u(29)){app.swipePoint={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};beginVisibility(row);return 0;}bool folder=row<int(app.rows.size())&&app.doc.layers[app.rows[row].index].isGroup;
            if(m==WM_LBUTTONDOWN&&row<int(app.rows.size())){const auto& e=app.rows[row];const auto& layer=app.doc.layers[e.index];int indent=std::min(e.depth,4)*10,mx=maskThumbnailLeft(layer,e.depth),px=app.u(32+indent),x=GET_X_LPARAM(lp);RECT bounds=layerListBodyRect(w,row);int y=GET_Y_LPARAM(lp)-bounds.top;
                bool maskHit=layer.mask&&x>=mx&&x<mx+app.u(32)&&y>=app.u(10)&&y<app.u(50),pixelHit=!folder&&x>=px&&x<px+app.u(56)&&y>=app.u(8)&&y<app.u(52);
                if((GetKeyState(VK_CONTROL)&0x8000)&&(maskHit||pixelHit)){auto mode=(GetKeyState(VK_MENU)&0x8000)?PixelSelectionMode::Subtract:(GetKeyState(VK_SHIFT)&0x8000)?PixelSelectionMode::Add:PixelSelectionMode::Replace;loadSourceSelection(e.index,maskHit,mode);return 0;}
                if(layer.mask&&!folder&&!layer.adjustment&&x>=app.u(88+indent)&&x<mx&&y>=app.u(10)&&y<app.u(50)){SetFocus(w);toggleRowMaskLink(layer.id);return 0;}
                if(maskHit&&(GetKeyState(VK_MENU)&0x8000)){SetFocus(w);beginMaskDrag(row,{x,GET_Y_LPARAM(lp)});return 0;}
                if(maskHit){SetFocus(w);SendMessage(w,LB_SETCURSEL,layerListItem(row),0);SendMessage(app.window,WM_COMMAND,MAKEWPARAM(LayerList,LBN_SELCHANGE),LPARAM(w));command(SelectMask);if(GetKeyState(VK_SHIFT)&0x8000)command(ToggleMask);return 0;}}
            if(m==WM_LBUTTONDBLCLK&&row<int(app.rows.size())){const auto& e=app.rows[row];const auto& l=app.doc.layers[e.index];int x=GET_X_LPARAM(lp);if(l.mask&&x>=app.u(88+std::min(e.depth,4)*10)&&x<maskThumbnailLeft(l,e.depth)+app.u(32))return 0;}
            RECT rowRect=layerListBodyRect(w,row);
            if(m==WM_LBUTTONDOWN&&(GetKeyState(VK_MENU)&0x8000)&&!(GetKeyState(VK_CONTROL)&0x8000)&&GET_Y_LPARAM(lp)>=rowRect.bottom-app.u(10)&&canToggleClipping(app.doc,app.rows[row].index)){
                SetFocus(w);SendMessage(w,LB_SETCURSEL,layerListItem(row),0);SendMessage(app.window,WM_COMMAND,MAKEWPARAM(LayerList,LBN_SELCHANGE),LPARAM(w));command(ToggleClipping);return 0;
            }
            int arrowLeft=folder?app.u(29+std::min(app.rows[row].depth,4)*10):0;
            // The first DOWN already toggled the arrow/eye. The second click
            // must not also trigger the folder body's double-click action.
            if(m==WM_LBUTTONDBLCLK&&(GET_X_LPARAM(lp)<app.u(29)||folder&&GET_X_LPARAM(lp)>=arrowLeft&&GET_X_LPARAM(lp)<arrowLeft+app.u(20)))return 0;
            if(folder&&m==WM_LBUTTONDOWN&&GET_X_LPARAM(lp)>=arrowLeft&&GET_X_LPARAM(lp)<arrowLeft+app.u(20)){
                SetFocus(w);SendMessage(w,LB_SETCURSEL,layerListItem(row),0);SendMessage(app.window,WM_COMMAND,MAKEWPARAM(LayerList,LBN_SELCHANGE),LPARAM(w));command(ToggleGroup);return 0;
            }
            if(m!=WM_LBUTTONDOWN){
                SetFocus(w);chooseLayerRow(row,false,false,m==WM_RBUTTONUP);
                if(m==WM_LBUTTONDBLCLK){int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp)-rowRect.top,indent=std::min(app.rows[row].depth,4)*10;openLayerRowEditor(row,x>=app.u(32+indent)&&x<app.u(88+indent)&&y>=app.u(8)&&y<app.u(52));}
                return 0;
            }
            if(m==WM_LBUTTONDOWN){SetFocus(w);beginLayerDrag(row,{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},(GetKeyState(VK_CONTROL)&0x8000)!=0,(GetKeyState(VK_SHIFT)&0x8000)!=0);return 0;}
        }
    }
    if(m==WM_MOUSEMOVE&&app.hover!=w){auto old=app.hover;app.hover=w;if(old)InvalidateRect(old,nullptr,FALSE);InvalidateRect(w,nullptr,FALSE);TRACKMOUSEEVENT track={sizeof(track),TME_LEAVE,w,0};TrackMouseEvent(&track);}
    if(m==WM_MOUSELEAVE&&app.hover==w){app.hover=nullptr;InvalidateRect(w,nullptr,FALSE);}
    }catch(const std::exception& e){error(e);}
    return DefSubclassProc(w,m,wp,lp);
}
}
static void themeControl(HWND h){SetWindowTheme(h,L"",L"");SetWindowSubclass(h,chrome::controlProc,1,0);darkcombo::attach(h);}
static void updateTooltips(){
    if(!app.tooltip)return;
    for(auto h:app.children){wchar_t cls[24];GetClassName(h,cls,24);if(_wcsicmp(cls,L"BUTTON")!=0&&GetDlgCtrlID(h)!=1000&&GetDlgCtrlID(h)!=LayerList&&GetDlgCtrlID(h)!=Name&&GetDlgCtrlID(h)!=NavigationZoom&&GetDlgCtrlID(h)!=NavigationUnit&&!retouchHelp(GetDlgCtrlID(h))&&GetDlgCtrlID(h)!=ShapeMode&&GetDlgCtrlID(h)!=ShapeParameter&&GetDlgCtrlID(h)!=ShapeParameterSlider)continue;
        TOOLINFO ti={sizeof(ti)};ti.uFlags=TTF_IDISHWND|TTF_SUBCLASS;ti.hwnd=app.window;ti.uId=UINT_PTR(h);ti.lpszText=LPSTR_TEXTCALLBACK;
        SendMessage(app.tooltip,TTM_ADDTOOL,0,LPARAM(&ti));
    }
}
static void refreshTools(){
    refreshHandleControls();
    bool brushParameters=app.tool==BrushTool||app.tool==EraseTool;
    bool cloning=app.tool==CloneTool,gradientTool=app.tool==GradientTool,move=app.tool==MoveTool,picking=app.tool==EyedropperTool,cropping=app.tool==CropTool,selecting=pixelSelectionTool();
    for(int id:{BrushSizeSlider,BrushHardnessSlider,BrushOpacitySlider,BrushSmoothingSlider}){
        bool shown=brushParameters||(cloning&&id!=BrushSmoothingSlider)||(retouchTool()&&id==BrushSizeSlider);
        if(bool(GetWindowLongPtr(ctl(id),GWL_STYLE)&WS_VISIBLE)!=shown)ShowWindow(ctl(id),shown?SW_SHOW:SW_HIDE);
    }
    for(int id:std::initializer_list<int>{1006,PosX,1007,PosY,1008,SizeW,1009,SizeH,1010,Angle,Apply,TransformScale,TransformScaleLabel})ShowWindow(ctl(id),move?SW_SHOW:SW_HIDE);
    for(int id:std::initializer_list<int>{1001,BrushSize,1011,BrushOpacity,1013,BrushSmoothing,1014,BrushHardness,NewPaintLayer,1002}){
        bool paintOnly=id==1013||id==BrushSmoothing||id==NewPaintLayer||id==1002;
        bool shown=!(app.tool==TypeTool||navigationTool()||app.tool==ShapeTool||gradientTool||move||picking||cropping||selecting)&&!(paintOnly&&(cloning||retouchTool()))&&!(id==1002&&brushParameters)&&!(id==NewPaintLayer&&brushParameters&&maskSelected());
        // Never briefly show ordinary paint controls over a retouch slider.
        // Refreshing after every stroke used to show them, then hide them again.
        if(bool(GetWindowLongPtr(ctl(id),GWL_STYLE)&WS_VISIBLE)!=shown)ShowWindow(ctl(id),shown?SW_SHOW:SW_HIDE);
    }
    bool maskPicker=brushParameters&&maskSelected();auto picker=ctl(MaskPaintPicker);
    if(bool(GetWindowLongPtr(picker,GWL_STYLE)&WS_VISIBLE)!=maskPicker)ShowWindow(picker,maskPicker?SW_SHOW:SW_HIDE);
    if(maskPicker){wchar_t first[128]{};if(SendMessage(picker,CB_GETCOUNT,0,0)!=2||SendMessage(picker,CB_GETLBTEXT,0,LPARAM(first))==CB_ERR||std::wstring(first)!=tr(L"Black · Hide")){bool updating=app.updating;app.updating=true;SendMessage(picker,CB_RESETCONTENT,0,0);SendMessage(picker,CB_ADDSTRING,0,LPARAM(tr(L"Black · Hide")));SendMessage(picker,CB_ADDSTRING,0,LPARAM(tr(L"White · Reveal")));app.updating=updating;}int selected=app.maskPaintWhite?1:0;if(SendMessage(picker,CB_GETCURSEL,0,0)!=selected)SendMessage(picker,CB_SETCURSEL,selected,0);}
    for(int id:std::initializer_list<int>{ToggleSampleRing,1012})ShowWindow(ctl(id),picking?SW_SHOW:SW_HIDE);
    set(ToggleSampleRing,std::wstring(app.showsSampleRing?L"✓ ":L"□ ")+tr(L"Sample Ring"));CheckMenuItem(editorMenu(),ToggleSampleRing,MF_BYCOMMAND|(app.showsSampleRing?MF_CHECKED:MF_UNCHECKED));
    for(int id:{NavigationZoom,NavigationUnit})ShowWindow(ctl(id),app.tool==ZoomTool?SW_SHOW:SW_HIDE);ShowWindow(ctl(NavigationHelp),navigationTool()?SW_SHOW:SW_HIDE);set(NavigationHelp,tr(app.tool==HandTool?L"Drag to pan. Space temporarily pans with any tool.":L"Click to zoom in; Alt-click out; drag left or right to zoom."));refreshNavigation();
    setIfChanged(1005,tr(app.tool==TypeTool?L"Type":app.tool==HandTool?L"Pan":app.tool==ZoomTool?L"Zoom":app.tool==ShapeTool?L"Shape":move?(maskIndependent()?L"Move mask":L"Move"):cloning?L"Clone Stamp":app.tool==HealingTool?L"Spot Healing":app.tool==SmearTool?L"Smear":gradientTool?L"Gradient":picking?L"Eyedropper":cropping?L"Crop":selecting?(app.tool==WandTool?L"Magic":app.tool==LassoTool?L"Lasso":L"Marquee"):app.tool==EraseTool?L"Eraser":L"Brush"));
    for(int id:{MoveTool,BrushTool,EraseTool,EyedropperTool,CropTool,MarqueeTool,LassoTool,WandTool,GradientTool,CloneTool,HealingTool,SmearTool,ShapeTool,TypeTool,HandTool,ZoomTool})InvalidateRect(ctl(id),nullptr,FALSE);
    if(maskSelected()){auto label=std::wstring(tr(L"Black hides; white reveals. Click a swatch to choose."));auto chord=shortcutLabel(shortcutChord(*shortcutDefinition(SwapColors),app.shortcuts));if(!chord.empty())label+=L" ("+chord+L")";set(1002,label);}else set(1002,tr(L"Paint on a new layer to keep the photo."));for(int id:{Color,BackgroundColor})InvalidateRect(ctl(id),nullptr,FALSE);
    refreshTypeControls();refreshShapeControls();refreshRetouchControls();refreshCloneControls();refreshGradientControls();refreshCrop();refreshMarquee();refreshWand();layout();chrome::pruneThumbnails();
    hideWorkspaceChrome();refreshBrushPointer();refreshLayerFooter();refreshTransformPermissions();
}
