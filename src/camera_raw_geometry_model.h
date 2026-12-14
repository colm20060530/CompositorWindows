// MIT: translated from Compositor1.4.6 Document/CameraRawGeometryCalibration.swift.
// Included inside namespace comp by camera_raw_ops.h.
struct CameraRawGeometryGuide {
    double x0=0,y0=0,x1=0,y1=0;
    bool operator==(const CameraRawGeometryGuide& g)const{return x0==g.x0&&y0==g.y0&&x1==g.x1&&y1==g.y1;}
    double length()const{return std::hypot(x1-x0,y1-y0);}
};
struct CameraRawGeometry {
    std::array<double,7> values{}; // vertical, horizontal, rotate, aspect, scale, offset X/Y
    bool guided=false,rectilinear=false,crop=false,enabled=true;
    std::vector<CameraRawGeometryGuide> guides;
    std::pair<double,double> limits(int i)const{return i==2?std::pair<double,double>{-45,45}:std::pair<double,double>{-100,100};}
    bool valid()const{for(int i=0;i<7;++i){auto b=limits(i);if(!std::isfinite(values[size_t(i)])||values[size_t(i)]<b.first||values[size_t(i)]>b.second)return false;}for(auto& g:guides)for(double v:{g.x0,g.y0,g.x1,g.y1})if(!std::isfinite(v)||v<0||v>1)return false;return true;}
    bool identity()const{return !enabled||std::all_of(values.begin(),values.end(),[](double v){return v==0;})&&(!guided||std::none_of(guides.begin(),guides.end(),[](const auto& g){return g.length()>.01;}));}
    bool operator==(const CameraRawGeometry& s)const{return values==s.values&&guided==s.guided&&rectilinear==s.rectilinear&&crop==s.crop&&enabled==s.enabled&&guides==s.guides;}
    std::array<double,3> corrections()const{
        std::array<double,3> out{{values[0],values[1],values[2]}};
        std::vector<CameraRawGeometryGuide> lines;for(auto& g:guides)if(g.length()>.01)lines.push_back(g);
        if(!guided||lines.empty())return out;
        auto angle=[](const auto& g){return std::atan2(g.y1-g.y0,g.x1-g.x0)*180/3.141592653589793;};
        double rotate=-angle(lines[0]);if(rotate>45)rotate-=90;else if(rotate< -45)rotate+=90;out[2]+=rotate;
        if(lines.size()>1){double a=angle(lines[1]);out[std::abs(a)>45?0:1]+=a>0?25:-25;}return out;
    }
    // Source corner order TL, TR, BR, BL. Core Image y increases upward.
    std::array<std::array<double,2>,4> corners(double w,double h)const{
        auto c=corrections();double strength=rectilinear?.55:1,v=c[0]/100*w*.18*strength,hz=c[1]/100*h*.18*strength;
        double aspect=1+values[3]/200,zoom=1+values[4]/100,sx=values[5]/100*w*.15,sy=values[6]/100*h*.15,cx=w/2+sx,cy=h/2+sy;
        std::array<std::array<double,2>,4> points{{{{-v+sx,h+sy}},{{w+v+sx,h+sy}},{{w+hz+sx,-sy}},{{-hz+sx,-sy}}}};
        double a=c[2]*3.141592653589793/180,co=std::cos(a),si=std::sin(a);
        for(auto& p:points){double x=p[0]-cx,y=p[1]-cy;p={{cx+(x*co-y*si)*aspect*zoom,cy+(x*si+y*co)/aspect*zoom}};}return points;
    }
};
