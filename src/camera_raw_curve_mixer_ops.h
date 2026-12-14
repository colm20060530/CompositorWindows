#pragma once
// MIT Compositor Document/CameraRawColor.swift. Values and curve points are normalized.
struct CameraRawCurve {
    std::array<double,5> values{}; // Highlights, Lights, Darks, Shadows, Refine Saturation
    std::array<double,3> splits{{25,50,75}};
    std::array<std::vector<CurvePoint>,4> channels{{{{0,0},{1,1}},{{0,0},{1,1}},{{0,0},{1,1}},{{0,0},{1,1}}}};
    bool enabled=true;
    bool valid()const{for(auto v:values)if(!std::isfinite(v)||v<-100||v>100)return false;if(!std::isfinite(splits[0])||!std::isfinite(splits[1])||!std::isfinite(splits[2])||splits[0]<5||splits[0]>90||splits[1]<splits[0]+2||splits[1]>95||splits[2]<splits[1]+2||splits[2]>98)return false;for(auto& p:channels){if(p.size()<2||p.size()>16||p.front().x!=0||p.back().x!=1)return false;for(size_t i=0;i<p.size();++i)if(!std::isfinite(p[i].x)||!std::isfinite(p[i].y)||p[i].x<0||p[i].x>1||p[i].y<0||p[i].y>1||i&&p[i].x-p[i-1].x<.009999999)return false;}return true;}
    bool identity()const{if(!enabled)return true;for(auto v:values)if(v!=0)return false;for(auto& p:channels)for(auto q:p)if(q.x!=q.y)return false;return true;}
    bool operator==(const CameraRawCurve& s)const{return values==s.values&&splits==s.splits&&channels==s.channels&&enabled==s.enabled;}
    static double interpolate(double x,const std::vector<CurvePoint>& p){auto found=std::upper_bound(p.begin(),p.end(),x,[](double v,const CurvePoint& q){return v<q.x;});size_t i=found==p.begin()?0:std::min(p.size()-2,size_t(found-p.begin()-1));auto secant=[&](size_t j){return (p[j+1].y-p[j].y)/(p[j+1].x-p[j].x);};auto slope=[&](size_t j){if(!j)return secant(0);if(j==p.size()-1)return secant(j-1);double a=secant(j-1),b=secant(j);return a*b<=0?0.:2/(1/a+1/b);};double h=p[i+1].x-p[i].x,t=std::clamp((x-p[i].x)/h,0.,1.);return std::clamp((2*t*t*t-3*t*t+1)*p[i].y+(t*t*t-2*t*t+t)*h*slope(i)+(-2*t*t*t+3*t*t)*p[i+1].y+(t*t*t-t*t)*h*slope(i+1),0.,1.);}
    static double bend(double t,double lower,double low,double upper,double high){if(t<lower&&lower>0)return lower*std::pow(t/lower,std::pow(2.,-low/100*1.66));if(t>upper&&upper<1)return 1-(1-upper)*std::pow((1-t)/(1-upper),std::pow(2.,high/100*1.66));return t;}
    std::array<std::array<float,256>,4> tables()const{std::array<std::array<float,256>,4> out{};std::vector<CurvePoint> anchors;bool param=enabled&&std::any_of(values.begin(),values.begin()+4,[](double v){return v!=0;});if(param)for(int i=0;i<=32;++i){double x=i/32.;anchors.push_back({x,bend(bend(x,splits[0]/100,values[3],splits[2]/100,values[0]),splits[1]/100,values[2],splits[1]/100,values[1])});}for(int i=0;i<256;++i)for(int c=0;c<4;++c){double x=i/255.;out[size_t(c)][size_t(i)]=float(enabled?interpolate(c==0&&param?interpolate(x,anchors):x,channels[size_t(c)]):x);}return out;}
    int region(double tone)const{return tone<splits[0]/100?3:tone<splits[1]/100?2:tone<splits[2]/100?1:0;}
    static std::vector<CurvePoint> preset(int i){return i==2?std::vector<CurvePoint>{{0,0},{.25,.18},{.75,.82},{1,1}}:i==3?std::vector<CurvePoint>{{0,0},{.25,.10},{.75,.90},{1,1}}:std::vector<CurvePoint>{{0,0},{1,1}};}
    int begin(int c,double x,double y){auto& p=channels.at(size_t(c));int nearestIndex=-1;double best=.055;for(int i=0;i<int(p.size());++i){double d=std::hypot(p[size_t(i)].x-x,p[size_t(i)].y-y);if(d<best){nearestIndex=i;best=d;}}if(nearestIndex>=0)return nearestIndex;if(p.size()>=16||x<=.01||x>=.99||std::any_of(p.begin(),p.end(),[&](auto q){return std::abs(q.x-x)<=.01;}))return -1;auto pos=std::lower_bound(p.begin(),p.end(),x,[](auto q,double v){return q.x<v;});int i=int(pos-p.begin());p.insert(pos,{x,y});return i;}
    void move(int c,int i,double x,double y){auto& p=channels.at(size_t(c));if(i<0||i>=int(p.size()))return;p[size_t(i)].y=std::clamp(y,0.,1.);if(i>0&&i<int(p.size())-1)p[size_t(i)].x=std::clamp(x,p[size_t(i-1)].x+.01,p[size_t(i+1)].x-.01);}
    bool remove(int c,int i){auto& p=channels.at(size_t(c));if(i<=0||i>=int(p.size())-1)return false;p.erase(p.begin()+i);return true;}
    void nudge(int c,double tone,double delta){auto& p=channels.at(size_t(c));auto it=std::min_element(p.begin(),p.end(),[&](auto a,auto b){return std::abs(a.x-tone)<std::abs(b.x-tone);});it->y=std::clamp(it->y+delta,0.,1.);}
};
struct CameraRawPointColor {
    std::array<double,3> sample{}; // degrees, saturation, luminance
    std::array<double,6> values{{0,0,0,30,.4,.4}};
    bool operator==(const CameraRawPointColor& s)const{return sample==s.sample&&values==s.values;}
    static std::pair<double,double> limits(int i){return i<3?std::pair<double,double>{-100,100}:i==3?std::pair<double,double>{5,180}:std::pair<double,double>{.05,1};}
    bool valid()const{for(int i=0;i<3;++i)if(!std::isfinite(sample[size_t(i)])||sample[size_t(i)]<0||sample[size_t(i)]>(i==0?360:1))return false;for(int i=0;i<6;++i){auto b=limits(i);if(!std::isfinite(values[size_t(i)])||values[size_t(i)]<b.first||values[size_t(i)]>b.second)return false;}return true;}
};
struct CameraRawMixer {
    std::array<double,24> values{};std::vector<CameraRawPointColor> points;bool enabled=true;
    static constexpr double centers[8]={0,30,60,120,180,240,270,300};
    bool valid()const{if(points.size()>8)return false;for(auto v:values)if(!std::isfinite(v)||v<-100||v>100)return false;for(auto& p:points)if(!p.valid())return false;return true;}
    bool identity()const{if(!enabled)return true;for(auto v:values)if(v!=0)return false;for(auto& p:points)for(int i=0;i<3;++i)if(p.values[size_t(i)]!=0)return false;return true;}
    bool operator==(const CameraRawMixer& s)const{return values==s.values&&points==s.points&&enabled==s.enabled;}
    std::array<float,24> floats()const{std::array<float,24> out{};if(enabled)for(int i=0;i<24;++i)out[size_t(i)]=float(values[size_t(i)]/100);return out;}
    std::vector<float> pointFloats()const{std::vector<float> out;if(enabled)for(auto& p:points){out.push_back(float(p.sample[0]/360));out.push_back(float(p.sample[1]));out.push_back(float(p.sample[2]));for(int i=0;i<6;++i)out.push_back(float(p.values[size_t(i)]/(i<3?100:i==3?360:1)));}return out;}
    static std::array<double,8> weights(double hue){std::array<double,8> out{};for(int i=0;i<8;++i){double d=std::abs(hue-centers[i]);if(d>180)d=360-d;out[size_t(i)]=std::max(0.,1-d/40);}return out;}
};
