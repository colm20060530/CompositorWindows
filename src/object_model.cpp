#include "subject_model.h"
#include "image_ops.h"
#include "object_edge.h"
#include "../vendor/onnxruntime_c_api.h"
#include <windows.h>
#include <thread>
#include <mutex>
#include <chrono>
#include <fstream>
#include <cstring>

namespace comp {
void prepareEmbeddedObject(const std::filesystem::path& component){
    prepareEmbeddedSubject(component);
    static std::mutex extraction;std::lock_guard<std::mutex> lock(extraction);
    HRSRC resource=FindResourceW(nullptr,MAKEINTRESOURCEW(208),RT_RCDATA);if(!resource)throw std::runtime_error("Embedded object model is missing.");
    DWORD size=SizeofResource(nullptr,resource);auto data=static_cast<const char*>(LockResource(LoadResource(nullptr,resource)));if(!data||size!=24032356)throw std::runtime_error("Embedded object model is damaged.");
    auto dest=component/L"rtmdet-ins-tiny.onnx";std::error_code ec;bool match=false;
    if(std::filesystem::is_regular_file(dest,ec)&&!ec&&std::filesystem::file_size(dest,ec)==size&&!ec){std::ifstream input(dest,std::ios::binary);std::array<char,65536> block{};size_t offset=0;match=bool(input);while(match&&offset<size){size_t n=std::min<size_t>(block.size(),size-offset);input.read(block.data(),n);match=input.gcount()==std::streamsize(n)&&!memcmp(data+offset,block.data(),n);offset+=n;}}
    if(match)return;auto temp=dest;temp+=L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    {std::ofstream out(temp,std::ios::binary|std::ios::trunc);out.write(data,size);out.flush();if(!out){out.close();std::filesystem::remove(temp,ec);throw std::runtime_error("Cannot write object model cache beside the program.");}}
    if(!MoveFileExW(temp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){std::filesystem::remove(temp,ec);throw std::runtime_error("Cannot install object model cache.");}
}
namespace {
struct ObjectRuntime {
    HMODULE dll=nullptr;const OrtApi* api=nullptr;OrtEnv* env=nullptr;OrtSessionOptions* opts=nullptr;OrtSession* session=nullptr;
    void check(OrtStatus* status){if(status){std::string m=api->GetErrorMessage(status);api->ReleaseStatus(status);throw std::runtime_error("Object recognition failed: "+m);}}
    ~ObjectRuntime(){if(api){if(session)api->ReleaseSession(session);if(opts)api->ReleaseSessionOptions(opts);if(env)api->ReleaseEnv(env);}if(dll)FreeLibrary(dll);}
    void open(const std::filesystem::path& folder){auto path=std::filesystem::absolute(folder);auto model=path/L"rtmdet-ins-tiny.onnx";std::error_code ec;if(std::filesystem::file_size(model,ec)!=24032356||ec)throw std::runtime_error("Offline object model missing or damaged.");
        dll=LoadLibraryExW((path/L"onnxruntime.dll").c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);if(!dll)throw std::runtime_error("Cannot load the offline object runtime.");using Entry=const OrtApiBase* (ORT_API_CALL*)();auto entry=reinterpret_cast<Entry>(GetProcAddress(dll,"OrtGetApiBase"));if(!entry)throw std::runtime_error("Unsupported offline object runtime.");api=entry()->GetApi(ORT_API_VERSION);if(!api)throw std::runtime_error("Unsupported offline object runtime.");
        check(api->CreateEnv(ORT_LOGGING_LEVEL_ERROR,"Compositor.Object",&env));check(api->DisableTelemetryEvents(env));check(api->CreateSessionOptions(&opts));check(api->SetIntraOpNumThreads(opts,4));check(api->SetInterOpNumThreads(opts,1));check(api->SetSessionGraphOptimizationLevel(opts,ORT_ENABLE_ALL));check(api->CreateSession(env,model.c_str(),opts,&session));
    }
};
struct ObjectRun {
    ObjectRuntime& rt;OrtMemoryInfo* memory=nullptr;OrtValue* input=nullptr;OrtRunOptions* options=nullptr;OrtValue* outputs[3]{};
    ~ObjectRun(){auto a=rt.api;for(auto p:outputs)if(p)a->ReleaseValue(p);if(input)a->ReleaseValue(input);if(memory)a->ReleaseMemoryInfo(memory);if(options)a->ReleaseRunOptions(options);}
};
std::vector<int64_t> shape(ObjectRuntime& rt,OrtValue* value,ONNXTensorElementDataType type){
    OrtTensorTypeAndShapeInfo* info=nullptr;rt.check(rt.api->GetTensorTypeAndShape(value,&info));
    try{size_t n=0;ONNXTensorElementDataType actual;rt.check(rt.api->GetTensorElementType(info,&actual));rt.check(rt.api->GetDimensionsCount(info,&n));if(n>4||actual!=type)throw std::runtime_error("Invalid object model output.");std::vector<int64_t> dimensions(n);rt.check(rt.api->GetDimensions(info,dimensions.data(),n));rt.api->ReleaseTensorTypeAndShapeInfo(info);return dimensions;}catch(...){rt.api->ReleaseTensorTypeAndShapeInfo(info);throw;}
}
}

std::shared_ptr<GrayImage> detectObject(const Image& image,double x,double y,const std::filesystem::path& folder,const std::atomic<bool>* cancel){
    checkSize(image.width,image.height);if(image.pixels.size()!=size_t(image.width)*image.height)throw std::runtime_error("Invalid selection source.");
    if(!std::isfinite(x)||!std::isfinite(y)||x<0||y<0||x>=image.width||y>=image.height||image.at(int(x),int(y)).a<128)return {};
    imageOperationCancelled(cancel);static std::mutex mutex;static std::unique_ptr<ObjectRuntime> cached;static std::filesystem::path cachedPath;
    std::unique_lock<std::mutex> lock(mutex,std::defer_lock);while(!lock.try_lock()){imageOperationCancelled(cancel);std::this_thread::sleep_for(std::chrono::milliseconds(5));}
    auto absolute=std::filesystem::absolute(folder);if(!cached||cachedPath!=absolute){auto next=std::make_unique<ObjectRuntime>();next->open(absolute);cached=std::move(next);cachedPath=absolute;}
    auto& rt=*cached;auto api=rt.api;ObjectRun run{rt};constexpr int side=640;constexpr size_t plane=size_t(side)*side;
    double scale=std::min(double(side)/image.width,double(side)/image.height);int w=std::clamp(int(std::round(image.width*scale)),1,side),h=std::clamp(int(std::round(image.height*scale)),1,side);
    const float mean[]={103.53f,116.28f,123.675f},stdev[]={57.375f,57.12f,58.395f};std::vector<float> input(3*plane);
    for(int c=0;c<3;++c)std::fill(input.begin()+c*plane,input.begin()+(c+1)*plane,(114.f-mean[c])/stdev[c]);
    for(int yy=0;yy<h;++yy){imageOperationCancelled(cancel);for(int xx=0;xx<w;++xx)for(int c=0;c<3;++c){
        double value=resizepixels::sampleChannel((xx+.5)*image.width/w,(yy+.5)*image.height/h,image.width,image.height,ResizeSampling::Smooth,[&](int px,int py){auto p=image.at(px,py);return double((&p.b)[c]+255-p.a);});
        input[size_t(c)*plane+size_t(yy)*side+xx]=(float(std::clamp(value,0.,255.))-mean[c])/stdev[c];
    }}
    rt.check(api->CreateCpuMemoryInfo(OrtArenaAllocator,OrtMemTypeDefault,&run.memory));int64_t dimensions[]={1,3,side,side};rt.check(api->CreateTensorWithDataAsOrtValue(run.memory,input.data(),input.size()*sizeof(float),dimensions,4,ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT,&run.input));rt.check(api->CreateRunOptions(&run.options));
    std::atomic<bool> finished{false};std::thread watcher([&]{while(!finished.load()){if(cancel&&cancel->load()){auto status=api->RunOptionsSetTerminate(run.options);if(status)api->ReleaseStatus(status);return;}std::this_thread::sleep_for(std::chrono::milliseconds(4));}});
    const char* inNames[]={"input"};const char* outNames[]={"dets","labels","masks"};const OrtValue* values[]={run.input};auto status=api->Run(rt.session,run.options,inNames,values,1,outNames,3,run.outputs);finished.store(true);watcher.join();rt.check(status);imageOperationCancelled(cancel);
    auto detShape=shape(rt,run.outputs[0],ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT);auto labelShape=shape(rt,run.outputs[1],ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64);auto maskShape=shape(rt,run.outputs[2],ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT);
    if(detShape.size()!=3||detShape[0]!=1||detShape[2]!=5||detShape[1]<0||detShape[1]>100||labelShape!=std::vector<int64_t>{1,detShape[1]}||maskShape!=std::vector<int64_t>{1,detShape[1],side,side})throw std::runtime_error("Invalid object model dimensions.");
    float *dets=nullptr,*masks=nullptr;rt.check(api->GetTensorMutableData(run.outputs[0],reinterpret_cast<void**>(&dets)));rt.check(api->GetTensorMutableData(run.outputs[2],reinterpret_cast<void**>(&masks)));
    int px=std::clamp(int(x*w/image.width),0,w-1),py=std::clamp(int(y*h/image.height),0,h-1),best=-1;float bestScore=.30f;
    for(int i=0;i<int(detShape[1]);++i){float score=dets[i*5+4],value=masks[size_t(i)*plane+size_t(py)*side+px];if(std::isfinite(score)&&std::isfinite(value)&&score>=bestScore&&value>.5f){best=i;bestScore=score;}}
    if(best<0)return {};const float* chosen=masks+size_t(best)*plane;std::vector<uint8_t> guide(plane);
    for(int yy=0;yy<h;++yy){imageOperationCancelled(cancel);for(int xx=0;xx<w;++xx){size_t i=size_t(yy)*side+xx;float b=input[i]*stdev[0]+mean[0],g=input[plane+i]*stdev[1]+mean[1],r=input[plane*2+i]*stdev[2]+mean[2];guide[i]=uint8_t(std::clamp(int(std::lround(.2126*r+.7152*g+.0722*b)),0,255));}}
    return objectEdgeUpsample(image,chosen,guide.data(),side,w,h,cancel);
}
}
