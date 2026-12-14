// Windows replacement for CIPerspectiveTransform and the source alpha-bounds fit.
// Pixel centers, premultiplied bilinear sampling; no Apple pixel-parity claim.
namespace rawgeometry {
inline bool inverseMap(const CameraRawGeometry& g,int w,int h,std::array<double,8>& result){
    auto q=g.corners(w,h);double a[8][9]{};const double u[4]={0,1,1,0},v[4]={0,0,1,1};
    for(int i=0;i<4;++i){double x=q[size_t(i)][0]/w,y=1-q[size_t(i)][1]/h;auto r=a[i*2];r[0]=x;r[1]=y;r[2]=1;r[6]=-u[i]*x;r[7]=-u[i]*y;r[8]=u[i];r=a[i*2+1];r[3]=x;r[4]=y;r[5]=1;r[6]=-v[i]*x;r[7]=-v[i]*y;r[8]=v[i];}
    for(int col=0;col<8;++col){int pivot=col;for(int row=col+1;row<8;++row)if(std::abs(a[row][col])>std::abs(a[pivot][col]))pivot=row;if(std::abs(a[pivot][col])<1e-12)return false;for(int j=col;j<9;++j)std::swap(a[col][j],a[pivot][j]);double divisor=a[col][col];for(int j=col;j<9;++j)a[col][j]/=divisor;for(int row=0;row<8;++row)if(row!=col){double f=a[row][col];for(int j=col;j<9;++j)a[row][j]-=f*a[col][j];}}
    for(int i=0;i<8;++i){result[size_t(i)]=a[i][8];if(!std::isfinite(result[size_t(i)]))return false;}return true;
}
inline Pixel sample(const Image& image,double x,double y){
    if(!std::isfinite(x)||!std::isfinite(y)||x<0||y<0||x>=image.width||y>=image.height)return {};
    double px=x-.5,py=y-.5;int ix=int(std::floor(px)),iy=int(std::floor(py));double fx=px-ix,fy=py-iy;Pixel p{};
    auto a=image.at(std::clamp(ix,0,image.width-1),std::clamp(iy,0,image.height-1)),b=image.at(std::clamp(ix+1,0,image.width-1),std::clamp(iy,0,image.height-1)),c=image.at(std::clamp(ix,0,image.width-1),std::clamp(iy+1,0,image.height-1)),d=image.at(std::clamp(ix+1,0,image.width-1),std::clamp(iy+1,0,image.height-1));
    for(int k=0;k<4;++k){double value=((&a.b)[k]*(1-fx)+(&b.b)[k]*fx)*(1-fy)+((&c.b)[k]*(1-fx)+(&d.b)[k]*fx)*fy;int n=int(value);(&p.b)[k]=uint8_t(n+(value-n>=.5));}return p;
}
template<class F>inline void rows(int h,int w,F&& f){cameraRawRows(w,h,0,std::forward<F>(f));}
inline std::shared_ptr<Image> render(const Layer& source,const CameraRawGeometry& g,const std::atomic<bool>* cancel){
    levelsCancelled(cancel);if(g.identity())return source.image;int w=source.image->width,h=source.image->height;auto out=std::make_shared<Image>(w,h);std::array<double,8> m{};if(!inverseMap(g,w,h,m))return out;
    rows(h,w,[&](int first,int last){for(int y=first;y<last;++y){levelsCancelled(cancel);double yy=(y+.5)/h;for(int x=0;x<w;++x){double xx=(x+.5)/w,den=m[6]*xx+m[7]*yy+1;if(std::abs(den)<1e-12)continue;double u=(m[0]*xx+m[1]*yy+m[2])/den,v=(m[3]*xx+m[4]*yy+m[5])/den;out->at(x,y)=sample(*source.image,u*w,v*h);}}});
    if(!g.crop)return out;levelsCancelled(cancel);size_t edges[4]{};brush_alpha_bounds(reinterpret_cast<const uint8_t*>(out->pixels.data()),size_t(w),size_t(h),size_t(w)*4,edges);
    int cw=int(edges[2]-edges[0]),ch=int(edges[3]-edges[1]);if(cw<1||ch<1||cw==w&&ch==h)return out;
    double scale=std::min(double(w)/cw,double(h)/ch),left=(w-cw*scale)/2,top=(h-ch*scale)/2;auto fit=std::make_shared<Image>(w,h);
    rows(h,w,[&](int first,int last){for(int y=first;y<last;++y){levelsCancelled(cancel);double sy=(y+.5-top)/scale;if(sy<0||sy>=ch)continue;for(int x=0;x<w;++x){double sx=(x+.5-left)/scale;if(sx<0||sx>=cw)continue;fit->at(x,y)=out->at(int(edges[0])+std::min(cw-1,int(sx)),int(edges[1])+std::min(ch-1,int(sy)));}}});return fit;
}
}
