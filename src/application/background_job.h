#pragma once
#include "algorithms/generator.h"
#include <future>
#include <functional>
namespace unweave {
struct JobResult {
    std::optional<GenerationResult> generation;
    std::optional<SolveResult> solve;
    std::size_t revision=0;
    std::string error;
};
class BackgroundJob {
public:
    bool start(std::function<JobResult()> work){
        if(future_.valid())return false;
        cancelled_=false;
        future_=std::async(std::launch::async,[work=std::move(work)]{try{return work();}catch(const std::exception& e){JobResult r;r.error=e.what();return r;}});
        return true;
    }
    void cancel(){cancelled_=true;}
    bool running()const{return future_.valid();}
    std::optional<JobResult> poll(){
        if(!future_.valid()||future_.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return {};
        auto result=future_.get();if(cancelled_)return {};return result;
    }
private:std::future<JobResult> future_;bool cancelled_=false;
};
}
