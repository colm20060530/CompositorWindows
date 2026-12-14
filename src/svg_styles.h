// Bounded author-style CSS is resolved before Windows SVG rasterization.
#include "svg_selectors.h"
struct SvgDeclaration {std::wstring first,second;bool important=false;};
struct SvgStyleRule {SvgSelector selector;std::vector<SvgDeclaration> declarations;};
std::vector<SvgDeclaration> cssDeclarations(const std::wstring& body){
    std::vector<SvgDeclaration> out;size_t at=0;while(at<body.size()){auto end=body.find(L';',at);if(end==body.npos)end=body.size();auto d=trim(body.substr(at,end-at));if(!d.empty()){auto colon=d.find(L':');if(colon==d.npos)unsupported();auto key=trim(d.substr(0,colon)),value=trim(d.substr(colon+1));bool important=false;auto bang=value.find(L'!');if(bang!=value.npos){auto suffix=trim(value.substr(bang+1));for(auto& c:suffix)c=wchar_t(towlower(c));if(suffix!=L"important")unsupported();important=true;value=trim(value.substr(0,bang));}if(!presentation.count(key)||value.empty()||value.find_first_of(L"!{}\\")!=value.npos)unsupported();out.push_back({key,value,important});if(out.size()>4096)throw std::runtime_error("SVG is too complex.");}at=end+1;}return out;
}
void parseCss(const std::wstring& source,std::vector<SvgStyleRule>& rules){
    std::wstring css;wchar_t quoted=0;for(size_t i=0;i<source.size();){auto c=source[i];if(quoted){if(c==L'\\')unsupported();if(c==quoted)quoted=0;css+=c;++i;}else if(c==L'\''||c==L'"'){quoted=c;css+=c;++i;}else if(i+1<source.size()&&c==L'/'&&source[i+1]==L'*'){auto end=source.find(L"*/",i+2);if(end==source.npos)unsupported();css+=L' ';i=end+2;}else css+=source[i++];}if(quoted)unsupported();
    auto delimiter=[&](size_t from){wchar_t quote=0;for(size_t n=from;n<css.size();++n){auto c=css[n];if(quote){if(c==quote)quote=0;}else if(c==L'\''||c==L'"')quote=c;else if(c==L'{'||c==L'}')return n;}return css.npos;};
    size_t pos=0;while(pos<css.size()){while(pos<css.size()&&iswspace(css[pos]))++pos;if(pos==css.size())break;auto open=delimiter(pos),close=open==css.npos?css.npos:delimiter(open+1);if(open==css.npos||close==css.npos||css[open]!=L'{'||css[close]!=L'}')unsupported();auto selectors=css.substr(pos,open-pos);auto declarations=cssDeclarations(css.substr(open+1,close-open-1));
        size_t start=0;wchar_t quote=0;int brackets=0,parentheses=0;for(size_t n=0;n<=selectors.size();++n){wchar_t c=n<selectors.size()?selectors[n]:L',';if(quote){if(c==quote)quote=0;continue;}if(c==L'\''||c==L'"'){quote=c;continue;}if(c==L'[')++brackets;else if(c==L']')--brackets;if(brackets<0)unsupported();if(c==L'('&&!brackets)++parentheses;else if(c==L')'&&!brackets)--parentheses;if(parentheses<0)unsupported();if(c==L','&&!brackets&&!parentheses){rules.push_back({cssSelector(selectors.substr(start,n-start)),declarations});if(rules.size()>4096)throw std::runtime_error("SVG is too complex.");start=n+1;}}if(quote||brackets||parentheses)unsupported();pos=close+1;
    }
}
ComPtr<IXmlReader> cssReader(const std::vector<char>& bytes){
    auto input=stream(bytes);ComPtr<IXmlReader> reader;need(CreateXmlReader(__uuidof(IXmlReader),reinterpret_cast<void**>(reader.GetAddressOf()),nullptr));need(reader->SetProperty(XmlReaderProperty_DtdProcessing,DtdProcessing_Prohibit));need(reader->SetProperty(XmlReaderProperty_MaxElementDepth,128));need(reader->SetInput(input.Get()));return reader;
}
std::vector<SvgCssElement> cssTree(const std::vector<char>& bytes,const std::atomic<bool>* cancel){
    auto reader=cssReader(bytes);std::vector<SvgCssElement> tree;std::vector<int> stack,children;
    std::vector<std::map<std::pair<std::wstring,std::wstring>,int>> types;
    XmlNodeType type;HRESULT result;size_t events=0;
    while((result=reader->Read(&type))==S_OK){canceled(cancel);if(++events>100000)throw std::runtime_error("SVG is too complex.");UINT depth=0;need(reader->GetDepth(&depth));
        if(type==XmlNodeType_Element){if(stack.size()<depth)unsupported();stack.resize(depth);SvgCssElement e;const wchar_t *name=nullptr,*uri=nullptr,*value=nullptr;need(reader->GetLocalName(&name,nullptr));need(reader->GetNamespaceUri(&uri,nullptr));e.tag=name;e.uri=uri;e.parent=stack.empty()?-1:stack.back();
            if(reader->MoveToFirstAttribute()==S_OK){do{need(reader->GetLocalName(&name,nullptr));need(reader->GetNamespaceUri(&uri,nullptr));need(reader->GetValue(&value,nullptr));if(!*uri)e.attributes[name]=value;}while(reader->MoveToNextAttribute()==S_OK);need(reader->MoveToElement());}
            auto id=e.attributes.find(L"id");if(id!=e.attributes.end())e.id=id->second;auto classAttribute=e.attributes.find(L"class");auto classes=classAttribute==e.attributes.end()?std::wstring{}:classAttribute->second;size_t at=0;while(at<classes.size()){while(at<classes.size()&&cssSpace(classes[at]))++at;size_t first=at;while(at<classes.size()&&!cssSpace(classes[at]))++at;if(at>first)e.classes.insert(classes.substr(first,at-first));}
            if(e.parent>=0){auto& parent=tree[size_t(e.parent)];e.previous=parent.lastChild;parent.lastChild=int(tree.size());parent.content=true;e.position=++children[size_t(e.parent)];e.typePosition=++types[size_t(e.parent)][{e.uri,e.tag}];}
            int index=int(tree.size());tree.push_back(std::move(e));children.push_back(0);types.emplace_back();if(!reader->IsEmptyElement())stack.push_back(index);
        }else if(type==XmlNodeType_EndElement){if(stack.empty())unsupported();stack.pop_back();}
        else if(type==XmlNodeType_Text||type==XmlNodeType_Whitespace||type==XmlNodeType_CDATA){const wchar_t* text=nullptr;UINT size=0;need(reader->GetValue(&text,&size));if(size&&!stack.empty())tree[size_t(stack.back())].content=true;}
    }need(result);for(auto& e:tree)if(e.parent>=0){e.count=children[size_t(e.parent)];e.typeCount=types[size_t(e.parent)][{e.uri,e.tag}];}return tree;
}
std::vector<char> normalizeStyles(const std::vector<char>& bytes,const std::atomic<bool>* cancel){
    auto reader=cssReader(bytes);std::vector<SvgStyleRule> rules;bool normalize=false,hasGradient=false,hasOpacity=false;int style=-1,metadata=-1;std::wstring css;size_t nodes=0;XmlNodeType type;HRESULT result;
    auto opacity=[&](const std::wstring& key,std::wstring value){if(key!=L"opacity"&&key!=L"fill-opacity"&&key!=L"stroke-opacity")return;value=trim(value);wchar_t* end=nullptr;double v=wcstod(value.c_str(),&end);if(end==value.c_str()||!std::isfinite(v)){hasOpacity=true;return;}auto suffix=trim(end);if(suffix==L"%")v/=100;else if(!suffix.empty()){hasOpacity=true;return;}if(v!=1)hasOpacity=true;};
    while((result=reader->Read(&type))==S_OK){canceled(cancel);if(++nodes>100000)throw std::runtime_error("SVG is too complex.");UINT depth=0;need(reader->GetDepth(&depth));
        if(metadata>=0){if(type==XmlNodeType_EndElement&&int(depth)==metadata+1)metadata=-1;continue;}
        if(style>=0){if(type==XmlNodeType_EndElement){parseCss(css,rules);css.clear();style=-1;}else if(type==XmlNodeType_Text||type==XmlNodeType_CDATA||type==XmlNodeType_Whitespace){const wchar_t* value=nullptr;need(reader->GetValue(&value,nullptr));css+=value;if(css.size()>1024*1024)throw std::runtime_error("SVG is too complex.");}else if(type!=XmlNodeType_Comment)unsupported();continue;}
        if(type==XmlNodeType_DocumentType||type==XmlNodeType_ProcessingInstruction)unsupported();if(type!=XmlNodeType_Element)continue;
        const wchar_t *name=nullptr,*uri=nullptr;need(reader->GetLocalName(&name,nullptr));need(reader->GetNamespaceUri(&uri,nullptr));std::wstring element=name,ns=uri;
        if(element==L"linearGradient"||element==L"radialGradient")hasGradient=true;
        if(element==L"metadata"&&(ns.empty()||ns==L"http://www.w3.org/2000/svg")){if(!reader->IsEmptyElement())metadata=int(depth);continue;}
        if(element==L"style"&&(ns.empty()||ns==L"http://www.w3.org/2000/svg")){
            normalize=true;if(reader->MoveToFirstAttribute()==S_OK){do{const wchar_t *key=nullptr,*value=nullptr,*u=nullptr;need(reader->GetLocalName(&key,nullptr));need(reader->GetValue(&value,nullptr));need(reader->GetNamespaceUri(&u,nullptr));if(std::wstring(u)==L"http://www.w3.org/2000/xmlns/")continue;if(*u||std::wstring(key)!=L"type"||std::wstring(value)!=L"text/css")unsupported();}while(reader->MoveToNextAttribute()==S_OK);need(reader->MoveToElement());}if(!reader->IsEmptyElement())style=int(depth);continue;
        }
        if(reader->MoveToFirstAttribute()==S_OK){do{const wchar_t *key=nullptr,*u=nullptr,*value=nullptr;need(reader->GetLocalName(&key,nullptr));need(reader->GetNamespaceUri(&u,nullptr));need(reader->GetValue(&value,nullptr));if(!*u){std::wstring k=key,v=value;if(k==L"class"||k.rfind(L"data-",0)==0||k==L"style"&&v.find(L'!')!=v.npos)normalize=true;opacity(k,v);if(k==L"style"){size_t at=0;while(at<v.size()){auto end=v.find(L';',at);if(end==v.npos)end=v.size();auto d=v.substr(at,end-at);auto colon=d.find(L':');if(colon!=d.npos)opacity(trim(d.substr(0,colon)),d.substr(colon+1));at=end+1;}}}}while(reader->MoveToNextAttribute()==S_OK);need(reader->MoveToElement());}
    }
    need(result);if(!normalize)return bytes;for(const auto& rule:rules)for(const auto& d:rule.declarations)opacity(d.first,d.second);if(hasGradient&&hasOpacity)throw std::runtime_error("SVG gradient with opacity is not supported by the Windows renderer.");
    auto tree=cssTree(bytes,cancel);size_t elementIndex=0;reader=cssReader(bytes);ComPtr<IStream> output;need(CreateStreamOnHGlobal(nullptr,TRUE,&output));ComPtr<IXmlWriter> writer;need(CreateXmlWriter(__uuidof(IXmlWriter),reinterpret_cast<void**>(writer.GetAddressOf()),nullptr));need(writer->SetOutput(output.Get()));
    struct Attr{std::wstring prefix,name,uri,value;};style=-1;metadata=-1;uint64_t comparisons=0;
    while((result=reader->Read(&type))==S_OK){canceled(cancel);UINT depth=0;need(reader->GetDepth(&depth));const wchar_t *prefix=nullptr,*name=nullptr,*uri=nullptr,*value=nullptr;
        if(style>=0){if(type==XmlNodeType_EndElement)style=-1;continue;}
        if(type==XmlNodeType_Element){need(reader->GetPrefix(&prefix,nullptr));need(reader->GetLocalName(&name,nullptr));need(reader->GetNamespaceUri(&uri,nullptr));std::wstring element=name,elementUri=uri,elementPrefix=prefix;if(elementIndex>=tree.size())unsupported();int cssNode=int(elementIndex++);
            if(metadata<0&&element==L"style"&&(elementUri.empty()||elementUri==L"http://www.w3.org/2000/svg")){if(!reader->IsEmptyElement())style=int(depth);continue;}
            bool metaStart=metadata<0&&element==L"metadata"&&(elementUri.empty()||elementUri==L"http://www.w3.org/2000/svg");if(metaStart&&!reader->IsEmptyElement())metadata=int(depth);
            std::vector<Attr> attrs;std::wstring elementId,classes;SvgCssElement current;current.tag=element;
            if(reader->MoveToFirstAttribute()==S_OK){do{need(reader->GetPrefix(&prefix,nullptr));need(reader->GetLocalName(&name,nullptr));need(reader->GetNamespaceUri(&uri,nullptr));need(reader->GetValue(&value,nullptr));Attr a{prefix,name,uri,value};if(a.uri.empty())current.attributes[a.name]=a.value;if(a.uri==L"http://www.w3.org/2000/xmlns/")continue;if(a.uri.empty()&&a.name==L"id")elementId=a.value;if(a.uri.empty()&&a.name==L"class"&&metadata<0)classes=a.value;else attrs.push_back(std::move(a));}while(reader->MoveToNextAttribute()==S_OK);need(reader->MoveToElement());}
            std::set<std::wstring> names;std::wistringstream namesIn(classes);std::wstring c;while(namesIn>>c)names.insert(c);
            
            std::map<std::wstring,std::pair<int64_t,std::wstring>> selected;
            auto apply=[&](const SvgDeclaration& d,int64_t specificity){int64_t priority=specificity+(d.important?100000000000000000LL:0);auto it=selected.find(d.first);if(it==selected.end()||priority>=it->second.first)selected[d.first]={priority,d.second};};
            if(metadata<0){for(const auto& rule:rules){if(!rule.selector.matches(cssNode,tree,comparisons))continue;for(const auto& d:rule.declarations)apply(d,rule.selector.specificity);}for(const auto& a:attrs)if(a.uri.empty()&&a.name==L"style")for(const auto& d:cssDeclarations(a.value))apply(d,100000000000000LL);}
            need(writer->WriteStartElement(elementPrefix.c_str(),element.c_str(),elementUri.c_str()));for(const auto& a:attrs){if(metadata<0&&a.uri.empty()&&(selected.count(a.name)||a.name==L"style"||a.name.rfind(L"data-",0)==0))continue;need(writer->WriteAttributeString(a.prefix.c_str(),a.name.c_str(),a.uri.c_str(),a.value.c_str()));}for(const auto& item:selected)need(writer->WriteAttributeString(nullptr,item.first.c_str(),nullptr,item.second.second.c_str()));if(reader->IsEmptyElement())need(writer->WriteEndElement());
        }else if(type==XmlNodeType_EndElement){need(writer->WriteFullEndElement());if(metadata>=0&&metadata+1==int(depth))metadata=-1;}
        else if(type==XmlNodeType_Text){need(reader->GetValue(&value,nullptr));need(writer->WriteString(value));}
        else if(type==XmlNodeType_Whitespace){need(reader->GetValue(&value,nullptr));need(writer->WriteWhitespace(value));}
        else if(type==XmlNodeType_CDATA){need(reader->GetValue(&value,nullptr));need(writer->WriteCData(value));}
        else if(type==XmlNodeType_Comment){need(reader->GetValue(&value,nullptr));need(writer->WriteComment(value));}
        else if(type!=XmlNodeType_XmlDeclaration)unsupported();
    }
    need(result);if(elementIndex!=tree.size())unsupported();need(writer->Flush());STATSTG stat{};need(output->Stat(&stat,STATFLAG_NONAME));if(stat.cbSize.QuadPart>32ull*1024*1024)throw std::runtime_error("SVG is too complex.");std::vector<char> normalized(size_t(stat.cbSize.QuadPart));LARGE_INTEGER zero{};need(output->Seek(zero,STREAM_SEEK_SET,nullptr));ULONG read=0;need(output->Read(normalized.data(),ULONG(normalized.size()),&read));if(read!=normalized.size())throw std::runtime_error("Cannot read normalized SVG.");return normalized;
}
