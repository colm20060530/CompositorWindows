#pragma once
#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <mutex>
#include <thread>
namespace comp {
// Reuse workers across the many short Camera Raw stages. Each call joins every
// band before propagating cancellation/errors, so captured images remain alive.
class CameraRawRowPool {
    std::mutex mutex;std::condition_variable changed;std::deque<std::function<void()>> queue;std::vector<std::thread> threads;bool stopping=false;
public:
    explicit CameraRawRowPool(int reserved=3){int count=std::min(7,std::max(0,int(std::thread::hardware_concurrency())-reserved));try{for(int i=0;i<count;++i)threads.emplace_back([this]{for(;;){std::function<void()> task;{std::unique_lock<std::mutex> lock(mutex);changed.wait(lock,[this]{return stopping||!queue.empty();});if(stopping&&queue.empty())return;task=std::move(queue.front());queue.pop_front();}task();}});}catch(...){finish();throw;}}
    void finish(){{std::lock_guard<std::mutex> lock(mutex);stopping=true;}changed.notify_all();for(auto& t:threads)if(t.joinable())t.join();}
    ~CameraRawRowPool(){finish();}
    CameraRawRowPool(const CameraRawRowPool&)=delete;CameraRawRowPool& operator=(const CameraRawRowPool&)=delete;
    int capacity()const{return int(threads.size())+1;}
    std::future<void> submit(std::function<void()> f){auto task=std::make_shared<std::packaged_task<void()>>(std::move(f));auto future=task->get_future();{std::lock_guard<std::mutex> lock(mutex);queue.emplace_back([task]{(*task)();});}changed.notify_one();return future;}
};
inline CameraRawRowPool& cameraRawRowPool(){static CameraRawRowPool pool;return pool;}
template<class F>inline void cameraRawRows(int w,int h,int workers,F&& rows){
    auto& pool=cameraRawRowPool();
    int count=std::min(workers>0?std::min(workers,pool.capacity()):pool.capacity(),std::max(1,h/32));if(int64_t(w)*h<32768)count=1;
    // Allocate before submitting: a failed vector growth must not orphan a queued band.
    std::vector<std::future<void>> bands;bands.reserve(size_t(count-1));std::exception_ptr error;
    try{for(int i=1;i<count;++i)bands.emplace_back(pool.submit([&,i]{rows(h*i/count,h*(i+1)/count);}));rows(0,h/count);}catch(...){error=std::current_exception();}
    for(auto& band:bands)try{band.get();}catch(...){if(!error)error=std::current_exception();}if(error)std::rethrow_exception(error);
}
}
