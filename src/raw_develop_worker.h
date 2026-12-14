#pragma once
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>
#include <variant>

namespace comp {
// Full development keeps the original quantization path. Interactive drafts
// fuse camera conversion and display encoding, at the same 800px resolution.
class RawDraftRenderer {
    std::array<uint8_t,65536> tone{};
    double previousBoost=-1;
public:
    RawDevelopFrame render(const RawPreviewBasis& basis,const RawDevelopRequest& input,const std::atomic<bool>* cancel){
        const auto& p=input.raw;
        if(!std::isfinite(input.boost)||input.boost<0||input.boost>1)throw std::invalid_argument("Invalid RAW boost.");
        if(!std::isfinite(p.exposure)||p.exposure < -3||p.exposure > 3)throw std::invalid_argument("Invalid RAW exposure.");
        if(p.cameraGains&&p.temperatureTint)throw std::invalid_argument("Conflicting RAW white balance modes.");
        auto gains=p.temperatureTint?basis.camera.whiteBalance.gains(*p.temperatureTint):p.cameraGains.value_or(basis.asShotGains);
        double minimum=64;
        for(float gain:gains){if(!std::isfinite(gain)||gain<=0||gain>64)throw std::invalid_argument("Invalid camera white balance multiplier.");minimum=std::min(minimum,double(gain));}
        if(previousBoost!=input.boost){
            for(size_t i=0;i<tone.size();++i){double linear=double(i)/65535.;linear+=(linear/(.65+.35*linear)-linear)*input.boost;
                double encoded=linear<=.0031308?12.92*linear:1.055*std::pow(linear,1./2.4)-.055;
                tone[i]=uint8_t(std::clamp(int(encoded*255.+.5),0,255));}
            previousBoost=input.boost;
        }
        RawDevelopFrame result;result.draft=true;result.whiteBalance=basis.camera.whiteBalance;
        auto& out=result.image;out.width=int(basis.camera.width);out.height=int(basis.camera.height);out.pixels.resize(size_t(out.width)*out.height);
        const double exposure=8*std::exp2(p.exposure)/minimum;
        const auto& m=basis.toRGB;
        for(int y=0;y<out.height;++y){
            if(cancel&&cancel->load(std::memory_order_relaxed))throw std::runtime_error("RAW decoding canceled.");
            for(int x=0;x<out.width;++x){size_t i=size_t(y)*out.width+x;auto src=&basis.camera.rgb[i*3];
                double r=std::min(65535.,src[0]*exposure*gains[0]),g=std::min(65535.,src[1]*exposure*gains[1]),b=std::min(65535.,src[2]*exposure*gains[2]);
                auto channel=[&](size_t c){double v=m[c][0]*r+m[c][1]*g+m[c][2]*b;return tone[size_t(std::clamp(v+.5,0.,65535.))];};
                auto& pixel=out.pixels[i];pixel.r=channel(0);pixel.g=channel(1);pixel.b=channel(2);pixel.a=255;
            }
        }
        return result;
    }
};

// One unpacked session owned by the exact lane; the interactive lane only reads
// its immutable camera basis. A slow refinement cannot hold up a new drag.
// Publish completed drafts monotonically even while newer input is pending:
// exact-generation-only publication starves forever at mouse input rates.
using RawDevelopSource=std::variant<std::filesystem::path,std::shared_ptr<const std::vector<uint8_t>>>;
class RawDevelopWorker {
public:
    using Clock=std::chrono::steady_clock;
    struct Result {uint64_t generation=0;Clock::time_point requestedAt;std::optional<RawDevelopFrame> output;std::exception_ptr error;};
    struct Hooks {std::function<void()> beforeExact;}; // deterministic scheduling regression gate
    explicit RawDevelopWorker(RawDevelopSource source,Hooks hooks={}):source_(std::move(source)),hooks_(std::move(hooks)){
        exact_=std::thread([this]{exactLoop();});
        try{draft_=std::thread([this]{draftLoop();});}catch(...){stop();throw;}
    }
    ~RawDevelopWorker(){stop();}
    RawDevelopWorker(const RawDevelopWorker&)=delete;
    RawDevelopWorker& operator=(const RawDevelopWorker&)=delete;
    void setReady(std::function<void()> ready){std::lock_guard<std::mutex> lock(mutex_);ready_=std::move(ready);}
    uint64_t request(RawDevelopRequest value){
        std::lock_guard<std::mutex> lock(mutex_);if(cancel_.load())return 0;
        latestDraft_=value.raw.draft&&value.raw.limit!=0;
        Ticket ticket{++generation_,Clock::now(),std::move(value)};
        if(latestDraft_){pendingDraft_=std::move(ticket);pendingExact_.reset();if(published_&&(!published_->output||!published_->output->draft))published_.reset();}
        else{pendingExact_=std::move(ticket);pendingDraft_.reset();published_.reset();}
        readyCondition_.notify_all();return generation_;
    }
    std::optional<Result> poll(){std::lock_guard<std::mutex> lock(mutex_);auto result=std::move(published_);published_.reset();return result;}
    void stop(){
        {std::lock_guard<std::mutex> lock(mutex_);cancel_.store(true);pendingDraft_.reset();pendingExact_.reset();published_.reset();}
        readyCondition_.notify_all();if(exact_.joinable())exact_.join();if(draft_.joinable())draft_.join();
    }
private:
    struct Ticket {uint64_t generation;Clock::time_point requestedAt;RawDevelopRequest input;};
    RawDevelopSource source_;Hooks hooks_;std::mutex mutex_;std::condition_variable readyCondition_;
    std::atomic<bool> cancel_{false};std::thread exact_,draft_;
    std::optional<Ticket> pendingDraft_,pendingExact_;std::optional<Result> published_;
    std::shared_ptr<const RawPreviewBasis> basis_;std::function<void()> ready_;
    uint64_t generation_=0,publishedGeneration_=0;bool latestDraft_=false;
    void publish(Result result,bool draft){
        std::function<void()> notify;
        {std::lock_guard<std::mutex> lock(mutex_);
            if(cancel_.load()||result.generation<=publishedGeneration_)return;
            if(result.generation!=generation_&&(!draft||!latestDraft_||result.error))return;
            publishedGeneration_=result.generation;published_=std::move(result);notify=ready_;}
        if(notify)notify();
    }
    void draftLoop(){
        RawDraftRenderer renderer;
        for(;;){std::optional<Ticket> ticket;std::shared_ptr<const RawPreviewBasis> basis;
            {std::unique_lock<std::mutex> lock(mutex_);readyCondition_.wait(lock,[&]{return cancel_.load()||(basis_&&pendingDraft_);});
                if(cancel_.load())return;ticket=std::move(pendingDraft_);pendingDraft_.reset();basis=basis_;}
            Result result{ticket->generation,ticket->requestedAt};
            try{result.output=renderer.render(*basis,ticket->input,&cancel_);}catch(...){result.error=std::current_exception();}
            publish(std::move(result),true);
        }
    }
    void exactLoop(){
        std::unique_ptr<RawDecodeSession> session;
        for(;;){std::optional<Ticket> ticket;bool initialize=false;
            {std::unique_lock<std::mutex> lock(mutex_);readyCondition_.wait(lock,[&]{return cancel_.load()||pendingExact_||(!basis_&&pendingDraft_);});
                if(cancel_.load())return;
                initialize=!basis_&&bool(pendingDraft_);
                if(initialize)ticket=*pendingDraft_;else{ticket=std::move(pendingExact_);pendingExact_.reset();}}
            Result result{ticket->generation,ticket->requestedAt};
            try{
                if(!session)session=std::visit([this](const auto& input){
                    return std::make_unique<RawDecodeSession>(input,&cancel_);
                },source_);
                if(initialize){auto basis=std::make_shared<RawPreviewBasis>(session->previewBasis(&cancel_,800));
                    {std::lock_guard<std::mutex> lock(mutex_);basis_=std::move(basis);}readyCondition_.notify_all();continue;}
                if(hooks_.beforeExact)hooks_.beforeExact();
                const auto& input=ticket->input;const auto& p=input.raw;
                if(p.cameraGains&&p.temperatureTint)throw std::invalid_argument("Conflicting RAW white balance modes.");
                auto linear=p.temperatureTint?session->renderTemperatureTint(*p.temperatureTint,&cancel_,p.limit,p.exposure):session->render(p.cameraGains?&*p.cameraGains:nullptr,&cancel_,p.limit,p.exposure);
                auto bytes=rawOutputBGRA(linear,0,&cancel_,input.boost);RawDevelopFrame frame;
                frame.image.width=int(linear.width);frame.image.height=int(linear.height);frame.image.pixels.resize(size_t(linear.width)*linear.height);
                std::memcpy(frame.image.pixels.data(),bytes.data(),bytes.size());frame.whiteBalance=std::move(linear.whiteBalance);result.output=std::move(frame);
            }catch(...){session.reset();result.error=std::current_exception();
                if(initialize){std::lock_guard<std::mutex> lock(mutex_);if(pendingDraft_){result.generation=pendingDraft_->generation;result.requestedAt=pendingDraft_->requestedAt;pendingDraft_.reset();}}}
            publish(std::move(result),false);
        }
    }
};
inline std::unique_ptr<RawDevelopWorker> makeRawDevelopWorker(RawDevelopSource source){return std::make_unique<RawDevelopWorker>(std::move(source));}
}
