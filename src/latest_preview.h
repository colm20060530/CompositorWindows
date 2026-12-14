#pragma once
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <exception>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>
#include <utility>

namespace comp {
// One worker, one pending request, one published result. Replacing a request
// never queues old slider positions. Caller owns all window access.
template<class Input,class Output> class LatestPreview {
public:
    struct Result {uint64_t generation=0;std::optional<Output> output;std::exception_ptr error;};
    using Render=std::function<Output(const Input&,const std::atomic<bool>*)>;
    explicit LatestPreview(Render render):render_(std::move(render)),worker_([this]{run();}){}
    ~LatestPreview(){stop();}
    LatestPreview(const LatestPreview&)=delete;
    LatestPreview& operator=(const LatestPreview&)=delete;
    uint64_t request(Input value){
        std::lock_guard<std::mutex> lock(mutex_);
        if(stopping_)return 0;
        pending_=std::move(value);published_.reset();++generation_;
        ready_.notify_one();return generation_;
    }
    std::optional<Result> poll(){
        std::lock_guard<std::mutex> lock(mutex_);
        auto result=std::move(published_);published_.reset();return result;
    }
    void stop(){
        {std::lock_guard<std::mutex> lock(mutex_);stopping_=true;cancel_.store(true);pending_.reset();published_.reset();}
        ready_.notify_one();if(worker_.joinable())worker_.join();
    }
private:
    void run(){
        for(;;){
            std::optional<Input> input;uint64_t generation;
            {std::unique_lock<std::mutex> lock(mutex_);ready_.wait(lock,[&]{return stopping_||pending_.has_value();});
                if(stopping_)return;input=std::move(pending_);pending_.reset();generation=generation_;}
            Result result;result.generation=generation;
            try{result.output=render_(*input,&cancel_);}catch(...){result.error=std::current_exception();}
            {std::lock_guard<std::mutex> lock(mutex_);if(stopping_)return;
                if(generation==generation_)published_=std::move(result);}
        }
    }
    Render render_;
    std::mutex mutex_;std::condition_variable ready_;
    std::optional<Input> pending_;std::optional<Result> published_;
    uint64_t generation_=0;bool stopping_=false;std::atomic<bool> cancel_{false};
    std::thread worker_;
};
}
