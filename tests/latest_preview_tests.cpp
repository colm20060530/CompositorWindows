#include "../src/latest_preview.h"
#include <chrono>
#include <future>
#include <iostream>
#include <stdexcept>
#include <vector>
int main(){try{
    std::promise<void> entered,release;auto gate=release.get_future().share();
    std::vector<int> calls;
    comp::LatestPreview<int,int> worker([&](const int& value,const std::atomic<bool>*){
        calls.push_back(value);if(value==1){entered.set_value();gate.wait();}
        if(value<0)throw std::runtime_error("test error");return value*10;
    });
    auto wait=[&](){auto until=std::chrono::steady_clock::now()+std::chrono::seconds(3);
        while(std::chrono::steady_clock::now()<until){if(auto value=worker.poll())return *value;std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        throw std::runtime_error("preview timeout");};
    worker.request(1);entered.get_future().wait();
    for(int i=2;i<=100;++i)worker.request(i);
    if(worker.poll())throw std::runtime_error("stale result published");
    release.set_value();auto latest=wait();
    if(latest.generation!=100||!latest.output||*latest.output!=1000||latest.error)throw std::runtime_error("wrong latest result");
    worker.request(-1);auto failed=wait();if(!failed.error||failed.output)throw std::runtime_error("lost error");
    worker.request(7);auto retry=wait();if(!retry.output||*retry.output!=70)throw std::runtime_error("retry failed");
    worker.stop();if(worker.request(8)!=0||worker.poll())throw std::runtime_error("stopped worker accepted work");
    if(calls!=std::vector<int>({1,100,-1,7}))throw std::runtime_error("old requests were queued");
    std::promise<void> busy;
    {comp::LatestPreview<int,int> cancel([&](const int&,const std::atomic<bool>* flag){busy.set_value();while(!flag->load())std::this_thread::yield();return 1;});
        cancel.request(1);busy.get_future().wait();cancel.stop();if(cancel.poll())throw std::runtime_error("canceled result published");}
    std::cout<<"PASS latest-only coalescing, generation, errors, retry, stop, active cancellation\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
