// ImageImporter.decodeSVG: bounded, self-contained PNG/JPEG image resources.
// Validate with the ordinary WIC decoder, then embed normalized sRGB PNG bytes
// so Direct2D does not silently skip bad sources or reinterpret EXIF/ICC data.
constexpr uint64_t SVGEmbeddedPixels=32000000;
constexpr uint64_t SVGEmbeddedBytes=128ull*1024*1024;
constexpr uint64_t SVGExpandedBytes=192ull*1024*1024;
enum class SvgImageMime {PNG,JPEG};
[[noreturn]] void invalidSvgImage(){throw std::runtime_error("SVG embedded image data or geometry is invalid or unsupported. Use base64 PNG or JPEG with an explicit image size.");}
SvgImageMime svgImageMime(const std::wstring& value,size_t& payload){
    auto comma=value.find(L',');if(comma==value.npos||comma>64)invalidSvgImage();auto header=cssLower(value.substr(0,comma));payload=comma+1;
    if(header==L"data:image/png;base64")return SvgImageMime::PNG;
    if(header==L"data:image/jpeg;base64")return SvgImageMime::JPEG;invalidSvgImage();
}
std::vector<uint8_t> svgImageBytes(const std::wstring& value,const std::atomic<bool>* cancel){
    size_t offset=0;auto mime=svgImageMime(value,offset);std::string encoded;encoded.reserve(value.size()-offset);
    for(size_t i=offset;i<value.size();++i){if(!(i%65536))canceled(cancel);auto c=value[i];if(cssSpace(c))continue;if(c>127)invalidSvgImage();encoded+=char(c);}
    if(encoded.empty()||encoded.size()%4)invalidSvgImage();std::vector<uint8_t> bytes;bytes.reserve(encoded.size()/4*3);
    auto digit=[](char c){if(c>='A'&&c<='Z')return c-'A';if(c>='a'&&c<='z')return c-'a'+26;if(c>='0'&&c<='9')return c-'0'+52;if(c=='+')return 62;if(c=='/')return 63;return -1;};
    for(size_t i=0;i<encoded.size();i+=4){if(!(i%65536))canceled(cancel);int a=digit(encoded[i]),b=digit(encoded[i+1]);bool pad2=encoded[i+2]=='=',pad3=encoded[i+3]=='=';int c=pad2?0:digit(encoded[i+2]),d=pad3?0:digit(encoded[i+3]);
        if(a<0||b<0||c<0||d<0||pad2&&!pad3||(pad2||pad3)&&i+4!=encoded.size()||pad2&&(b&15)||pad3&&!pad2&&(c&3))invalidSvgImage();
        bytes.push_back(uint8_t((a<<2)|(b>>4)));if(!pad2)bytes.push_back(uint8_t((b<<4)|(c>>2)));if(!pad3)bytes.push_back(uint8_t((c<<6)|d));
    }
    static const uint8_t png[]={137,80,78,71,13,10,26,10};
    if(mime==SvgImageMime::PNG){if(bytes.size()<8||memcmp(bytes.data(),png,8))invalidSvgImage();}
    else if(bytes.size()<3||bytes[0]!=255||bytes[1]!=216||bytes[2]!=255)invalidSvgImage();return bytes;
}
std::wstring svgImageBase64(const std::vector<uint8_t>& bytes,const std::atomic<bool>* cancel){
    static const wchar_t alphabet[]=L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";if(bytes.size()>SVGEmbeddedBytes)throw std::runtime_error("SVG embedded images exceed the decode budget.");
    std::wstring out=L"data:image/png;base64,";out.reserve(out.size()+(bytes.size()+2)/3*4);
    for(size_t i=0;i<bytes.size();i+=3){if(!(i%65535))canceled(cancel);uint32_t n=uint32_t(bytes[i])<<16;if(i+1<bytes.size())n|=uint32_t(bytes[i+1])<<8;if(i+2<bytes.size())n|=bytes[i+2];out+=alphabet[(n>>18)&63];out+=alphabet[(n>>12)&63];out+=i+1<bytes.size()?alphabet[(n>>6)&63]:L'=';out+=i+2<bytes.size()?alphabet[n&63]:L'=';}return out;
}
void svgImageGeometry(const std::map<std::wstring,std::wstring>& attrs){
    if(!attrs.count(L"href")||!attrs.count(L"width")||!attrs.count(L"height"))invalidSvgImage();size_t payload=0;svgImageMime(attrs.at(L"href"),payload);
    for(const auto* key:{L"x",L"y",L"width",L"height"}){auto it=attrs.find(key);if(it==attrs.end())continue;auto value=trim(it->second);wchar_t* end=nullptr;double number=wcstod(value.c_str(),&end);auto suffix=trim(end);if(end==value.c_str()||!std::isfinite(number)||std::abs(number)>1e9||(std::wstring(key)==L"width"||std::wstring(key)==L"height")&&number<0)invalidSvgImage();if(suffix!=L""&&suffix!=L"px"&&suffix!=L"%"&&suffix!=L"in"&&suffix!=L"cm"&&suffix!=L"mm"&&suffix!=L"pt"&&suffix!=L"pc")invalidSvgImage();}
    auto aspect=attrs.find(L"preserveAspectRatio");if(aspect!=attrs.end()){std::wistringstream in(aspect->second);std::wstring align,mode,extra;in>>align;static const std::set<std::wstring> alignments={L"none",L"xMinYMin",L"xMidYMin",L"xMaxYMin",L"xMinYMid",L"xMidYMid",L"xMaxYMid",L"xMinYMax",L"xMidYMax",L"xMaxYMax"};if(!alignments.count(align))invalidSvgImage();if(in>>mode){if(align==L"none"||mode!=L"meet"&&mode!=L"slice"||in>>extra)invalidSvgImage();}}
}
std::vector<char> normalizeEmbeddedImages(const std::vector<char>& bytes,const std::atomic<bool>* cancel){
    auto reader=cssReader(bytes);ComPtr<IStream> output;need(CreateStreamOnHGlobal(nullptr,TRUE,&output));ComPtr<IXmlWriter> writer;need(CreateXmlWriter(__uuidof(IXmlWriter),reinterpret_cast<void**>(writer.GetAddressOf()),nullptr));need(writer->SetOutput(output.Get()));
    XmlNodeType type;HRESULT result;int metadata=-1;uint64_t pixels=0,encodedBytes=0;
    while((result=reader->Read(&type))==S_OK){canceled(cancel);UINT depth=0;need(reader->GetDepth(&depth));const wchar_t *prefix=nullptr,*name=nullptr,*uri=nullptr,*value=nullptr;
        if(type==XmlNodeType_Element){need(reader->GetPrefix(&prefix,nullptr));need(reader->GetLocalName(&name,nullptr));need(reader->GetNamespaceUri(&uri,nullptr));std::wstring tag=name,ns=uri;bool image=metadata<0&&tag==L"image"&&(ns.empty()||ns==L"http://www.w3.org/2000/svg");if(metadata<0&&tag==L"metadata"&&!reader->IsEmptyElement())metadata=int(depth);need(writer->WriteStartElement(prefix,name,uri));
            if(reader->MoveToFirstAttribute()==S_OK){do{need(reader->GetPrefix(&prefix,nullptr));need(reader->GetLocalName(&name,nullptr));need(reader->GetNamespaceUri(&uri,nullptr));need(reader->GetValue(&value,nullptr));if(std::wstring(uri)==L"http://www.w3.org/2000/xmlns/")continue;
                if(image&&std::wstring(name)==L"href"&&(!*uri||std::wstring(uri)==L"http://www.w3.org/1999/xlink")){
                    std::vector<uint8_t> normalized;{auto source=svgImageBytes(value,cancel);auto imagePixels=decodeImageBytes(source,cancel,SVGEmbeddedPixels-pixels);pixels+=imagePixels.pixels.size();normalized=encodePNG(imagePixels,cancel);}
                    if(normalized.size()>SVGEmbeddedBytes-encodedBytes)throw std::runtime_error("SVG embedded images exceed the decode budget.");encodedBytes+=normalized.size();auto data=svgImageBase64(normalized,cancel);need(writer->WriteAttributeString(L"xlink",L"href",L"http://www.w3.org/1999/xlink",data.c_str()));
                }else need(writer->WriteAttributeString(prefix,name,uri,value));
            }while(reader->MoveToNextAttribute()==S_OK);need(reader->MoveToElement());}if(reader->IsEmptyElement())need(writer->WriteEndElement());
        }else if(type==XmlNodeType_EndElement){need(writer->WriteFullEndElement());if(metadata>=0&&int(depth)==metadata+1)metadata=-1;}
        else if(type==XmlNodeType_Text){need(reader->GetValue(&value,nullptr));need(writer->WriteString(value));}
        else if(type==XmlNodeType_Whitespace){need(reader->GetValue(&value,nullptr));need(writer->WriteWhitespace(value));}
        else if(type==XmlNodeType_CDATA){need(reader->GetValue(&value,nullptr));need(writer->WriteCData(value));}
        else if(type==XmlNodeType_Comment){need(reader->GetValue(&value,nullptr));need(writer->WriteComment(value));}
        else if(type!=XmlNodeType_XmlDeclaration)invalidSvgImage();
    }
    need(result);need(writer->Flush());STATSTG stat{};need(output->Stat(&stat,STATFLAG_NONAME));if(stat.cbSize.QuadPart>SVGExpandedBytes)throw std::runtime_error("SVG embedded images exceed the decode budget.");
    std::vector<char> normalized(size_t(stat.cbSize.QuadPart));LARGE_INTEGER zero{};need(output->Seek(zero,STREAM_SEEK_SET,nullptr));ULONG read=0;need(output->Read(normalized.data(),ULONG(normalized.size()),&read));if(read!=normalized.size())throw std::runtime_error("Cannot read normalized SVG.");canceled(cancel);return normalized;
}
