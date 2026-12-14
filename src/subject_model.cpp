#include "subject_model.h"
#include "image_ops.h"
#include "camera_raw_rows.h"
#include "../vendor/onnxruntime_c_api.h"
#include <windows.h>
#include <thread>
#include <mutex>
#include <chrono>
#include <fstream>
namespace comp { namespace {
struct SubjectRuntime {
    HMODULE library=nullptr;const OrtApi* api=nullptr;OrtEnv* env=nullptr;OrtSessionOptions* options=nullptr;OrtSession* session=nullptr;
    OrtAllocator* allocator=nullptr;char* inputName=nullptr;char* outputName=nullptr;
    void check(OrtStatus* status){if(status){std::string message=api->GetErrorMessage(status);api->ReleaseStatus(status);throw std::runtime_error("Subject recognition failed: "+message);}}
    void clear(){if(api){if(inputName)allocator->Free(allocator,inputName);if(outputName)allocator->Free(allocator,outputName);if(session)api->ReleaseSession(session);if(options)api->ReleaseSessionOptions(options);if(env)api->ReleaseEnv(env);}if(library)FreeLibrary(library);library=nullptr;api=nullptr;env=nullptr;options=nullptr;session=nullptr;inputName=outputName=nullptr;}
    ~SubjectRuntime(){clear();}
    void open(const std::filesystem::path& component){
        auto dll=std::filesystem::absolute(component/L"onnxruntime.dll"),model=std::filesystem::absolute(component/L"u2netp.onnx");
        if(!std::filesystem::exists(dll)||!std::filesystem::exists(model))throw std::runtime_error("Install the offline subject component in components/subject next to the program first.");
        if(std::filesystem::file_size(model)!=4574861)throw std::runtime_error("The offline subject model is damaged. Reinstall the subject component.");
        library=LoadLibraryExW(dll.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!library)throw std::runtime_error("Cannot load the offline subject runtime. Reinstall the x64 subject component.");
        using Entry=const OrtApiBase* (ORT_API_CALL*)();auto entry=reinterpret_cast<Entry>(GetProcAddress(library,"OrtGetApiBase"));
        if(!entry||(api=entry()->GetApi(ORT_API_VERSION))==nullptr)throw std::runtime_error("The offline subject runtime version is unsupported.");
        check(api->CreateEnv(ORT_LOGGING_LEVEL_ERROR,"Compositor.Subject",&env));check(api->DisableTelemetryEvents(env));
        check(api->CreateSessionOptions(&options));check(api->SetIntraOpNumThreads(options,4));check(api->SetInterOpNumThreads(options,1));
        check(api->SetSessionGraphOptimizationLevel(options,ORT_ENABLE_ALL));check(api->CreateSession(env,model.c_str(),options,&session));
        check(api->GetAllocatorWithDefaultOptions(&allocator));check(api->SessionGetInputName(session,0,allocator,&inputName));check(api->SessionGetOutputName(session,0,allocator,&outputName));
    }
};
struct SubjectRun {
    SubjectRuntime& runtime;OrtMemoryInfo* memory=nullptr;OrtValue* input=nullptr;OrtValue* output=nullptr;OrtRunOptions* options=nullptr;OrtTensorTypeAndShapeInfo* shape=nullptr;
    ~SubjectRun(){auto a=runtime.api;if(shape)a->ReleaseTensorTypeAndShapeInfo(shape);if(output)a->ReleaseValue(output);if(input)a->ReleaseValue(input);if(memory)a->ReleaseMemoryInfo(memory);if(options)a->ReleaseRunOptions(options);}
};
}
void prepareEmbeddedSubject(const std::filesystem::path& component){
    static std::mutex extractionMutex;std::lock_guard<std::mutex> lock(extractionMutex);
    struct Item {int id;const wchar_t* name;};
    const Item items[]={{201,L"onnxruntime.dll"},{202,L"onnxruntime_providers_shared.dll"},{203,L"u2netp.onnx"},{204,L"msvcp140.dll"},{205,L"msvcp140_1.dll"},{206,L"vcruntime140.dll"},{207,L"vcruntime140_1.dll"}};
    std::error_code ec;std::filesystem::create_directories(component,ec);if(ec)throw std::runtime_error("Cannot create subject cache beside the program. Check folder permissions.");
    for(const auto& item:items){
        HRSRC resource=FindResourceW(nullptr,MAKEINTRESOURCEW(item.id),RT_RCDATA);if(!resource)throw std::runtime_error("Embedded subject component is missing.");
        DWORD size=SizeofResource(nullptr,resource);auto loaded=LoadResource(nullptr,resource);auto data=static_cast<const char*>(LockResource(loaded));if(!data||!size)throw std::runtime_error("Embedded subject component is damaged.");
        auto destination=component/item.name;bool matches=false;
        if(std::filesystem::is_regular_file(destination,ec)&&!ec&&std::filesystem::file_size(destination,ec)==size&&!ec){
            std::ifstream input(destination,std::ios::binary);std::array<char,65536> block{};size_t offset=0;matches=bool(input);
            while(matches&&offset<size){size_t length=std::min<size_t>(block.size(),size-offset);input.read(block.data(),length);matches=input.gcount()==std::streamsize(length)&&std::memcmp(block.data(),data+offset,length)==0;offset+=length;}
        }
        if(matches)continue;
        auto temporary=destination;temporary+=L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
        {std::ofstream output(temporary,std::ios::binary|std::ios::trunc);output.write(data,size);output.flush();if(!output){output.close();std::filesystem::remove(temporary,ec);throw std::runtime_error("Cannot write subject cache beside the program. Check folder permissions.");}}
        if(!MoveFileExW(temporary.c_str(),destination.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){std::filesystem::remove(temporary,ec);throw std::runtime_error("Cannot install subject cache. Close other instances and check folder permissions.");}
    }
}
std::shared_ptr<GrayImage> detectSubject(const Image& image,const std::filesystem::path& component,const std::atomic<bool>* cancel){
    checkSize(image.width,image.height);if(image.pixels.size()!=size_t(image.width)*image.height)throw std::runtime_error("Invalid selection source.");imageOperationCancelled(cancel);
    // A transparent/constant image has no distinguishable subject. Do not
    // amplify near-constant model output into a fabricated foreground.
    auto extrema=std::minmax_element(image.pixels.begin(),image.pixels.end(),[](Pixel a,Pixel b){return a.a<b.a;});
    if(extrema.second->a==0)throw std::runtime_error("No foreground subject was detected. Try a more distinct subject.");
    static std::mutex mutex;static std::unique_ptr<SubjectRuntime> cached;static std::filesystem::path cachedPath;
    std::unique_lock<std::mutex> lock(mutex,std::defer_lock);while(!lock.try_lock()){imageOperationCancelled(cancel);std::this_thread::sleep_for(std::chrono::milliseconds(5));}
    imageOperationCancelled(cancel);auto absolute=std::filesystem::absolute(component);
    if(!cached||cachedPath!=absolute){auto next=std::make_unique<SubjectRuntime>();next->open(absolute);cached=std::move(next);cachedPath=absolute;}
    auto& rt=*cached;auto api=rt.api;SubjectRun run{rt};
    constexpr int side=320;constexpr size_t count=side*side;std::vector<float> input(count*3);float maximum=1e-6f;
    // RGB on white for transparent input. CPU bicubic replaces Pillow Lanczos;
    // the model's own RGB mean/std and image-maximum normalization are retained.
    for(int y=0;y<side;++y){imageOperationCancelled(cancel);for(int x=0;x<side;++x)for(int c=0;c<3;++c){
        double value=resizepixels::sampleChannel((x+.5)*image.width/side,(y+.5)*image.height/side,image.width,image.height,ResizeSampling::High,[&](int xx,int yy){auto p=image.at(xx,yy);return double((&p.b)[2-c]+255-p.a);});
        auto v=float(std::clamp(value,0.,255.));input[size_t(c)*count+size_t(y)*side+x]=v;maximum=std::max(maximum,v);
    }}
    const float mean[3]={.485f,.456f,.406f},deviation[3]={.229f,.224f,.225f};
    for(int c=0;c<3;++c)for(size_t i=0;i<count;++i)input[size_t(c)*count+i]=(input[size_t(c)*count+i]/maximum-mean[c])/deviation[c];
    rt.check(api->CreateCpuMemoryInfo(OrtArenaAllocator,OrtMemTypeDefault,&run.memory));int64_t dimensions[]={1,3,side,side};
    rt.check(api->CreateTensorWithDataAsOrtValue(run.memory,input.data(),input.size()*sizeof(float),dimensions,4,ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT,&run.input));rt.check(api->CreateRunOptions(&run.options));
    std::atomic<bool> finished{false};std::thread watcher([&]{while(!finished.load()){if(cancel&&cancel->load()){auto status=api->RunOptionsSetTerminate(run.options);if(status)api->ReleaseStatus(status);return;}std::this_thread::sleep_for(std::chrono::milliseconds(4));}});
    const char* inputs[]={rt.inputName};const char* outputs[]={rt.outputName};const OrtValue* values[]={run.input};
    auto status=api->Run(rt.session,run.options,inputs,values,1,outputs,1,&run.output);finished.store(true);watcher.join();rt.check(status);imageOperationCancelled(cancel);
    rt.check(api->GetTensorTypeAndShape(run.output,&run.shape));size_t rank=0;rt.check(api->GetDimensionsCount(run.shape,&rank));int64_t shape[4]={};
    ONNXTensorElementDataType type;rt.check(api->GetTensorElementType(run.shape,&type));if(rank!=4||type!=ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT)throw std::runtime_error("Unexpected subject model output.");
    rt.check(api->GetDimensions(run.shape,shape,4));if(shape[0]!=1||shape[1]!=1||shape[2]!=side||shape[3]!=side)throw std::runtime_error("Unexpected subject model output.");
    float* predicted=nullptr;rt.check(api->GetTensorMutableData(run.output,reinterpret_cast<void**>(&predicted)));float low=1e30f,high=-1e30f;
    for(size_t i=0;i<count;++i){if(!std::isfinite(predicted[i]))throw std::runtime_error("Unexpected subject model output.");low=std::min(low,predicted[i]);high=std::max(high,predicted[i]);}
    if(high-low<.001f)throw std::runtime_error("No foreground subject was detected. Try a more distinct subject.");
    std::vector<uint8_t> coarse(count);for(size_t i=0;i<count;++i)coarse[i]=uint8_t(std::clamp((predicted[i]-low)/(high-low)*255.f,0.f,255.f));
    auto result=std::make_shared<GrayImage>(image.width,image.height);std::atomic<size_t> visible{0};
    cameraRawRows(image.width,image.height,4,[&](int first,int last){size_t localVisible=0;for(int y=first;y<last;++y){imageOperationCancelled(cancel);for(int x=0;x<image.width;++x){
        double value=resizepixels::sampleChannel((x+.5)*side/image.width,(y+.5)*side/image.height,side,side,ResizeSampling::High,[&](int xx,int yy){return double(coarse[size_t(yy)*side+xx]);});
        auto v=uint8_t(std::lround(std::clamp(value,0.,255.)));result->at(x,y)=image.at(x,y).a?v:0;localVisible+=v>=128&&image.at(x,y).a>=128;
    }}visible.fetch_add(localVisible,std::memory_order_relaxed);});
    if(!visible.load())throw std::runtime_error("No foreground subject was detected. Try a more distinct subject.");return result;
}
}
