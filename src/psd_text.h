// PSDText.swift, pinned Compositor 1.4.6 (MIT, Wonder Assembly LLC).
// Included inside comp::psd after Cursor. Bounded descriptor/EngineData walkers.
namespace textPSD {
struct Value {
    enum Kind {Empty,Number,String,Object,List,Raw} kind=Empty;
    double number=0;std::wstring string;std::string unit;std::map<std::string,Value> object;std::vector<Value> list;Cursor raw;
    const Value& at(const std::string& k)const{static const Value empty;auto i=object.find(k);return i==object.end()?empty:i->second;}
    double num(double fallback=0)const{return kind==Number?number:fallback;}
};
inline double real(Cursor& c){auto bits=c.u64();double v;memcpy(&v,&bits,8);if(!std::isfinite(v))bad();return v;}
inline std::wstring unicode(Cursor& c){auto n=c.u32();if(n>1000000)bad();c.need(uint64_t(n)*2);std::wstring s;for(uint32_t i=0;i<n;++i)s+=wchar_t(c.u16());return s;}
inline std::string identifier(Cursor& c){auto n=c.u32();if(n>10000)bad();auto b=c.take(n?n:4);return std::string(reinterpret_cast<const char*>(b.data),b.size);}
struct Descriptor {
    size_t nodes=0;
    void tick(unsigned depth){if(depth>32||++nodes>100000)bad();}
    Value object(Cursor& c,unsigned depth=0,bool versioned=true){tick(depth);if(versioned&&c.u32()!=16)bad();unicode(c);identifier(c);auto count=c.u32();if(count>10000)bad();Value v;v.kind=Value::Object;
        for(uint32_t i=0;i<count;++i){auto k=identifier(c);auto t=c.key();auto item=value(c,t,depth+1);if(!v.object.emplace(k,std::move(item)).second)bad();}return v;}
    void reference(Cursor& c){auto n=c.u32();if(n>10000)bad();for(uint32_t i=0;i<n;++i){tick(0);auto f=c.key();if(f=="prop"||f=="Clss"||f=="Enmr"||f=="rele"){unicode(c);identifier(c);if(f=="prop")identifier(c);else if(f=="Enmr"){identifier(c);identifier(c);}else if(f=="rele")c.u32();}else if(f=="Idnt"||f=="indx")c.u32();else if(f=="name")unicode(c);else unsupported();}}
    Value value(Cursor& c,const std::string& t,unsigned depth){tick(depth);Value v;
        if(t=="doub"||t=="UntF"){if(t=="UntF")v.unit=c.key();v.kind=Value::Number;v.number=real(c);}
        else if(t=="long"||t=="comp"||t=="bool"){v.kind=Value::Number;if(t=="long")v.number=double(c.i32());else if(t=="comp"){auto bits=c.u64();int64_t signedBits;memcpy(&signedBits,&bits,8);v.number=double(signedBits);}else {auto b=c.u8();if(b>1)bad();v.number=b;}}
        else if(t=="TEXT"){v.kind=Value::String;v.string=unicode(c);}
        else if(t=="enum"){identifier(c);auto s=identifier(c);v.kind=Value::String;v.string.assign(s.begin(),s.end());}
        else if(t=="Objc"||t=="GlbO")v=object(c,depth,false);
        else if(t=="VlLs"){auto n=c.u32();if(n>10000)bad();v.kind=Value::List;for(uint32_t i=0;i<n;++i){auto type=c.key();v.list.push_back(value(c,type,depth+1));}}
        else if(t=="tdta"||t=="alis"){auto n=c.u32();if(n>8000000)bad();v.kind=Value::Raw;v.raw=c.take(n);}
        else if(t=="obj ")reference(c);
        else if(t=="type"||t=="GlbC"){unicode(c);identifier(c);}
        else unsupported();return v;
    }
};
struct Engine {
    Cursor c;size_t nodes=0;
    int peek()const{return c.left()?c.data[c.pos]:-1;}
    bool take(const char* s){size_t n=strlen(s);if(c.left()<n||memcmp(c.data+c.pos,s,n))return false;c.skip(n);return true;}
    void space(){while(c.left()){if(peek()<=32)c.skip(1);else if(peek()=='%'){while(c.left()&&peek()!=10&&peek()!=13)c.skip(1);}else break;}}
    static bool delimiter(int b){return b<0||b<=32||strchr("/<>[]()%",b)!=nullptr;}
    std::string token(){size_t start=c.pos;while(!delimiter(peek()))c.skip(1);if(start==c.pos)bad();return std::string(reinterpret_cast<const char*>(c.data+start),c.pos-start);}
    static int hex(int b){if(b>='0'&&b<='9')return b-'0';if(b>='a'&&b<='f')return b-'a'+10;if(b>='A'&&b<='F')return b-'A'+10;return -1;}
    static std::wstring decoded(const std::vector<uint8_t>& b){std::wstring s;if(b.size()>=2&&b[0]==254&&b[1]==255){if(b.size()%2)bad();for(size_t i=2;i<b.size();i+=2)s+=wchar_t(unsigned(b[i])*256+b[i+1]);}else for(auto ch:b)s+=wchar_t(ch);return s;}
    Value value(unsigned depth=0){if(depth>32||++nodes>100000)bad();space();Value v;
        if(take("<<")){v.kind=Value::Object;for(;;){space();if(take(">>"))break;if(!take("/"))bad();auto k=token();auto child=value(depth+1);if(!v.object.emplace(k,std::move(child)).second)bad();}return v;}
        if(take("[")){v.kind=Value::List;for(;;){space();if(take("]"))break;v.list.push_back(value(depth+1));}return v;}
        std::vector<uint8_t> bytes;
        if(take("(")){int nesting=1;while(nesting){int b=c.u8();if(b=='\\'){b=c.u8();if(b>='0'&&b<='7'){int n=b-'0';for(int i=0;i<2&&peek()>='0'&&peek()<='7';++i)n=n*8+c.u8()-'0';bytes.push_back(uint8_t(n));continue;}if(b==10||b==13){if(b==13&&peek()==10)c.skip(1);continue;}if(b=='n')b=10;else if(b=='r')b=13;else if(b=='t')b=9;else if(b=='b')b=8;else if(b=='f')b=12;}
            else if(b=='('){if(++nesting>32)bad();}else if(b==')'&&!--nesting)break;bytes.push_back(uint8_t(b));}v.kind=Value::String;v.string=decoded(bytes);return v;}
        if(take("<")){int high=-1;for(;;){if(!c.left())bad();int b=c.u8();if(b=='>')break;if(b<=32)continue;int n=hex(b);if(n<0)bad();if(high<0)high=n;else {bytes.push_back(uint8_t(high*16+n));high=-1;}}if(high>=0)bytes.push_back(uint8_t(high*16));v.kind=Value::String;v.string=decoded(bytes);return v;}
        if(take("/")){auto s=token();v.kind=Value::String;v.string.assign(s.begin(),s.end());return v;}
        auto s=token();if(s=="null")return v;v.kind=Value::Number;if(s=="true")v.number=1;else if(s=="false")v.number=0;else {char* end=nullptr;v.number=strtod(s.c_str(),&end);if(end!=s.c_str()+s.size()||!std::isfinite(v.number))bad();}return v;
    }
    Value root(){space();auto v=value();space();if(c.left()||v.kind!=Value::Object)bad();return v;}
};
struct Source {TextStyle style;std::vector<PSDConversionKind> notes;double x=0,y=0,rotation=0;bool flip=false,frame=false;};
inline const Value& sheet(const Value& r){const auto& s=r.at("StyleSheet").at("StyleSheetData");return s.kind==Value::Object?s:r;}
inline std::array<double,3> color(const Value& data){auto& v=data.at("FillColor").at("Values").list;auto unit=[](double n){return std::clamp(n>1?n/255:n,0.,1.);};if(v.empty())return {0,0,0};size_t offset=v.size()>=4?1:0;if(v.size()>=3)return {unit(v[offset].num()),unit(v[offset+1].num()),unit(v[offset+2].num())};double g=unit(v[0].num());return {g,g,g};}
inline std::vector<double> signature(const Value& r){auto& s=sheet(r);std::vector<double> out;for(auto k:{"Font","FontSize","Tracking","Leading","FauxBold","FauxItalic"})out.push_back(s.at(k).num());for(auto k:{"AutoLeading","HorizontalScale","VerticalScale"})out.push_back(s.at(k).num(1));for(auto n:color(s))out.push_back(n);return out;}
inline std::optional<std::array<double,4>> bounds(const Value& v){if(v.kind!=Value::Object)return {};std::array<double,4> r{};int i=0;for(auto k:{"Left","Top ","Rght","Btom"}){const auto& n=v.at(k).kind==Value::Empty&&std::string(k)=="Top "?v.at("Top"):v.at(k);if(n.kind!=Value::Number)return {};r[i++]=n.number;}return r;}
inline std::optional<Source> parse(Cursor c){
    if(c.size>8000000)bad();if(c.u16()!=1)unsupported();double xx=real(c),xy=real(c),yx=real(c),yy=real(c),tx=real(c),ty=real(c);if(c.u16()!=50)unsupported();Descriptor reader;auto text=reader.object(c);Source s;
    {if(c.u16()!=1)unsupported();auto warp=reader.object(c);auto style=warp.at("warpStyle").string;if(!style.empty()&&style!=L"warpNone"&&style!=L"none")s.notes.push_back(PSDConversionKind::TextWarp);}
    // Optional 4 int32 bounds follow the warp descriptor in Photoshop files.
    if(c.left()==16)c.skip(16);if(c.left())bad();
    double scale=std::hypot(xx,yx);if(scale<=1e-6)return {};double cs=xx/scale,sn=yx/scale,lx=cs*xy+sn*yy,ly=-sn*xy+cs*yy,sy=std::abs(ly),largest=std::max(scale,sy);
    if(text.at("Ornt").string==L"Vrtc"||sy<=1e-6||std::abs(lx)>.02*largest||std::abs(scale-sy)>.02*largest)return {};
    s.rotation=std::atan2(sn,cs)*180/3.141592653589793;s.flip=ly<0;s.x=tx;s.y=ty;s.style.size=std::clamp(12*scale,1.,2000.);
    Value engine;if(text.at("EngineData").kind==Value::Raw){Engine e{text.at("EngineData").raw};engine=e.root();}
    const auto& ed=engine.at("EngineDict");const auto& content=text.at("Txt ").kind==Value::String?text.at("Txt "):text.at("Txt").kind==Value::String?text.at("Txt"):ed.at("Editor").at("Text");s.style.content=content.string;
    while(!s.style.content.empty()&&(s.style.content.front()==0||s.style.content.front()==0xfeff))s.style.content.erase(0,1);while(!s.style.content.empty()&&!s.style.content.back())s.style.content.pop_back();
    std::wstring clean;for(size_t i=0;i<s.style.content.size();++i){auto ch=s.style.content[i];if(ch==L'\r'){ch=L'\n';if(i+1<s.style.content.size()&&s.style.content[i+1]==L'\n')++i;}clean+=ch;}s.style.content=std::move(clean);if(s.style.content.empty()||s.style.content.size()>100000||!textUnicode(s.style.content))bad();
    auto& runs=ed.at("StyleRun").at("RunArray").list;auto& data=sheet(runs.empty()?engine:runs.front());double size=data.at("FontSize").num(12);if(size<=0)bad();s.style.size=std::clamp(size*scale,1.,2000.);s.style.color=color(data);
    auto& fonts=engine.at("ResourceDict").at("FontSet").list;double fi=std::round(data.at("Font").num());if(fi>=0&&fi<double(fonts.size())){auto name=fonts[size_t(fi)].at("Name").string;if(!name.empty())s.style.font=name;}
    s.style.tracking=std::clamp(data.at("Tracking").num()*s.style.size/1000,-100.,1000.);if(!data.at("AutoLeading").num(1)&&data.at("Leading").num()>0)s.style.leading=std::clamp(data.at("Leading").num()*scale,0.,5000.);
    if(data.at("FauxBold").num()||data.at("FauxItalic").num())s.notes.push_back(PSDConversionKind::TextFaux);
    if(data.at("HorizontalScale").num(1)!=1||data.at("VerticalScale").num(1)!=1)return {};
    for(size_t i=1;i<runs.size();++i)if(signature(runs[i])!=signature(runs.front())){s.notes.push_back(PSDConversionKind::TextFirstStyle);break;}
    const auto& paragraphs=ed.at("ParagraphRun").at("RunArray").list;double align=std::round((paragraphs.empty()?engine:paragraphs.front()).at("ParagraphSheet").at("Properties").at("Justification").num());
    s.style.alignment=align==1?TextAlign::Right:align==2?TextAlign::Center:TextAlign::Left;if(align!=0&&align!=1&&align!=2)s.notes.push_back(PSDConversionKind::TextJustify);
    for(size_t i=1;i<paragraphs.size();++i)if(paragraphs[i].at("ParagraphSheet").at("Properties").at("Justification").num()!=align){s.notes.push_back(PSDConversionKind::TextFirstStyle);break;}
    auto b=bounds(text.at("bounds")),g=bounds(text.at("boundingBox"));if(b&&g){double w=(*b)[2]-(*b)[0],h=(*b)[3]-(*b)[1];if(w>(*g)[2]-(*g)[0]+4&&h>(*g)[3]-(*g)[1]+4&&w>1&&h>1){s.style.box={{w*scale+24,h*scale+24}};double ysign=s.flip?-1.:1.;s.x=tx+scale*(cs*(*b)[0]-sn*ysign*(*b)[1]);s.y=ty+scale*(sn*(*b)[0]+cs*ysign*(*b)[1]);s.frame=true;}}
    if(!textStyleValid(s.style))return {};return s;
}
} // namespace textPSD
