// Windows replacement for the CSS matching performed by AppKit's SVG decoder.
// Match the original XML tree, before removing style/metadata or applying CSS.
enum class SvgRelation {Descendant,Child,Adjacent,Sibling};
struct SvgCssElement {
    std::wstring tag,uri,id;std::set<std::wstring> classes;std::map<std::wstring,std::wstring> attributes;
    int parent=-1,previous=-1,lastChild=-1,position=1,count=1,typePosition=1,typeCount=1;
    bool content=false;
};
bool cssSpace(wchar_t c){return c==L' '||c==L'\t'||c==L'\r'||c==L'\n'||c==L'\f';}
std::wstring cssTrim(std::wstring s){size_t a=0,b=s.size();while(a<b&&cssSpace(s[a]))++a;while(b>a&&cssSpace(s[b-1]))--b;return s.substr(a,b-a);}
std::wstring cssLower(std::wstring s){for(auto& c:s)if(c>=L'A'&&c<=L'Z')c+=L'a'-L'A';return s;}
void cssWork(uint64_t& work,size_t cost=1){if(cost>2000000||work>2000000-cost)throw std::runtime_error("SVG is too complex.");work+=cost;}
bool cssNameStart(wchar_t c){return c>=L'a'&&c<=L'z'||c>=L'A'&&c<=L'Z'||c==L'_'||c>=128;}
bool cssNameChar(wchar_t c){return cssNameStart(c)||c>=L'0'&&c<=L'9'||c==L'-';}
struct SvgAttributeSelector {
    std::wstring key,value;wchar_t operation=0;
    bool matches(const SvgCssElement& e,uint64_t& work)const{
        auto found=e.attributes.find(key);if(found==e.attributes.end())return false;if(!operation)return true;
        const auto& actual=found->second;cssWork(work,1+actual.size()/32);
        switch(operation){
            case L'=':return actual==value;
            case L'^':return !value.empty()&&actual.rfind(value,0)==0;
            case L'$':return !value.empty()&&actual.size()>=value.size()&&actual.compare(actual.size()-value.size(),value.size(),value)==0;
            case L'*':return !value.empty()&&actual.find(value)!=actual.npos;
            case L'|':return actual==value||actual.size()>value.size()&&actual.compare(0,value.size(),value)==0&&actual[value.size()]==L'-';
            case L'~':{if(value.empty()||std::any_of(value.begin(),value.end(),cssSpace))return false;size_t i=0;while(i<actual.size()){while(i<actual.size()&&cssSpace(actual[i]))++i;size_t start=i;while(i<actual.size()&&!cssSpace(actual[i]))++i;if(i-start==value.size()&&actual.compare(start,i-start,value)==0)return true;}return false;}
        }return false;
    }
};
enum class SvgPseudoKind {Root,Empty,First,Last,Only,FirstType,LastType,OnlyType,Nth,NthLast,NthType,NthLastType};
struct SvgPseudoSelector {SvgPseudoKind kind;int a=0,b=0;};
struct SvgSimpleSelector {
    std::wstring tag,id;std::vector<std::wstring> classes;std::vector<SvgAttributeSelector> attributes;
    std::vector<SvgPseudoSelector> pseudos;std::vector<std::shared_ptr<SvgSimpleSelector>> negations;int64_t specificity=0;int terms=0;
    bool matches(const SvgCssElement& e,uint64_t& work)const{
        cssWork(work);if(!tag.empty()&&tag!=e.tag||!id.empty()&&id!=e.id)return false;
        for(auto& c:classes)if(!e.classes.count(c))return false;for(auto& a:attributes)if(!a.matches(e,work))return false;
        for(auto& p:pseudos){bool yes=false;int index=0;switch(p.kind){
            case SvgPseudoKind::Root:yes=e.parent<0;break;case SvgPseudoKind::Empty:yes=!e.content;break;
            case SvgPseudoKind::First:yes=e.parent>=0&&e.position==1;break;case SvgPseudoKind::Last:yes=e.parent>=0&&e.position==e.count;break;
            case SvgPseudoKind::Only:yes=e.parent>=0&&e.count==1;break;case SvgPseudoKind::FirstType:yes=e.parent>=0&&e.typePosition==1;break;
            case SvgPseudoKind::LastType:yes=e.parent>=0&&e.typePosition==e.typeCount;break;case SvgPseudoKind::OnlyType:yes=e.parent>=0&&e.typeCount==1;break;
            case SvgPseudoKind::Nth:index=e.position;break;case SvgPseudoKind::NthLast:index=e.count-e.position+1;break;
            case SvgPseudoKind::NthType:index=e.typePosition;break;case SvgPseudoKind::NthLastType:index=e.typeCount-e.typePosition+1;break;
        }if(index&&e.parent>=0){int delta=index-p.b;yes=p.a?delta%p.a==0&&delta/p.a>=0:delta==0;}if(!yes)return false;}
        for(auto& n:negations)if(n->matches(e,work))return false;return true;
    }
};
struct SvgSelector {
    std::vector<SvgSimpleSelector> parts;std::vector<SvgRelation> relations;int64_t specificity=0;
    bool matches(int node,const std::vector<SvgCssElement>& tree,uint64_t& work)const{
        auto match=[&](auto&& self,int part,int at)->bool{
            if(at<0)return false;cssWork(work);const auto& e=tree[size_t(at)];if(!parts[size_t(part)].matches(e,work))return false;if(!part)return true;
            auto relation=relations[size_t(part)];if(relation==SvgRelation::Child)return self(self,part-1,e.parent);
            if(relation==SvgRelation::Adjacent)return self(self,part-1,e.previous);
            for(int i=relation==SvgRelation::Sibling?e.previous:e.parent;i>=0;i=relation==SvgRelation::Sibling?tree[size_t(i)].previous:tree[size_t(i)].parent)if(self(self,part-1,i))return true;return false;
        };return match(match,int(parts.size())-1,node);
    }
};
std::pair<int,int> cssNth(std::wstring value){
    value=cssLower(cssTrim(value));if(value==L"odd")return {2,1};if(value==L"even")return {2,0};
    auto integer=[](const std::wstring& s){if(s.empty())unsupported();size_t i=0;int sign=1;if(s[i]==L'+'||s[i]==L'-'){sign=s[i++]==L'-'?-1:1;}if(i==s.size())unsupported();int out=0;for(;i<s.size();++i){if(s[i]<L'0'||s[i]>L'9'||out>100000)unsupported();out=out*10+(s[i]-L'0');if(out>1000000)unsupported();}return sign*out;};
    auto n=value.find(L'n');if(n==value.npos)return {0,integer(value)};if(value.find(L'n',n+1)!=value.npos)unsupported();
    auto coefficient=value.substr(0,n);int a=coefficient.empty()||coefficient==L"+"?1:coefficient==L"-"?-1:integer(coefficient);
    auto tail=cssTrim(value.substr(n+1));if(tail.empty())return {a,0};if(tail[0]!=L'+'&&tail[0]!=L'-')unsupported();auto magnitude=cssTrim(tail.substr(1));if(magnitude.empty()||magnitude[0]<L'0'||magnitude[0]>L'9')unsupported();return {a,integer(std::wstring(1,tail[0])+magnitude)};
}
SvgSelector cssSelector(std::wstring value){
    value=cssTrim(value);if(value.empty()||value.size()>4096)unsupported();SvgSelector result;size_t i=0;
    auto space=[&]{while(i<value.size()&&cssSpace(value[i]))++i;};
    auto name=[&](){size_t start=i;if(i==value.size()||!cssNameStart(value[i])&&!(value[i]==L'-'&&i+1<value.size()&&(cssNameStart(value[i+1])||value[i+1]==L'-')))unsupported();while(i<value.size()&&cssNameChar(value[i]))++i;return value.substr(start,i-start);};
    auto compound=[&](auto&& self,bool negated)->SvgSimpleSelector{
        SvgSimpleSelector part;
        if(i<value.size()&&value[i]==L'*'){++i;++part.terms;}else if(i<value.size()&&value[i]!=L'.'&&value[i]!=L'#'&&value[i]!=L'['&&value[i]!=L':'){part.tag=name();part.specificity=1;++part.terms;}
        while(i<value.size()&&!cssSpace(value[i])&&value[i]!=L'>'&&value[i]!=L'+'&&value[i]!=L'~'&&value[i]!=L')'){
            auto type=value[i++];++part.terms;if(part.terms>99)throw std::runtime_error("SVG is too complex.");
            if(type==L'.'||type==L'#'){auto n=name();if(type==L'#'){if(!part.id.empty())unsupported();part.id=n;part.specificity+=1000000000LL;}else{part.classes.push_back(n);part.specificity+=100000;}}
            else if(type==L'['){space();SvgAttributeSelector attr;attr.key=name();space();if(i==value.size())unsupported();
                if(value[i]!=L']'){attr.operation=value[i++];if(attr.operation!=L'='){if(std::wstring(L"~|^$*").find(attr.operation)==std::wstring::npos||i==value.size()||value[i++]!=L'=')unsupported();}space();if(i==value.size())unsupported();
                    if(value[i]==L'\''||value[i]==L'"'){auto quote=value[i++];size_t start=i;while(i<value.size()&&value[i]!=quote){if(value[i]==L'\\'||value[i]==L'\r'||value[i]==L'\n'||value[i]==L'\f')unsupported();++i;}if(i==value.size())unsupported();attr.value=value.substr(start,i-start);++i;}else attr.value=name();space();}
                if(i==value.size()||value[i++]!=L']')unsupported();part.attributes.push_back(std::move(attr));part.specificity+=100000;
            }else if(type==L':'){auto kind=cssLower(name());if(kind==L"not"){
                    if(negated||i==value.size()||value[i++]!=L'(')unsupported();space();auto argument=self(self,true);space();if(argument.terms!=1||i==value.size()||value[i++]!=L')')unsupported();part.specificity+=argument.specificity;part.negations.push_back(std::make_shared<SvgSimpleSelector>(std::move(argument)));
                }else {static const std::map<std::wstring,SvgPseudoKind> kinds={{L"root",SvgPseudoKind::Root},{L"empty",SvgPseudoKind::Empty},{L"first-child",SvgPseudoKind::First},{L"last-child",SvgPseudoKind::Last},{L"only-child",SvgPseudoKind::Only},{L"first-of-type",SvgPseudoKind::FirstType},{L"last-of-type",SvgPseudoKind::LastType},{L"only-of-type",SvgPseudoKind::OnlyType},{L"nth-child",SvgPseudoKind::Nth},{L"nth-last-child",SvgPseudoKind::NthLast},{L"nth-of-type",SvgPseudoKind::NthType},{L"nth-last-of-type",SvgPseudoKind::NthLastType}};auto found=kinds.find(kind);if(found==kinds.end())unsupported();SvgPseudoSelector p{found->second};
                    if(p.kind>=SvgPseudoKind::Nth){if(i==value.size()||value[i++]!=L'(')unsupported();auto end=value.find(L')',i);if(end==value.npos)unsupported();auto nth=cssNth(value.substr(i,end-i));p.a=nth.first;p.b=nth.second;i=end+1;}part.pseudos.push_back(p);part.specificity+=100000;}
            }else unsupported();
        }if(!part.terms)unsupported();return part;
    };
    SvgRelation relation=SvgRelation::Descendant;
    while(i<value.size()){auto part=compound(compound,false);result.specificity+=part.specificity;result.parts.push_back(std::move(part));result.relations.push_back(relation);if(result.parts.size()>32)throw std::runtime_error("SVG is too complex.");if(i==value.size())break;
        bool separated=cssSpace(value[i]);space();if(i==value.size())break;
        if(value[i]==L'>'||value[i]==L'+'||value[i]==L'~'){auto c=value[i++];relation=c==L'>'?SvgRelation::Child:c==L'+'?SvgRelation::Adjacent:SvgRelation::Sibling;space();if(i==value.size())unsupported();}else{if(!separated)unsupported();relation=SvgRelation::Descendant;}
    }return result;
}
