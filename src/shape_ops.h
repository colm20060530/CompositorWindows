#pragma once
#include "layer_groups.h"
namespace comp {
// Translated from ShapeTool.swift, Selection.DragBox and SelectionClipboard
// (Wonder Assembly LLC, MIT). Core Graphics edge coverage is replaced below.
inline bool validShapeStyle(const ShapeStyle& s){
    if(s.kind<ShapeKind::Rectangle||s.kind>ShapeKind::Line||!std::isfinite(s.cornerRadius)||s.cornerRadius<0||s.cornerRadius>5000)return false;
    for(double c:s.color)if(!std::isfinite(c)||c<0||c>1)return false;
    if(s.lineWidth&&(!std::isfinite(*s.lineWidth)||*s.lineWidth<1||*s.lineWidth>5000))return false;
    for(auto p:{s.start,s.end})if(p&&(!std::isfinite(p->x)||!std::isfinite(p->y)||p->x<0||p->x>1||p->y<0||p->y>1))return false;
    return true;
}
inline bool liveShape(const Layer& l){return l.shape&&l.image&&l.image==l.shape->image&&!l.isGroup;}
inline const wchar_t* shapeName(ShapeKind k){return k==ShapeKind::Rectangle?L"Rectangle":k==ShapeKind::Ellipse?L"Ellipse":L"Line";}
inline std::shared_ptr<Image> shapeImage(double width,double height,const ShapeStyle& s,const std::atomic<bool>* cancel=nullptr){
    if(!validShapeStyle(s)||!std::isfinite(width)||!std::isfinite(height)||width<1||height<1||width>MaxSide||height>MaxSide)throw std::runtime_error("Invalid shape size or style.");
    auto image=std::make_shared<Image>(int(width),int(height));double radius=std::min({s.cornerRadius,width/2,height/2}),thickness=s.lineWidth.value_or(1.);
    Pixel opaque{uint8_t(std::lround(s.color[2]*255)),uint8_t(std::lround(s.color[1]*255)),uint8_t(std::lround(s.color[0]*255)),255};
    if(s.kind==ShapeKind::Rectangle&&radius==0){std::fill(image->pixels.begin(),image->pixels.end(),opaque);return image;}
    auto start=s.start.value_or(ShapePoint{std::min(thickness,width)/2/width,std::min(thickness,height)/2/height});
    auto end=s.end.value_or(ShapePoint{1-std::min(thickness,width)/2/width,1-std::min(thickness,height)/2/height});
    double ax=start.x*width,ay=start.y*height,bx=end.x*width,by=end.y*height,dx=bx-ax,dy=by-ay,length=dx*dx+dy*dy;
    auto distance=[&](double x,double y){
        if(s.kind==ShapeKind::Ellipse)return (1-std::hypot((x-width/2)/(width/2),(y-height/2)/(height/2)))*std::min(width,height)/2;
        if(s.kind==ShapeKind::Line){double t=length?std::clamp(((x-ax)*dx+(y-ay)*dy)/length,0.,1.):0;return thickness/2-std::hypot(x-ax-t*dx,y-ay-t*dy);}
        double qx=std::abs(x-width/2)-(width/2-radius),qy=std::abs(y-height/2)-(height/2-radius);
        return radius-std::hypot(std::max(0.,qx),std::max(0.,qy))-std::min(std::max(qx,qy),0.);
    };
    for(int y=0;y<image->height;++y){if(cancel&&cancel->load())throw std::runtime_error("Operation cancelled.");for(int x=0;x<image->width;++x){
        if(s.kind==ShapeKind::Rectangle&&((x>=radius&&x+1<=width-radius)||(y>=radius&&y+1<=height-radius))){image->at(x,y)=opaque;continue;}
        double d=distance(x+.5,y+.5),coverage=d>=1?1.:0.;
        if(d>-1&&d<1){int count=0;for(int sy=0;sy<8;++sy)for(int sx=0;sx<8;++sx)count+=distance(x+(sx+.5)/8,y+(sy+.5)/8)>=0;coverage=count/64.;}
        auto a=uint8_t(std::lround(255*coverage));image->at(x,y)={uint8_t(std::lround(s.color[2]*a)),uint8_t(std::lround(s.color[1]*a)),uint8_t(std::lround(s.color[0]*a)),a};
    }}return image;
}
struct ShapeDraft {
    ShapeKind kind;ShapePoint anchor,pointer,end;double x=0,y=0,width=0,height=0,cornerRadius=0;
    ShapeDraft(ShapeKind k,ShapePoint p,double radius):kind(k),anchor{std::round(p.x),std::round(p.y)},pointer(p),end(anchor),cornerRadius(k==ShapeKind::Rectangle?radius:0){}
    void update(ShapePoint p,bool square,bool centered){
        if(!std::isfinite(p.x)||!std::isfinite(p.y)||std::max(std::abs(p.x),std::abs(p.y))>1000000)throw std::runtime_error("Invalid shape position.");
        pointer=p;end=p;if(kind==ShapeKind::Line&&square){double dx=p.x-anchor.x,dy=p.y-anchor.y,a=std::round(std::atan2(dy,dx)/(.7853981633974483))*.7853981633974483,r=std::hypot(dx,dy);end={anchor.x+std::cos(a)*r,anchor.y+std::sin(a)*r};p=end;}
        double dx=std::round(p.x)-anchor.x,dy=std::round(p.y)-anchor.y;
        if(square&&kind!=ShapeKind::Line){double side=std::max(std::abs(dx),std::abs(dy));dx=dx<0?-side:side;dy=dy<0?-side:side;}
        width=std::abs(dx)*(centered?2:1);height=std::abs(dy)*(centered?2:1);x=centered?anchor.x-std::abs(dx):std::min(anchor.x,anchor.x+dx);y=centered?anchor.y-std::abs(dy):std::min(anchor.y,anchor.y+dy);
    }
};
inline std::optional<Layer> shapeLayer(const ShapeDraft& draft,std::array<double,3> color,double lineWidth,int previewLimit=0){
    double x=draft.x,y=draft.y,w=draft.width,h=draft.height;ShapeStyle style;style.kind=draft.kind;style.color=color;style.cornerRadius=draft.cornerRadius;
    if(draft.kind==ShapeKind::Line){x=std::min(draft.anchor.x,draft.end.x)-lineWidth/2;y=std::min(draft.anchor.y,draft.end.y)-lineWidth/2;w=std::abs(draft.end.x-draft.anchor.x)+lineWidth;h=std::abs(draft.end.y-draft.anchor.y)+lineWidth;style.lineWidth=lineWidth;style.start=ShapePoint{(draft.anchor.x-x)/w,(draft.anchor.y-y)/h};style.end=ShapePoint{(draft.end.x-x)/w,(draft.end.y-y)/h};}
    if(w<1||h<1)return {};double factor=previewLimit?std::min(1.,previewLimit/std::max(w,h)):1.;auto drawStyle=style;drawStyle.cornerRadius*=factor;if(drawStyle.lineWidth)drawStyle.lineWidth=std::max(1.,*drawStyle.lineWidth*factor);
    auto image=shapeImage(std::max(1.,w*factor),std::max(1.,h*factor),drawStyle);Layer layer;layer.id=newID();layer.x=x;layer.y=y;layer.width=previewLimit?std::max(1.,std::floor(w)):image->width;layer.height=previewLimit?std::max(1.,std::floor(h)):image->height;layer.image=image;layer.shape=LayerShape{style,image};return layer;
}
struct ShapePreview {ShapeDraft draft;std::array<double,3> color;double lineWidth;int limit=2048;};
inline bool redrawShape(Layer& l,int previewLimit=0){
    if(!liveShape(l))return false;auto style=l.shape->style;
    if(previewLimit&&(style.kind!=ShapeKind::Rectangle||style.cornerRadius==0))return false;
    double w=std::max(1.,std::round(l.width)),h=std::max(1.,std::round(l.height));if(w==l.image->width&&h==l.image->height)return false;
    double factor=previewLimit?std::min(1.,previewLimit/std::max(w,h)):1.;
    if(!previewLimit&&(w>MaxSide||h>MaxSide||w*h>MaxPixels))return false;
    auto drawStyle=style;drawStyle.cornerRadius*=factor;auto image=shapeImage(std::max(1.,std::round(w*factor)),std::max(1.,std::round(h*factor)),drawStyle);
    if(l.mask&&!l.maskPlacement)l.maskPlacement=static_cast<const Placement&>(l);
    l.image=image;l.shape=LayerShape{style,image};return true;
}
inline void redrawShapes(Document& d){for(auto& l:d.layers){if(l.shape&&!liveShape(l))l.shape.reset();else redrawShape(l);}}
}
