#pragma once
#include "io.h"
#include "project_digest.h"
#include <thread>
#include <functional>
#include <exception>
#include <objbase.h>
namespace comp {
// ProjectController.write: only the captured revision counts as saved. WIC
// factories are created inside this worker's own COM apartment.
class ProjectWrite {
    std::atomic<bool> done_{false};std::thread worker_;std::exception_ptr error_;
public:
    const std::filesystem::path destination;const uint64_t revision;
    ProjectDigest writtenDigest;
    ProjectWrite(Document snapshot,std::filesystem::path path,const std::function<void()>& beforeWrite={})
        :destination(std::move(path)),revision(snapshot.revision){
        validate(snapshot);
        worker_=std::thread([this,snapshot=std::move(snapshot),beforeWrite]{
            HRESULT apartment=CoInitializeEx(nullptr,COINIT_MULTITHREADED);
            try{
                if(FAILED(apartment))throw std::runtime_error("Could not initialize background project saving.");
                if(beforeWrite)beforeWrite();saveProject(snapshot,destination,&writtenDigest);
            }catch(...){error_=std::current_exception();}
            if(SUCCEEDED(apartment))CoUninitialize();done_.store(true,std::memory_order_release);
        });
    }
    ProjectWrite(const ProjectWrite&)=delete;ProjectWrite& operator=(const ProjectWrite&)=delete;
    ~ProjectWrite(){if(worker_.joinable())worker_.join();}
    bool done()const{return done_.load(std::memory_order_acquire);}
    void finish(){if(worker_.joinable())worker_.join();if(error_)std::rethrow_exception(error_);}
};
}
