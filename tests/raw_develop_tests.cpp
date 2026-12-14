#include "../src/raw_import.h"
#include <future>
#include <iostream>
#include <limits>
using namespace comp;
int main(int argc,char** argv){try{
    if(argc!=2)throw std::runtime_error("Expected fixture path");
    int checks=0;auto check=[&](bool value,const char* message){if(!value)throw std::runtime_error(message);++checks;};
    RawDecodeSession reference(std::filesystem::u8path(argv[1]));auto basis=reference.previewBasis();RawDraftRenderer draft;
    RawDevelopRequest input;input.raw.draft=true;
    for(double exposure:{-3.,0.,3.})for(double boost:{0.,.7,1.}){
        input.raw.exposure=exposure;input.boost=boost;
        if(basis.camera.whiteBalance.supported())input.raw.temperatureTint=RawTemperatureTint{7000,15};
        auto fast=draft.render(basis,input,nullptr);auto old=rawOutputBGRA(renderRawDraft(basis,input.raw,nullptr),0,nullptr,boost);
        int difference=0;for(size_t i=0;i<fast.image.pixels.size();++i){auto p=reinterpret_cast<const uint8_t*>(&fast.image.pixels[i]);for(int c=0;c<4;++c)difference=std::max(difference,std::abs(int(p[c])-int(old[i*4+c])));}
        check(difference<=2,"Fused draft changed color by more than quantization tolerance");
        check(fast.image.width==int(basis.camera.width)&&fast.image.height==int(basis.camera.height),"Draft resolution was reduced");
    }
    std::promise<void> exactStarted,releaseExact;auto gate=releaseExact.get_future().share();std::atomic<bool> block{false};
    RawDevelopWorker worker(std::filesystem::u8path(argv[1]),{[&]{if(block.exchange(false)){exactStarted.set_value();gate.wait_for(std::chrono::seconds(2));}}});
    auto wait=[&](uint64_t generation){auto until=RawDevelopWorker::Clock::now()+std::chrono::seconds(15);while(RawDevelopWorker::Clock::now()<until){if(auto out=worker.poll()){if(out->generation==generation)return std::move(*out);}std::this_thread::yield();}throw std::runtime_error("Worker timeout");};
    input={};input.raw.draft=true;auto first=wait(worker.request(input));check(first.output&&first.output->draft,"Initial draft failed");
    std::vector<double> ages,gaps;uint64_t last=first.generation;int inputs=0,frames=0;
    auto start=RawDevelopWorker::Clock::now(),next=start,previous=start;
    while(RawDevelopWorker::Clock::now()-start<std::chrono::seconds(2)){
        auto now=RawDevelopWorker::Clock::now();
        if(now>=next){input.raw.exposure=-1+(inputs%30)*.07;input.boost=.7;if(basis.camera.whiteBalance.supported())input.raw.temperatureTint=RawTemperatureTint{7000,15};worker.request(input);++inputs;next=now+std::chrono::milliseconds(1);}
        if(auto out=worker.poll()){check(out->output&&out->output->draft&&out->generation>last,"Draft revisions went backwards or failed");last=out->generation;++frames;now=RawDevelopWorker::Clock::now();ages.push_back(std::chrono::duration<double,std::milli>(now-out->requestedAt).count());gaps.push_back(std::chrono::duration<double,std::milli>(now-previous).count());previous=now;}
        std::this_thread::yield();
    }
    check(inputs>=100&&frames>=20,"High-frequency dragging starved preview publication");
    check(*std::max_element(gaps.begin(),gaps.end())<250,"Preview had a long held-drag freeze");
    std::sort(ages.begin(),ages.end());std::cout<<"CONTINUOUS inputs="<<inputs<<" frames="<<frames<<" input_age_median_ms="<<ages[ages.size()/2]<<" p95_ms="<<ages[size_t((ages.size()-1)*.95)]<<" max_gap_ms="<<*std::max_element(gaps.begin(),gaps.end())<<"\n";
    block=true;input.raw.draft=false;worker.request(input);exactStarted.get_future().wait();input.raw.draft=true;auto concurrent=worker.request(input);
    auto resumed=wait(concurrent);releaseExact.set_value();check(resumed.output&&std::chrono::duration<double,std::milli>(RawDevelopWorker::Clock::now()-resumed.requestedAt).count()<500,"Slow exact processing blocked resumed dragging");
    input.boost=std::numeric_limits<double>::quiet_NaN();check(bool(wait(worker.request(input)).error),"Invalid parameters were accepted");
    input={};input.raw.draft=true;check(bool(wait(worker.request(input)).output),"Invalid parameter retry failed");
    input.raw.draft=false;input.raw.limit=0;auto full=wait(worker.request(input));auto expected=rawOutputBGRA(reference.render(),0,nullptr,1);
    check(full.output&&!full.output->draft&&full.output->image.pixels.size()*4==expected.size()&&std::memcmp(full.output->image.pixels.data(),expected.data(),expected.size())==0,"Full-size reset is not byte-exact");
    worker.stop();check(worker.request(input)==0&&!worker.poll(),"Stopped worker retained work");
    std::cout<<"TOTAL "<<checks<<" RAW develop checks passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 1;}}
