// PSDVector.swift / PSDReader.swift, Compositor 1.4.6 (Wonder Assembly LLC, MIT).
// Included inside comp::psd. Direct2D replaces Core Graphics rasterization.
// Unlike upstream's byte search, descriptors and path records are bounded.
namespace vectorPSD {
using Value=textPSD::Value;
using Microsoft::WRL::ComPtr;
using Extras=std::map<std::string,Cursor>;
struct Knot {D2D1_POINT_2F incoming,anchor,outgoing;};
struct Subpath {bool closed=true;std::vector<Knot> knots;};
struct Path {std::vector<Subpath> parts;bool supported=true;};
struct Origin {ShapeStyle style;double left=0,top=0,right=0,bottom=0;};
struct Result {std::shared_ptr<Image> image;std::optional<ShapeStyle> style;double x=0,y=0;bool lostStroke=false;};
inline void hr(HRESULT r){if(FAILED(r))throw std::runtime_error("Cannot render PSD vector geometry.");}
inline const Value* find(const Value& v,const std::string& name){
    const Value* found=nullptr;
    auto accept=[&](const Value* p){if(p){if(found)bad();found=p;}};
    if(v.kind==Value::Object)for(const auto& item:v.object){if(item.first==name)accept(&item.second);else accept(find(item.second,name));}
    else if(v.kind==Value::List)for(const auto& item:v.list)accept(find(item,name));
    return found;
}
inline double number(const Value& v,const std::string& name,double fallback){auto p=find(v,name);if(!p)return fallback;if(p->kind!=Value::Number)bad();return p->number;}
inline double pixels(const Value& p){if(p.kind!=Value::Number)bad();if(!p.unit.empty()&&p.unit!="#Pxl")unsupported();return p.number;}
inline Value descriptor(const Extras& extras,const char* key){auto i=extras.find(key);if(i==extras.end())return {};auto c=i->second;if(c.size>8000000)bad();if(std::string(key)=="vogk"&&c.u32()!=1)unsupported();textPSD::Descriptor reader;auto result=reader.object(c);c.padding();return result;}
inline std::optional<std::array<double,3>> rgb(const Value& v){auto r=find(v,"Rd  "),g=find(v,"Grn "),b=find(v,"Bl  ");if(!r&&!g&&!b)return {};if(!r||!g||!b||r->kind!=Value::Number||g->kind!=Value::Number||b->kind!=Value::Number)bad();auto channel=[](double n){return std::clamp(n>1?n/255:n,0.,1.);};return std::array<double,3>{channel(r->number),channel(g->number),channel(b->number)};}
inline Path path(Cursor c,int width,int height,const std::atomic<bool>* cancel){
    if(c.size>8000000||c.u32()!=3)bad();auto flags=c.u32();if(flags&~7u)unsupported();Path p;p.supported=flags==0;unsigned remaining=0;size_t total=0;
    auto point=[&](Cursor& b){double y=double(b.i32())/16777216.*height,x=double(b.i32())/16777216.*width;return D2D1::Point2F(float(x),float(y));};
    while(c.left()>=26){canceled(cancel);auto type=c.u16();auto b=c.take(24);
        if(type==0||type==3){if(remaining)bad();remaining=b.u16();if(!remaining||remaining>32768||++total>32768)bad();auto operation=b.u16();if(operation!=0&&operation!=1)p.supported=false;p.parts.push_back({type==0,{}});}
        else if(type==1||type==2||type==4||type==5){if(!remaining||p.parts.empty()||++total>32768)bad();if(p.parts.back().closed!=(type==1||type==2))bad();auto incoming=point(b),anchor=point(b),outgoing=point(b);p.parts.back().knots.push_back({incoming,anchor,outgoing});--remaining;}
        else if(type==6){if(b.u16()!=0)p.supported=false;}
        else if(type==8){if(b.u16()!=0)p.supported=false;}
        else if(type!=7)unsupported();
    }
    if(remaining||c.left()>3)bad();c.padding();return p;
}
inline ComPtr<ID2D1PathGeometry> geometry(ID2D1Factory* factory,const Path& path){
    ComPtr<ID2D1PathGeometry> g;hr(factory->CreatePathGeometry(&g));ComPtr<ID2D1GeometrySink> sink;hr(g->Open(&sink));sink->SetFillMode(D2D1_FILL_MODE_WINDING);
    for(const auto& part:path.parts){if(part.knots.empty())continue;const auto& k=part.knots;sink->BeginFigure(k[0].anchor,D2D1_FIGURE_BEGIN_FILLED);
        for(size_t i=1;i<k.size();++i)sink->AddBezier(D2D1::BezierSegment(k[i-1].outgoing,k[i].incoming,k[i].anchor));
        // PSD knots carry handles for the closing cubic too. CoreGraphics' bare
        // closeSubpath in the pinned source loses this segment on curved paths.
        if(part.closed)sink->AddBezier(D2D1::BezierSegment(k.back().outgoing,k.front().incoming,k.front().anchor));
        sink->EndFigure(part.closed?D2D1_FIGURE_END_CLOSED:D2D1_FIGURE_END_OPEN);
    }hr(sink->Close());return g;
}
inline std::optional<Origin> origination(const Value& v){
    auto list=find(v,"keyDescriptorList");if(list&&(list->kind!=Value::List||list->list.size()!=1))return {};
    if(number(v,"keyShapeInvalidated",0))return {};auto type=number(v,"keyOriginType",-1);if(type!=1&&type!=2&&type!=5)return {};
    auto box=find(v,"keyOriginShapeBBox");if(!box)return {};Origin o;auto n=[&](const char* key){auto p=find(*box,key);if(!p)bad();return pixels(*p);};o.left=n("Left");o.top=n("Top ");o.right=n("Rght");o.bottom=n("Btom");if(o.right<=o.left||o.bottom<=o.top)bad();o.style.kind=type==5?ShapeKind::Ellipse:ShapeKind::Rectangle;
    if(auto radii=find(v,"keyOriginRRectRadii")){double lo=1e30,hi=0;for(auto key:{"topLeft","topRight","bottomRight","bottomLeft"}){auto p=find(*radii,key);if(!p)bad();double radius=pixels(*p);if(radius<0)bad();lo=std::min(lo,radius);hi=std::max(hi,radius);}if(hi-lo>.5)return {};o.style.cornerRadius=hi;}
    return o;
}
inline std::optional<Origin> rectangle(const Path& path){
    if(!path.supported||path.parts.size()!=1||!path.parts[0].closed||path.parts[0].knots.size()!=4)return {};const auto& k=path.parts[0].knots;Origin o;o.left=o.right=k[0].anchor.x;o.top=o.bottom=k[0].anchor.y;
    for(const auto& n:k){if(std::hypot(n.incoming.x-n.anchor.x,n.incoming.y-n.anchor.y)>.01||std::hypot(n.outgoing.x-n.anchor.x,n.outgoing.y-n.anchor.y)>.01)return {};o.left=std::min(o.left,double(n.anchor.x));o.right=std::max(o.right,double(n.anchor.x));o.top=std::min(o.top,double(n.anchor.y));o.bottom=std::max(o.bottom,double(n.anchor.y));}
    if(o.right-o.left<1||o.bottom-o.top<1)return {};unsigned corners=0;
    for(size_t i=0;i<4;++i){auto a=k[i].anchor,b=k[(i+1)%4].anchor;bool left=std::abs(a.x-o.left)<.01,right=std::abs(a.x-o.right)<.01,top=std::abs(a.y-o.top)<.01,bottom=std::abs(a.y-o.bottom)<.01;if(!(left||right)||!(top||bottom))return {};unsigned bit=1u<<((right?1:0)+(bottom?2:0));if(corners&bit)return {};corners|=bit;if((std::abs(a.x-b.x)<.01)==(std::abs(a.y-b.y)<.01))return {};}
    return o;
}
inline bool strokeSupported(const Value& v){
    auto matches=[&](const char* key,const wchar_t* expected){auto p=find(v,key);return !p||(p->kind==Value::String&&p->string==expected);};auto dash=find(v,"strokeStyleLineDashSet");
    return matches("strokeStyleLineCapType",L"strokeStyleButtCap")&&matches("strokeStyleLineJoinType",L"strokeStyleMiterJoin")&&matches("strokeStyleLineAlignment",L"strokeStyleAlignCenter")&&matches("strokeStyleBlendMode",L"Nrml")&&number(v,"strokeStyleOpacity",100)==100&&(!dash||dash->kind==Value::List&&dash->list.empty());
}
inline std::optional<Result> render(const Extras& extras,int canvasWidth,int canvasHeight,bool cached,uint64_t& budget,const std::atomic<bool>* cancel){
    canceled(cancel);auto fillData=descriptor(extras,"SoCo"),stroke=descriptor(extras,"vstk"),originData=descriptor(extras,"vogk");auto fill=rgb(fillData);bool fillEnabled=number(stroke,"fillEnabled",fill?1:0)!=0,strokeEnabled=number(stroke,"strokeEnabled",0)!=0;double strokeWidth=number(stroke,"strokeStyleLineWidth",1);
    if(auto width=find(stroke,"strokeStyleLineWidth"))strokeWidth=pixels(*width);
    if(strokeWidth<0||strokeWidth>MaxSide)throw std::runtime_error("PSD exceeds the image size or pixel budget.");
    auto mask=extras.find("vmsk");if(mask==extras.end())mask=extras.find("vsms");Path p;if(mask!=extras.end())p=path(mask->second,canvasWidth,canvasHeight,cancel);
    auto origin=origination(originData);if(!origin&&originData.kind==Value::Empty)origin=rectangle(p);
    if(!p.supported)origin.reset();
    // Multiple contours cannot be replaced by a single origin bounding box.
    if(p.parts.size()>1)origin.reset();
    ComPtr<ID2D1Factory> factory;hr(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));auto g=geometry(factory.Get(),p);D2D1_RECT_F bounds{};hr(g->GetBounds(nullptr,&bounds));
    if(origin&&!p.parts.empty()&&(std::abs(bounds.left-origin->left)>1||std::abs(bounds.top-origin->top)>1||std::abs(bounds.right-origin->right)>1||std::abs(bounds.bottom-origin->bottom)>1))origin.reset();
    auto size=[&](double left,double top,double right,double bottom){double x=std::floor(left),y=std::floor(top),w=std::max(1.,std::ceil(right)-x),h=std::max(1.,std::ceil(bottom)-y);if(!std::isfinite(w)||!std::isfinite(h)||std::abs(x)>1000000||std::abs(y)>1000000||w>MaxSide||h>MaxSide||w*h>MaxPixels)throw std::runtime_error("PSD exceeds the image size or pixel budget.");charge(budget,uint64_t(w)*uint64_t(h));return std::array<double,4>{x,y,w,h};};
    if(origin&&fillEnabled&&fill){auto o=*origin;o.style.color=*fill;if(!validShapeStyle(o.style))unsupported();auto box=size(o.left,o.top,o.right,o.bottom);auto image=shapeImage(box[2],box[3],o.style,cancel);canceled(cancel);return Result{image,o.style,box[0],box[1],strokeEnabled};}
    // PSDReader prefers the stored pixels for complex vectors. Never apply the
    // vector a second time: Photoshop's raster cache already includes it.
    if(cached)return {};
    auto strokeColor=rgb(stroke);if(!p.supported||p.parts.empty()||fillEnabled&&!fill||strokeEnabled&&!strokeColor||!fillEnabled&&!strokeEnabled||strokeEnabled&&!strokeSupported(stroke))unsupported();
    double pad=strokeEnabled?std::ceil(strokeWidth/2+1):0;auto box=size(bounds.left-pad,bounds.top-pad,bounds.right+pad,bounds.bottom+pad);int width=int(box[2]),height=int(box[3]);
    struct COMScope{HRESULT r=CoInitializeEx(nullptr,COINIT_MULTITHREADED);~COMScope(){if(SUCCEEDED(r))CoUninitialize();}} com;
    ComPtr<IWICImagingFactory> wic;hr(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));ComPtr<IWICBitmap> bitmap;hr(wic->CreateBitmap(width,height,GUID_WICPixelFormat32bppPBGRA,WICBitmapCacheOnLoad,&bitmap));ComPtr<ID2D1RenderTarget> target;hr(factory->CreateWicBitmapRenderTarget(bitmap.Get(),D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96),&target));
    ComPtr<ID2D1SolidColorBrush> brush;hr(target->CreateSolidColorBrush(D2D1::ColorF(0,1.f),&brush));target->SetTransform(D2D1::Matrix3x2F::Translation(float(-box[0]),float(-box[1])));target->BeginDraw();target->Clear(D2D1::ColorF(0,0.f));
    auto paint=[&](const std::array<double,3>& c){brush->SetColor(D2D1::ColorF(float(c[0]),float(c[1]),float(c[2])));};
    if(fillEnabled&&fill){paint(*fill);target->FillGeometry(g.Get(),brush.Get());}if(strokeEnabled&&strokeColor){paint(*strokeColor);ComPtr<ID2D1StrokeStyle> style;auto props=D2D1::StrokeStyleProperties();props.miterLimit=10;hr(factory->CreateStrokeStyle(props,nullptr,0,&style));target->DrawGeometry(g.Get(),brush.Get(),float(strokeWidth),style.Get());}hr(target->EndDraw());
    auto image=std::make_shared<Image>(width,height);for(int y=0;y<height;++y){canceled(cancel);WICRect row{0,y,width,1};hr(bitmap->CopyPixels(&row,UINT(width*4),UINT(width*4),reinterpret_cast<BYTE*>(image->pixels.data()+size_t(y)*width)));}return Result{image,{},box[0],box[1],false};
}
} // namespace vectorPSD
