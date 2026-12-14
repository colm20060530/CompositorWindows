#pragma once
// Translated from upstream PSDFixture.tySh and independent malformed fixtures.
namespace psdFixture {
inline void textUnicode(Writer& w,const std::wstring& s){w.n(s.size(),4);for(auto c:s)w.n(c,2);}
inline void textID(Writer& w,const std::string& s){w.n(s.size()==4?0:s.size(),4);w.key(s);}
inline void textReal(Writer& w,double value){uint64_t bits;memcpy(&bits,&value,8);w.n(bits,8);}
inline Bytes textString(const std::wstring& s){Writer w;w.key("TEXT");textUnicode(w,s);return w.b;}
inline Bytes textEnum(const std::string& value){Writer w;w.key("enum");textID(w,"enum");textID(w,value);return w.b;}
inline void textDescriptor(Writer& w,const std::vector<std::pair<std::string,Bytes>>& items,bool version=true){if(version)w.n(16,4);textUnicode(w,L"");textID(w,"TxLr");w.n(items.size(),4);for(const auto& p:items){textID(w,p.first);w.add(p.second);}}
inline Bytes textRect(std::array<double,4> rect){std::vector<std::pair<std::string,Bytes>> items;int i=0;for(auto key:{"Left","Top ","Rght","Btom"}){Writer n;n.key("UntF");n.key("#Pxl");textReal(n,rect[i++]);items.push_back({key,n.b});}Writer w;w.key("Objc");textDescriptor(w,items,false);return w.b;}
struct TextSpec {
    std::wstring content=L"Hello 中文",font=L"Arial";double size=24,tracking=0,leading=0;int alignment=0;
    std::array<double,3> color{.1,.3,.8};std::array<double,6> matrix{1,0,0,1,40,70};
    bool vertical=false,warp=false,faux=false,second=false,reference=false;
    std::optional<std::array<double,4>> frame;std::string engineOverride;std::vector<std::pair<std::string,Bytes>> descriptorExtras;
};
inline std::string textHex(const std::wstring& s){static const char h[]="0123456789ABCDEF";std::string out="<FEFF";for(auto c:s){for(int shift:{12,8,4,0})out+=h[(unsigned(c)>>shift)&15];}return out+">";}
inline Bytes tySh(const TextSpec& s={}){
    std::string style="/Font 0 /FontSize "+std::to_string(s.size)+" /Tracking "+std::to_string(s.tracking)+" /AutoLeading "+(s.leading>0?"false":"true")+" /Leading "+std::to_string(s.leading)+" /FauxBold "+(s.faux?"true":"false")+" /FillColor << /Values [1 "+std::to_string(s.color[0])+" "+std::to_string(s.color[1])+" "+std::to_string(s.color[2])+"] >>";
    std::string engine="<< /EngineDict << /Editor << /Text "+textHex(s.content)+" >> /StyleRun << /RunArray [ << /StyleSheet << /StyleSheetData << "+style+" >> >> >> "+(s.second?"<< /StyleSheet << /StyleSheetData << /FontSize 48 >> >> >>":"")+"] >> /ParagraphRun << /RunArray [ << /ParagraphSheet << /Properties << /Justification "+std::to_string(s.alignment)+" >> >> >> ] >> >> /ResourceDict << /FontSet [ << /Name "+textHex(s.font)+" >> ] >> >>";
    if(!s.engineOverride.empty())engine=s.engineOverride;
    Writer raw;raw.key("tdta");raw.n(engine.size(),4);raw.key(engine);
    std::vector<std::pair<std::string,Bytes>> items{{"Txt ",textString(s.content)},{"Ornt",textEnum(s.vertical?"Vrtc":"Hrzn")}};
    if(s.reference){Writer ref;ref.key("obj ");ref.n(3,4);ref.key("Clss");textUnicode(ref,L"");textID(ref,"Lyr ");ref.key("Enmr");textUnicode(ref,L"");textID(ref,"Lyr ");textID(ref,"Ordn");textID(ref,"Trgt");ref.key("Idnt");ref.n(123,4);items.push_back({"reference",ref.b});}
    if(s.frame){items.push_back({"bounds",textRect(*s.frame)});items.push_back({"boundingBox",textRect({0,-10,40,10})});}items.insert(items.end(),s.descriptorExtras.begin(),s.descriptorExtras.end());items.push_back({"EngineData",raw.b});
    Writer w;w.n(1,2);for(double n:s.matrix)textReal(w,n);w.n(50,2);textDescriptor(w,items);w.n(1,2);textDescriptor(w,{{"warpStyle",textEnum(s.warp?"warpArc":"warpNone")}});return w.b;
}
inline std::vector<Spec> textDemo(){Spec bg;bg.name=L"背景";bg.w=960;bg.h=640;bg.r=235;bg.g=240;bg.b=248;
    Spec point;point.name=L"PSD 可编辑标题";TextSpec a;a.content=L"PSD → Windows 可编辑文字";a.size=42;a.matrix[4]=70;a.matrix[5]=120;point.extras={{"TySh",tySh(a)}};
    Spec paragraph;paragraph.name=L"PSD 段落文字";TextSpec b;b.content=L"双击文字图层，继续输入中文。\nParagraph text keeps wrapping, color, tracking and line spacing.";b.size=28;b.leading=40;b.tracking=30;b.matrix[4]=70;b.matrix[5]=190;b.frame={{0,0,700,220}};paragraph.extras={{"TySh",tySh(b)}};
    Spec rotated;rotated.name=L"PSD 旋转文字";TextSpec c;c.content=L"Rotate · 15°";c.size=36;double r=15*3.141592653589793/180;c.matrix={cos(r),-sin(r),sin(r),cos(r),480,490};rotated.extras={{"TySh",tySh(c)}};return {bg,point,paragraph,rotated};}
}
