static void documentLimitsTests(const fs::path& root){
    check(sourcePixelBudgetForMemory(0)==200000000&&sourcePixelBudgetForMemory(512ull*1024*1024)==200000000,"document capacity falls back to the established Windows floor on missing or low memory");
    check(sourcePixelBudgetForMemory(2ull*1024*1024*1024)==200000000&&sourcePixelBudgetForMemory(8ull*1024*1024*1024)==536870912,"document capacity uses a quarter of physical memory measured at four bytes per pixel");
    check(sourcePixelBudgetForMemory(16ull*1024*1024*1024)==800000000&&sourcePixelBudgetForMemory(UINT64_MAX)==800000000,"document capacity caps at 800 MP without overflow for extreme memory values");
    MEMORYSTATUSEX memory{};memory.dwLength=sizeof(memory);auto expected=sourcePixelBudgetForMemory(GlobalMemoryStatusEx(&memory)?memory.ullTotalPhys:0);check(MaxSourcePixels==expected,"runtime document limit uses actual Windows physical memory and remains fixed for the process");
    Document d;d.id=newID();d.width=64;d.height=64;d.active=0;auto base=layer(1000,1000,solid(20,80,180));
    auto count=std::min<uint64_t>(256,MaxSourcePixels/1000000);for(uint64_t i=0;i<count;++i){auto l=base;l.id=newID();l.width=l.height=64;d.layers.push_back(l);}validate(d);
    check(documentSourcePixels(d)==count*1000000&&remainingSourcePixels(d)==MaxSourcePixels-count*1000000,"document source accounting charges every layer even when copies share an immutable image");
    check(MaxSourcePixels==200000000||documentSourcePixels(d)>64000000,"higher memory allows real raster layers beyond the previous global 64 MP cap");
    auto masked=d;masked.layers[0].mask=std::make_shared<GrayImage>(1000,1000,128);check(documentSourcePixels(masked)==documentSourcePixels(d)+1000000,"pixel masks count against the same aggregate document budget");
    rejects([&]{remainingSourcePixels(masked,documentSourcePixels(d));},"remaining capacity rejects an already over-budget document instead of unsigned wraparound");
    check(remainingSourcePixels(d,documentSourcePixels(d))==0,"a document exactly at a supplied budget has zero remaining capacity");
    auto beyond=d;beyond.layers.clear();auto large=layer(2500,2500,solid(1,2,3));for(uint64_t i=0;i<=MaxSourcePixels/6250000;++i){auto l=large;l.id=newID();beyond.layers.push_back(l);}rejects([&]{validate(beyond);},"aggregate capacity still rejects genuinely oversized logical documents before replacement");
    Image swatch(8,6);std::fill(swatch.pixels.begin(),swatch.pixels.end(),solid(30,120,200));auto file=root/L"capacity-source.png";savePNG(swatch,file);auto bytes=encodePNG(swatch);
    rejects([&]{loadImage(file,nullptr,47);},"ordinary file import preflights remaining capacity from metadata before full pixel conversion");
    rejects([&]{decodeImageBytes(bytes,nullptr,47);},"virtual image decoding preflights the same remaining capacity");
    check(loadImage(file,nullptr,48).pixels.size()==48&&decodeImageBytes(bytes,nullptr,48).pixels.size()==48,"file and in-memory decode accept exact remaining capacity");
    GrayImage mask(8,6,128);auto maskPath=root/L"capacity-mask.png";saveMaskPNG(mask,maskPath);rejects([&]{loadMaskPNG(maskPath,47);},"project mask loading rejects capacity before allocating the gray raster");check(loadMaskPNG(maskPath,48).at(2,2)==128,"project mask decoding accepts exact remaining capacity");
    std::atomic<bool> canceled{true};rejects([&]{loadImage(file,&canceled,48);},"pre-canceled budget-aware decode never publishes pixels");
    checkSize(30000,2000);checkSize(8000,8000);checkSize(20000,10000);
    rejects([&]{checkSize(30001,1);},"single surface rejects a side over 30000 before allocation");
    rejects([&]{checkSize(20001,10000);},"single surface rejects an area over 200 megapixels before allocation");
    check(swatch.at(2,2).r==30&&MaxPixels==200000000&&MaxSide==30000,"surface and aggregate limits are enforced independently");
    std::cout<<"CAPACITY physical-bytes="<<memory.ullTotalPhys<<" source-pixels="<<MaxSourcePixels<<" tested-shared-logical-pixels="<<documentSourcePixels(d)<<"\n";
}
