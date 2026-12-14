#include "../src/psd_import.h"
#include "psd_fixture.h"
static void psdTests(const fs::path& root){
 using namespace psdFixture;auto dir=root/L"psd-fixtures";fs::create_directories(dir);
 for(bool large:{false,true})for(int mode:{1,3})for(int depth:{8,16})for(int method:{0,1,2,3}){
    const int channels=mode==1?2:4;
    Writer file;
    file.key("8BPS");file.n(large?2:1,2);file.n(0,6);file.n(channels,2);
    file.n(2,4);file.n(3,4);file.n(depth,2);file.n(mode,2);
    file.n(0,4);file.n(0,4);file.n(0,large?8:4);file.n(method,2);
    Writer raw;
    for(int c=0;c<channels;++c)for(int y=0;y<2;++y){
        int previous=0;
        if(method==1){file.n(1+3*depth/8,large?4:2);raw.n(3*depth/8-1,1);}
        for(int x=0;x<3;++x){
            const int value=(c==channels-1?128:(x==1?240:25)+c+y)*(depth==16?257:1);
            raw.n(method==3?value-previous:value,depth/8);
            previous=value;
        }
    }
    file.add(method>=2?storedZlib(raw.b):raw.b);
    auto converted=decodePSDWithConversions(file.b.data(),file.b.size());
    auto pixel=converted.document.layers.at(0).image->at(2,1);
    auto expected=solid(26,mode==1?26:27,mode==1?26:28,128);
    check(converted.conversions.size()==size_t((mode==1)+(depth==16))&&
        !memcmp(&pixel,&expected,sizeof(Pixel)),"PSD and PSB composite sample depth, prediction, color and alpha");
    file.b.pop_back();
    rejects([&]{decodePSDWithConversions(file.b.data(),file.b.size());},"truncated Photoshop composite rejected");
 }
 for(bool large:{false,true}){
    const int length=large?8:4;
    const int channels=large?1:3;
    Writer layers,payload;
    layers.n(2,2);
    for(int index=0;index<2;++index){
        layers.n(0,4);layers.n(0,4);layers.n(128,4);layers.n(256,4);
        layers.n(channels+2,2);
        for(int id=-2;id<channels;++id){
            Writer samples;
            for(int y=0;y<128;++y)for(int x=0;x<256;++x){
                int value=id==-2?(index&&x<128?0:255):id==-1?(index?180:255):
                    id==0?(index?240:x):id==1?y:40;
                samples.n(value*257,2);
            }
            auto bytes=storedZlib(std::move(samples.b));
            layers.n(id,2);layers.n(2+bytes.size(),length);
            payload.n(2,2);payload.add(bytes);
        }
        layers.key("8BIMnorm");layers.n(255,1);layers.n(0,3);
        Writer extra;extra.n(20,4);extra.n(0,4);extra.n(0,4);extra.n(128,4);extra.n(256,4);
        extra.n(255,1);extra.n(0,3);extra.n(0,4);extra.n(3,1);extra.key(index?"Top":"Low");
        layers.block(extra.b);
    }
    layers.add(payload.b);
    while(layers.b.size()%4)layers.n(0,1);
    Writer section;section.n(0,length);section.n(0,4);section.key("8BIMLr16");section.block(layers.b,length);
    Writer file;file.key("8BPS");file.n(large?2:1,2);file.n(0,6);file.n(channels,2);
    file.n(128,4);file.n(256,4);file.n(16,2);file.n(large?1:3,2);file.n(0,4);file.n(0,4);file.block(section.b,length);
    auto staged=decodePSDWithConversions(file.b.data(),file.b.size());
    auto& doc=staged.document;
    check(doc.layers.size()==2&&doc.layers[1].mask&&doc.layers[1].mask->at(10,10)==0&&
          doc.layers[1].mask->at(155,10)==255&&doc.layers[1].image->at(3,2).a==180&&
          doc.layers[0].image->at(17,22).g==(large?17:22),"16-bit Lr16 retains both layers, independent masks, gray/RGB values and alpha");
    const auto flat=composite(doc);
    file.n(0,2);
    for(int c=0;c<channels;++c)for(auto pixel:flat.pixels)
        file.n((c==0?pixel.r:c==1?pixel.g:pixel.b)*257,2);
    write(dir/(large?L"gray16-layers.psb":L"rgb16-layers.psd"),file.b);
    auto saved=dir/(large?L"gray16.comp":L"rgb16.comp");
    saveProject(doc,saved);
    auto reopened=loadProject(saved);
    check(reopened.layers.size()==2&&reopened.layers[1].mask->pixels==doc.layers[1].mask->pixels&&
        !memcmp(composite(reopened).pixels.data(),flat.pixels.data(),flat.pixels.size()*4),"16-bit converted layers survive project round trip");
 }
 auto decode=[](const Bytes& b){return decodePSD(b.data(),b.size());};
 for(bool large:{false,true})for(bool rle:{false,true}){
    Spec wide;wide.name=L"超宽图层";wide.x=-31998;wide.y=1;wide.w=32000;wide.h=2;wide.rle=rle;wide.gradient=true;wide.r=20;auto wideBytes=make({wide},large,4,4);rejects([&]{decodePSD(wideBytes.data(),wideBytes.size());},"strict import rejects oversize layer instead of cropping silently");auto wideResult=decodePSDWithConversions(wideBytes.data(),wideBytes.size());check(wideResult.conversions.size()==1&&wideResult.conversions[0].kind==PSDConversionKind::CropToCanvas&&wideResult.document.layers[0].image&&wideResult.document.layers[0].image->width==2&&wideResult.document.layers[0].image->height==2,"oversize source side crops to bounded visible intersection after explicit review");check(wideResult.document.layers[0].image->at(0,0).r==uint8_t((20+31998)&255)&&wideResult.document.layers[0].image->at(1,1).r==uint8_t((20+31999+13)&255),"oversize raw and PackBits source crops retain correct source offsets");
    Spec overhang;overhang.name=L"Overhang";overhang.x=-2;overhang.y=1;overhang.w=6;overhang.h=3;overhang.r=20;overhang.gradient=true;overhang.rle=rle;auto bytes=make({overhang},large,4,4);auto untouched=decodePSDWithConversions(bytes.data(),bytes.size(),18);check(untouched.conversions.empty()&&untouched.document.layers[0].x==-2&&untouched.document.layers[0].image->width==6,"fitting PSD retains off-canvas pixels and does not request conversion");
    rejects([&]{decodePSD(bytes.data(),bytes.size(),12);},"strict PSD refuses destructive canvas crop");auto staged=decodePSDWithConversions(bytes.data(),bytes.size(),12);auto& layer=staged.document.layers[0];check(staged.conversions.size()==1&&staged.conversions[0].kind==PSDConversionKind::CropToCanvas&&layer.x==0&&layer.y==1&&layer.image->width==4&&layer.image->height==3,"over-budget PSD reports cropped raster and stages exact canvas geometry");bool matches=true;for(int y=0;y<3;++y)for(int x=0;x<4;++x)matches&=layer.image->at(x,y).r==untouched.document.layers[0].image->at(x+2,y).r;check(matches,"cropped raw or PackBits channels match original source pixels");rejects([&]{decodePSDWithConversions(bytes.data(),bytes.size(),11);},"PSD still exceeding the budget is rejected without committing");
    Spec outside=overhang;outside.x=6;outside.w=2;outside.h=2;auto off=make({outside},large,4,4);auto result=decodePSDWithConversions(off.data(),off.size(),1);check(result.conversions.size()==1&&result.conversions[0].kind==PSDConversionKind::CropToCanvas&&!result.document.layers[0].image,"off-canvas layer survives as empty layer with explicit crop report");
    overhang.mask=true;overhang.mx=-2;overhang.my=1;overhang.mw=6;overhang.mh=3;overhang.maskDefault=255;overhang.maskValue=0;bytes=make({overhang},large,4,4);staged=decodePSDWithConversions(bytes.data(),bytes.size(),24);check(staged.conversions.size()==1&&staged.document.layers[0].mask&&staged.document.layers[0].mask->width==4&&staged.document.layers[0].mask->at(0,0)==0,"cropped image and independent mask retain their document placement");
    Spec maskedOutside;maskedOutside.name=L"Outside masked";maskedOutside.x=8;maskedOutside.y=8;maskedOutside.w=6;maskedOutside.h=6;maskedOutside.rle=rle;maskedOutside.mask=true;maskedOutside.mx=1;maskedOutside.my=1;maskedOutside.mw=2;maskedOutside.mh=2;maskedOutside.maskDefault=255;maskedOutside.maskValue=0;auto outsideBytes=make({maskedOutside},large,4,4);auto stagedOutside=decodePSDWithConversions(outsideBytes.data(),outsideBytes.size(),16);auto& emptyLayer=stagedOutside.document.layers[0];check(stagedOutside.conversions.size()==1&&stagedOutside.conversions[0].kind==PSDConversionKind::CropToCanvas&&!emptyLayer.image&&emptyLayer.mask&&emptyLayer.mask->width==4&&emptyLayer.mask->at(1,1)==0&&emptyLayer.mask->at(0,0)==255,"off-canvas image preserves intersecting independent mask and default color");rejects([&]{decodePSDWithConversions(outsideBytes.data(),outsideBytes.size(),15);},"off-canvas mask canvas grid remains within pixel budget");
    maskedOutside.mx=9;maskedOutside.my=9;auto noPatch=make({maskedOutside},large,4,4);auto defaultMask=decodePSDWithConversions(noPatch.data(),noPatch.size(),16);check(defaultMask.document.layers[0].mask&&defaultMask.document.layers[0].mask->at(0,0)==255,"off-canvas empty mask retains original mask default");
    Spec divider;divider.section=3;Spec child;child.name=L"Child";child.x=-2;child.y=-2;child.w=6;child.h=6;child.rle=rle;Spec folder;folder.name=L"Folder mask";folder.section=1;folder.blend="pass";folder.mask=true;folder.mx=-2;folder.my=-2;folder.mw=6;folder.mh=6;folder.maskDefault=255;folder.maskValue=0;folder.rle=rle;auto groupBytes=make({divider,child,folder},large,4,4);auto group=decodePSDWithConversions(groupBytes.data(),groupBytes.size(),32);auto& parent=group.document.layers[1];check(parent.isGroup&&parent.mask&&parent.mask->at(0,0)==0&&group.document.layers[0].parentID==parent.id,"cropped folder mask remains attached to correct folder and preserves document coordinates");check(std::any_of(group.conversions.begin(),group.conversions.end(),[&](const PSDConversion& c){return c.kind==PSDConversionKind::CropToCanvas&&c.layerID==parent.id;}),"folder crop report follows the final folder identity");
 }
 for(bool large:{false,true})for(bool rle:{false,true}){
    Spec s;s.name=L"像素 🎨";s.x=-1;s.y=2;s.a=128;s.rle=rle;s.opacity=128;s.fill=128;s.blend="mul ";auto bytes=make({s},large);auto d=decode(bytes);auto& l=d.layers.at(0);
    check(d.width==8&&d.height==6&&d.resolution==144&&l.name==s.name,"PSD/PSB header resolution and Unicode surrogate name");
    check(l.x==-1&&l.y==2&&l.width==4&&l.height==3&&l.blend==Blend::Multiply&&std::abs(l.opacity-128.*128/(255*255))<1e-10,"PSD geometry negative origin blend opacity and fill");
    auto pixel=l.image->at(0,0);check(pixel.a==128&&pixel.r==100&&pixel.g==40&&pixel.b==15,"PSD raw/PackBits channels convert to premultiplied BGRA exactly");
    auto merged=decode(make({},large,8,6,rle));check(merged.layers.size()==1&&merged.layers[0].image->at(7,5).b==180,"PSD/PSB background only raw and PackBits image import");
 }
 auto bytes=make(grouped());auto d=decode(bytes);check(d.layers.size()==5&&d.layers[1].parentID==d.layers[3].id&&d.layers[2].maskSourceID==d.layers[1].id&&!d.layers.back().visible,"PSD group divider nesting clipping and hidden layers retained");
 check(d.layers[1].mask->at(0,0)==255&&d.layers[1].mask->at(1,1)==0&&d.layers[1].mask->at(3,1)==255,"PSD offset mask patch is placed on layer grid with white outside default");
 auto expected=composite(d);auto save=dir/L"分层往返.comp";saveProject(d,save);auto reopened=loadProject(save);auto actual=composite(reopened);
 check(reopened.layers.size()==5&&reopened.layers[2].maskSourceID==reopened.layers[1].id&&reopened.layers[1].parentID==reopened.layers[3].id&&!memcmp(expected.pixels.data(),actual.pixels.data(),expected.pixels.size()*4),"PSD all layers masks links and composite pixels survive project save/reopen");
 d.layers[1].visible=false;saveProject(d,save);auto second=loadProject(save);check(!second.layers[1].visible&&second.layers[1].mask->at(1,1)==0,"PSD imported project overwrite retains edited visibility and mask");
 auto dest=Document{};dest.id=newID();dest.width=20;dest.height=10;auto inserted=insertPSD(dest,reopened,L"PSD group");check(inserted.layers.size()==6&&inserted.layers[1].parentID==inserted.layers[0].id&&inserted.layers[2].x==2&&inserted.width==20&&inserted.active==0,"PSD import wraps existing canvas and preserves original coordinates");
 {auto source=reopened;auto& positioned=source.layers[1];positioned.mask=std::make_shared<GrayImage>(int(positioned.width),int(positioned.height),uint8_t(128));positioned.maskLinked=false;positioned.maskPlacement=Placement{3,4,positioned.width,positioned.height,0,false,false};auto placed=insertPSD(dest,source,L"At point",std::make_pair(7.,8.));double left=1e20,top=1e20,right=-1e20,bottom=-1e20;for(size_t i=1;i<placed.layers.size();++i)if(!placed.layers[i].isGroup){const auto& l=placed.layers[i];left=std::min(left,l.x);top=std::min(top,l.y);right=std::max(right,l.x+l.width);bottom=std::max(bottom,l.y+l.height);}auto& moved=placed.layers[2];check(std::abs((left+right)/2-7)<1e-9&&std::abs((top+bottom)/2-8)<1e-9,"PSD drop places whole incoming content bounds at the requested point");check(moved.maskPlacement&&std::abs((moved.maskPlacement->x-3)-(moved.x-positioned.x))<1e-9&&std::abs((moved.maskPlacement->y-4)-(moved.y-positioned.y))<1e-9&&!moved.maskLinked,"PSD drop translates independent mask placement with its source layer");saveProject(placed,dir/L"drop-position.comp");auto savedDrop=loadProject(dir/L"drop-position.comp");check(samePlacement(savedDrop.layers[2],moved)&&savedDrop.layers[2].maskPlacement&&samePlacement(*savedDrop.layers[2].maskPlacement,*moved.maskPlacement),"PSD drop placement and independent mask survive project save and reopen");rejects([&]{insertPSD(dest,source,L"Bad",std::make_pair(std::numeric_limits<double>::quiet_NaN(),0.));},"nonfinite PSD drop position is rejected");}
 auto twice=insertPSD(inserted,reopened,L"Again");validate(twice);check(twice.layers.size()==12&&twice.layers[8].id!=twice.layers[2].id&&twice.layers[9].maskSourceID==twice.layers[8].id,"PSD repeated import remaps nested identities and clipping links");
 History h;h.push(dest);auto undo=inserted;check(h.undo(undo)&&undo.layers.empty()&&h.redo(undo)&&undo.layers.size()==6,"PSD grouped import is one undoable edit");
 Spec mask;mask.x=-2;mask.y=-1;mask.mask=true;mask.mx=1;mask.my=1;mask.maskDefault=0;mask.maskValue=255;mask.maskFlags=3;auto masked=decode(make({mask}));auto& m=masked.layers[0];check(!m.maskEnabled&&!m.maskLinked&&m.mask->at(1,1)==255&&m.mask->at(0,0)==0,"PSD disabled unlinked black-default offset mask metadata");
 saveProject(masked,dir/L"mask.comp");auto mr=loadProject(dir/L"mask.comp");check(!mr.layers[0].maskEnabled&&!mr.layers[0].maskLinked&&mr.layers[0].mask->at(1,1)==255,"PSD disabled and unlinked mask persists through save/reopen");
 Spec div;div.section=3;Spec group;group.section=2;group.blend="pass";group.mask=true;group.mx=1;group.my=1;Spec leaf;auto nested=decode(make({div,div,leaf,group,group}));check(nested.layers.size()==3&&nested.layers[0].parentID==nested.layers[1].id&&nested.layers[1].parentID==nested.layers[2].id&&nested.layers[2].mask->width==8,"PSD nested groups and group canvas-grid masks preserved");
 const char* keys[]={"norm","dark","mul ","idiv","lbrn","lite","scrn","div ","lddg","over","sLit","hLit","vLit","lLit","pLit","hMix","diff","smud","fsub","fdiv","hue ","sat ","colr","lum "};
 for(int i=0;i<BlendCount;++i){Spec s;s.blend=keys[i];check(decode(make({s})).layers[0].blend==Blend(i),"PSD blend key maps to matching compositor mode");}
 for(auto key:{"TySh","txt2","vmsk","SoLd","lfx2","levl","curv","hue2","SoCo","unknown"}){Spec s;s.unsupportedKey=std::string(key).substr(0,4);rejects([&]{decode(make({s}));},"PSD unsupported semantic data rejected rather than silently flattened");}
 Spec invalid;invalid.clip=true;rejects([&]{decode(make({invalid}));},"PSD orphan clipping base rejected");invalid.clip=false;invalid.blend="diss";rejects([&]{decode(make({invalid}));},"PSD unsupported blend rejected");
 rejects([&]{decode(make({div,leaf}));},"PSD unmatched opening group rejected");rejects([&]{decode(make({group}));},"PSD unmatched closing group rejected");
 group.blend="norm";rejects([&]{decode(make({div,leaf,group}));},"PSD isolated Normal group cannot silently become pass-through");
 auto truncated=make({leaf}); // layer sections are mandatory; merged tail is intentionally not used for layered documents.
 size_t mergedBytes=2+8*6*3;for(size_t n=0;n<truncated.size()-mergedBytes;++n){bool failed=false;try{decodePSD(truncated.data(),n);}catch(...){failed=true;}if(!failed)throw std::runtime_error("PSD accepted a truncated layer section");}check(true,"PSD rejects every truncated prefix through final layer section");
 auto corrupt=truncated;corrupt[22]=0;corrupt[23]=16;rejects([&]{decode(corrupt);},"PSD rejects 16-bit source without replacing document");corrupt=truncated;corrupt[25]=4;rejects([&]{decode(corrupt);},"PSD rejects CMYK mode");
 auto marker=std::search(truncated.begin(),truncated.end(),std::begin("8BIMnorm"),std::end("8BIMnorm")-1);check(marker!=truncated.end(),"PSD fixture record marker exists");auto off=size_t(marker-truncated.begin());corrupt=truncated;for(size_t i=off+12;i<off+16;++i)corrupt[i]=255;rejects([&]{decode(corrupt);},"PSD extra length overflow bounded by record section");
 rejects([&]{decodePSD(bytes.data(),bytes.size(),1);},"PSD source pixel budget checked before image allocation");std::atomic<bool> cancel{true};rejects([&]{decodePSD(bytes.data(),bytes.size(),MaxSourcePixels,&cancel);},"PSD canceled decode produces no document");
 auto path=dir/L"中文 分层.PSB";write(path,make(grouped(),true));check(isPSD(path)&&loadPSD(path).layers.size()==5,"PSD signature detection and mapped Unicode file path");write(dir/L"renamed.bin",bytes);check(isPSD(dir/L"renamed.bin"),"PSD detection uses magic rather than extension");
 auto noMagic=bytes;noMagic[0]=0;write(dir/L"bad.psd",noMagic);check(!isPSD(dir/L"bad.psd"),"PSD suffix alone cannot pass signature detection");
 for(bool large:{false,true}){Spec r;r.rle=true;auto compressed=make({r},large);auto row=channel(4,3,255,true,large);auto p=std::search(compressed.begin(),compressed.end(),row.begin(),row.end());check(p!=compressed.end(),"PSD compressed fixture plane located");auto i=size_t(p-compressed.begin());compressed[i+1]=2;rejects([&]{decode(compressed);},"PSD ZIP compression rejected explicitly");compressed[i+1]=1;compressed[i+2+(large?4:2)*3]=250;rejects([&]{decode(compressed);},"PSD PackBits row expansion overflow rejected");}
 auto alphaMerged=make({});alphaMerged[13]=4;alphaMerged.insert(alphaMerged.end(),48,128);auto transparent=decode(alphaMerged);check(transparent.layers[0].image->at(0,0).a==128&&transparent.layers[0].image->at(0,0).r==30,"PSD merged fourth channel is premultiplied transparency");
 auto psbHuge=make({leaf},true);for(size_t i=62;i<70;++i)psbHuge[i]=255;rejects([&]{decode(psbHuge);},"PSB 64-bit section overflow rejected without allocation");
 Spec longRow;longRow.w=260;longRow.h=2;longRow.rle=true;auto runs=decode(make({longRow},true,260,2));check(runs.layers[0].image->at(259,1).r==200,"PSB PackBits multiple 128-byte repeat runs per row");
 Spec literal;literal.w=1;literal.h=3;literal.rle=true;auto lit=decode(make({literal}));check(lit.layers[0].image->at(0,2).r==200,"PSD PackBits one-byte literal runs decode exactly");
 auto badRow=make({literal});auto pattern=channel(1,3,255,true,false);auto where=std::search(badRow.begin(),badRow.end(),pattern.begin(),pattern.end());check(where!=badRow.end(),"PSD literal plane fixture located");auto pos=size_t(where-badRow.begin());badRow[pos+8]=128;badRow[pos+9]=128;rejects([&]{decode(badRow);},"PSD PackBits NOP-only short row rejected");
 Spec perf;perf.w=2048;perf.h=1536;perf.rle=true;auto perfBytes=make({perf,perf,perf,perf},false,2048,1536);auto began=std::chrono::steady_clock::now();auto pd=decode(perfBytes);auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-began).count();check(pd.layers.size()==4&&pd.layers[3].image->at(2047,1535).r==200,"PSD representative 2048x1536 four-layer decode preserves complete resolution");std::cout<<"PSD_BENCH 2048x1536 / 4 layers decode_ms="<<elapsed<<"\n";
}
