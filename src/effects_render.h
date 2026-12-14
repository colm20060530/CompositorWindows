// Included inside comp after MaskSampler. LayerEffectsRenderer.swift (MIT).
namespace effectrender {
inline std::vector<float> morph(const std::vector<float>& alpha,int w,int h,int reach,bool grow){
    std::vector<float> tmp(alpha.size()),out(alpha.size());
    auto pass=[&](const auto& src,auto& dst,bool vertical){int length=vertical?h:w,count=vertical?w:h;auto at=[&](int line,int x){return vertical?size_t(x)*w+line:size_t(line)*w+x;};
        cameraRawRows(length,count,0,[&](int first,int last){std::vector<int> queue(size_t(length),0);for(int line=first;line<last;++line){int head=0,tail=0,added=-1;for(int x=0;x<length;++x){int right=std::min(length-1,x+reach);while(added<right){int p=++added;float v=src[at(line,p)];while(tail>head&&(grow?src[at(line,queue[tail-1])]<=v:src[at(line,queue[tail-1])]>=v))--tail;queue[tail++]=p;}while(tail>head&&queue[head]<x-reach)++head;dst[at(line,x)]=!grow&&(x<reach||x+reach>=length)?0:src[at(line,queue[head])];}}});};
    pass(alpha,tmp,false);pass(tmp,out,true);return out;
}
inline std::vector<float> coverage(const std::vector<float>& alpha,int w,int h,double dx,double dy,double blur,const std::shared_ptr<Image>& geometry={}){
    struct Plane{std::weak_ptr<Image> geometry;double dx,dy,blur;std::vector<float> values;};static thread_local std::vector<Plane> planes;
    if(geometry)for(auto& p:planes)if(p.geometry.lock()==geometry&&p.dx==dx&&p.dy==dy&&p.blur==blur)return p.values;
    std::vector<float> out(alpha.size());auto remember=[&]{if(!geometry||out.size()>8000000)return;size_t count=out.size();for(auto i=planes.begin();i!=planes.end();)if(i->geometry.expired())i=planes.erase(i);else{count+=i->values.size();++i;}while(!planes.empty()&&(planes.size()>=8||count>8000000)){count-=planes.front().values.size();planes.erase(planes.begin());}planes.push_back({geometry,dx,dy,blur,out});};auto at=[&](int x,int y){return x>=0&&y>=0&&x<w&&y<h?alpha[size_t(y)*w+x]:0.f;};
    cameraRawRows(w,h,0,[&](int first,int last){for(int y=first;y<last;++y)for(int x=0;x<w;++x){double sx=x-dx,sy=y-dy;int ix=int(std::floor(sx)),iy=int(std::floor(sy));double fx=sx-ix,fy=sy-iy;out[size_t(y)*w+x]=float(at(ix,iy)*(1-fx)*(1-fy)+at(ix+1,iy)*fx*(1-fy)+at(ix,iy+1)*(1-fx)*fy+at(ix+1,iy+1)*fx*fy);}});
    if(blur<=0){remember();return out;}spatialblur::Kernel kernel(blur/2);int pad=std::max(kernel.radius,kernel.margin);auto pass=[&](bool vertical){int n=vertical?h:w,count=vertical?w:h;spatialblur::lines(count,0,nullptr,[&](int first,int last){std::vector<float> input(size_t(n+2*pad),0),result,a,b;for(int line=first;line<last;++line){auto index=[&](int x){return vertical?size_t(x)*w+line:size_t(line)*w+x;};for(int x=0;x<n;++x)input[size_t(x+pad)]=out[index(x)];std::fill_n(input.begin(),pad,input[size_t(pad)]);std::fill(input.begin()+n+pad,input.end(),input[size_t(n+pad-1)]);kernel.apply(input,result,a,b);for(int x=0;x<n;++x)out[index(x)]=result[size_t(x+pad)];}});};pass(false);pass(true);remember();return out;
}
inline std::shared_ptr<Image> render(const Layer& l,uint64_t revision){
    validateEffects(l);int m=l.effects->margin(),w=l.image->width+2*m,h=l.image->height+2*m;
    struct Geometry{std::weak_ptr<Image> source;std::weak_ptr<GrayImage> mask;uint64_t imageVersion=0,maskVersion=0,revision=0;bool masked=false;Placement place,maskPlace;int margin=0;std::shared_ptr<Image> shown;std::shared_ptr<std::vector<float>> alpha;};static thread_local Geometry cached;
    bool masked=l.mask&&l.maskEnabled;std::shared_ptr<Image> shown;std::shared_ptr<std::vector<float>> shape;
    if(cached.source.lock()==l.image&&cached.imageVersion==l.image->contentVersion&&cached.revision==revision&&cached.margin==m&&cached.masked==masked&&(!masked||cached.mask.lock()==l.mask&&cached.maskVersion==l.mask->contentVersion&&sameTransform(cached.place,l)&&sameTransform(cached.maskPlace,maskTransform(l)))){shown=cached.shown;shape=cached.alpha;}
    if(!shown){shown=std::make_shared<Image>(w,h);std::optional<MaskSampler> mask;if(masked)mask.emplace(l,revision,std::min(l.width/l.image->width,l.height/l.image->height));double rad=l.rotation*3.141592653589793/180,c=std::cos(rad),s=std::sin(rad);
        cameraRawRows(l.image->width,l.image->height,0,[&](int first,int last){for(int y=first;y<last;++y)for(int x=0;x<l.image->width;++x){auto p=l.image->at(x,y);if(mask){double u=(x+.5)/l.image->width-.5,v=(y+.5)/l.image->height-.5;if(l.flipX)u=-u;if(l.flipY)v=-v;double a=mask->coverage(l.x+l.width/2+c*u*l.width-s*v*l.height,l.y+l.height/2+s*u*l.width+c*v*l.height);for(int k=0;k<4;++k)(&p.b)[k]=roundedByte((&p.b)[k]*a);}shown->at(x+m,y+m)=p;}});
        shape=std::make_shared<std::vector<float>>(shown->pixels.size());for(size_t i=0;i<shape->size();++i)(*shape)[i]=shown->pixels[i].a/255.f;if(shown->pixels.size()<=4000000)cached={l.image,l.mask,l.image->contentVersion,l.mask?l.mask->contentVersion:0,revision,masked,l,maskTransform(l),m,shown,shape};else cached={};
    }
    auto own=shown;const auto& alpha=*shape;auto result=std::make_shared<Image>(w,h);
    auto get=[&](int i)->const LayerEffect*{const auto& v=l.effects->items[i];return v&&v->enabled&&v->opacity>0?&*v:nullptr;};
    auto sourceOver=[](Pixel& dst,Pixel src){if(!src.a)return;if(src.a==255){dst=src;return;}unsigned remainder=255-src.a;for(int k=0;k<4;++k)(&dst.b)[k]=uint8_t((&src.b)[k]+((&dst.b)[k]*remainder+127)/255);};
    auto paint=[&](const LayerEffect& e,const std::vector<float>& a){unsigned colors[]={roundedByte(e.color[2]*255),roundedByte(e.color[1]*255),roundedByte(e.color[0]*255)};cameraRawRows(w,h,0,[&](int first,int last){for(size_t i=size_t(first)*w;i<size_t(last)*w;++i){unsigned opacity=roundedByte(std::clamp(double(a[i])*e.opacity,0.,1.)*255);if(!opacity)continue;Pixel p;for(int k=0;k<3;++k)(&p.b)[k]=uint8_t((colors[k]*opacity+127)/255);p.a=uint8_t(opacity);sourceOver(result->pixels[i],p);}});};
    auto shadow=[&](const LayerEffect& e){double angle=e.angle*3.141592653589793/180;return coverage(alpha,w,h,-std::cos(angle)*e.distance,std::sin(angle)*e.distance,e.blur,shown);};
    if(auto e=get(1))paint(*e,shadow(*e));
    if(auto e=get(4)){auto a=coverage(alpha,w,h,0,0,e->size,shown);for(size_t i=0;i<a.size();++i)a[i]*=1-alpha[i];paint(*e,a);}
    if(auto e=get(0))if(e->size>0&&!e->inside){auto a=morph(alpha,w,h,std::max(1,int(std::lround(e->size))),true);for(size_t i=0;i<a.size();++i)a[i]=std::max(0.f,a[i]-alpha[i]);paint(*e,a);}
    if(get(2)||get(3)||get(5))own=std::make_shared<Image>(*shown);
    auto recolor=[&](const LayerEffect& e,const std::vector<float>* a){cameraRawRows(w,h,0,[&](int first,int last){for(size_t i=size_t(first)*w;i<size_t(last)*w;++i){auto& p=own->pixels[i];double strength=e.opacity*(a?1-std::clamp(double((*a)[i]),0.,1.):1);for(int k=0;k<3;++k)(&p.b)[k]=roundedByte(std::clamp((&p.b)[k]*(1-strength)+e.color[2-k]*p.a*strength,0.,double(p.a)));}});};
    if(auto e=get(2))recolor(*e,nullptr);
    if(auto e=get(5)){auto a=coverage(alpha,w,h,0,0,e->size,shown);recolor(*e,&a);}
    if(auto e=get(3)){auto a=shadow(*e);recolor(*e,&a);}
    cameraRawRows(w,h,0,[&](int first,int last){for(size_t i=size_t(first)*w;i<size_t(last)*w;++i)sourceOver(result->pixels[i],own->pixels[i]);});
    if(auto e=get(0))if(e->size>0&&e->inside){auto a=morph(alpha,w,h,std::max(1,int(std::lround(e->size))),false);for(size_t i=0;i<a.size();++i)a[i]=std::max(0.f,alpha[i]-a[i]);paint(*e,a);}
    return result;
}
struct CacheEntry {std::weak_ptr<Image> image;std::weak_ptr<GrayImage> mask;uint64_t imageVersion=0,maskVersion=0,revision=0;Placement placement,maskPlacement;bool hasMask=false;LayerEffects effects;std::shared_ptr<Image> styled;};
inline Layer prepared(const Layer& source,uint64_t revision){
    // Rendered images are immutable; share completed previews with the UI thread
    // so the first brush dab can reuse the already visible effect result.
    static std::vector<CacheEntry> cache;static std::mutex cacheMutex;Layer l=source;bool hasMask=source.mask&&source.maskEnabled;std::shared_ptr<Image> styled;
    {std::lock_guard<std::mutex> lock(cacheMutex);for(auto& e:cache)if(e.image.lock()==source.image&&e.imageVersion==source.image->contentVersion&&e.revision==revision&&e.hasMask==hasMask&&(!hasMask||e.mask.lock()==source.mask&&e.maskVersion==source.mask->contentVersion&&sameTransform(e.placement,source)&&sameTransform(e.maskPlacement,maskTransform(source)))&&e.effects==*source.effects){styled=e.styled;break;}}
    if(!styled){styled=render(source,revision);std::lock_guard<std::mutex> lock(cacheMutex);size_t bytes=styled->pixels.size()*4;for(auto it=cache.begin();it!=cache.end();)if(it->image.expired())it=cache.erase(it);else{bytes+=it->styled->pixels.size()*4;++it;}while(!cache.empty()&&(cache.size()>=8||bytes>64*1024*1024)){bytes-=cache.front().styled->pixels.size()*4;cache.erase(cache.begin());}if(styled->pixels.size()*4<=64*1024*1024)cache.push_back({source.image,source.mask,source.image->contentVersion,source.mask?source.mask->contentVersion:0,revision,source,maskTransform(source),hasMask,*source.effects,styled});}
    double w=source.width*styled->width/source.image->width,h=source.height*styled->height/source.image->height;l.x=source.x+(source.width-w)/2;l.y=source.y+(source.height-h)/2;l.width=w;l.height=h;l.image=styled;l.mask.reset();l.maskPlacement.reset();l.effects.reset();return l;
}
}
