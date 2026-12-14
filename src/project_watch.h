#pragma once
#include "project_digest.h"
#include <thread>
#include <atomic>
#include <exception>
#include <objbase.h>
namespace comp {
// Kernel notifications on the package's parent survive atomic directory swaps.
// The UI samples only this signaled handle; it never polls file contents.
class ProjectWatch {
    HANDLE change_=INVALID_HANDLE_VALUE;
public:
    const std::filesystem::path project;
    explicit ProjectWatch(std::filesystem::path p):project(std::move(p)){arm();}
    ~ProjectWatch(){if(change_!=INVALID_HANDLE_VALUE)FindCloseChangeNotification(change_);}
    ProjectWatch(const ProjectWatch&)=delete;ProjectWatch& operator=(const ProjectWatch&)=delete;
    bool available()const{return change_!=INVALID_HANDLE_VALUE;}
    bool arm(){
        if(change_!=INVALID_HANDLE_VALUE)FindCloseChangeNotification(change_);
        change_=FindFirstChangeNotificationW(projectDiskPath(project).parent_path().c_str(),TRUE,FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_SIZE|FILE_NOTIFY_CHANGE_LAST_WRITE|FILE_NOTIFY_CHANGE_ATTRIBUTES);
        return available();
    }
    bool takeEvent(){
        if(!available()||WaitForSingleObject(change_,0)!=WAIT_OBJECT_0)return false;
        if(!FindNextChangeNotification(change_)){FindCloseChangeNotification(change_);change_=INVALID_HANDLE_VALUE;}
        return true;
    }
};
struct ProjectDiskResult {ProjectDigest digest;std::optional<Document> document;};
inline ProjectDiskResult readProjectDisk(const std::filesystem::path& path,const std::optional<ProjectDigest>& known={},const std::atomic<bool>* canceled=nullptr){
    auto cancel=[&]{if(canceled&&canceled->load())throw std::runtime_error("Operation canceled.");};cancel();
    auto before=projectDigest(path);if(known&&before==*known)return {before,{}};
    cancel();auto document=loadProject(path);cancel();auto after=projectDigest(path);
    if(before!=after)throw std::runtime_error("Project changed while it was being loaded. Try again.");
    return {after,std::move(document)};
}
class ProjectDiskRead {
    std::atomic<bool> done_{false};std::thread thread_;std::exception_ptr error_;std::optional<ProjectDiskResult> result_;
public:
    std::atomic<bool> canceled{false};const std::filesystem::path path;const uint64_t epoch,event;
    ProjectDiskRead(std::filesystem::path p,std::optional<ProjectDigest> known,uint64_t generation,uint64_t notification):path(std::move(p)),epoch(generation),event(notification){
        thread_=std::thread([this,known]{auto apartment=CoInitializeEx(nullptr,COINIT_MULTITHREADED);try{if(FAILED(apartment))throw std::runtime_error("Could not initialize project reload.");result_=readProjectDisk(path,known,&canceled);}catch(...){error_=std::current_exception();}if(SUCCEEDED(apartment))CoUninitialize();done_.store(true,std::memory_order_release);});
    }
    ~ProjectDiskRead(){canceled.store(true);if(thread_.joinable())thread_.join();}
    bool done()const{return done_.load(std::memory_order_acquire);}
    ProjectDiskResult finish(){if(thread_.joinable())thread_.join();if(error_)std::rethrow_exception(error_);return std::move(*result_);}
};
}
