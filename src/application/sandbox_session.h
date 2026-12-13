#pragma once
#include "application/storage.h"
#include <algorithm>
#include "application/algorithm_lab.h"
#include "application/background_job.h"
#include "application/quality.h"

namespace unweave {
// Owns a real space and its challenge. Analysis is a disposable, versioned copy.
// No rendering types are permitted in this class.
enum class SpaceStatus { Example, Generating, Verified, Failed, Cancelled };
class SandboxSession {
    SpaceStatus status_=SpaceStatus::Example;
    LevelRecord record_;
    GameController challenge_;
    AlgorithmLab lab_;
    BackgroundJob generation_, hint_;
    std::size_t epoch_=1, analysis_epoch_=0, analysis_revision_=0;
    bool analyzing_=false, started_=false, user_paused_=false;
    std::string message_="示例空间 · 可调整参数并生成";
public:
    explicit SandboxSession(LevelRecord record):record_(std::move(record)),challenge_(record_.level),lab_(record_.level){challenge_.pause(true);}
    GameController& challenge(){return challenge_;}
    const GameController& challenge()const{return challenge_;}
    AlgorithmLab& lab(){return lab_;}
    const LevelRecord& record()const{return record_;}
    std::size_t epoch()const{return epoch_;}
    bool analyzing()const{return analyzing_;}
    bool started()const{return started_;}
    SpaceStatus status()const{return status_;}
    bool generating()const{return generation_.running();}
    bool hinting()const{return hint_.running();}
    const std::string& message()const{return message_;}
    bool analysis_current()const{return analysis_epoch_==epoch_&&analysis_revision_==challenge_.revision();}
    bool enter_analysis(){
        if(challenge_.busy()||hinting()||generating())return false;
        if(!analysis_current()){
            if(lab_.busy())return false;
            lab_.load(challenge_.state());analysis_epoch_=epoch_;analysis_revision_=challenge_.revision();
        }
        challenge_.pause(true);analyzing_=true;return true;
    }
    void enter_challenge(){lab_.pause();analyzing_=false;challenge_.pause(!started_||user_paused_);}
    void start(){started_=true;user_paused_=false;enter_challenge();}
    void toggle_pause(){user_paused_=!user_paused_;if(!analyzing_)challenge_.pause(!started_||user_paused_);}
    void restart(){if(challenge_.busy()||generating()||hinting())return;challenge_.reset();started_=true;analyzing_=user_paused_=false;lab_.pause();}
    void suspend(){challenge_.pause(true);lab_.pause();}
    void resume(){if(!analyzing_)challenge_.pause(!started_||user_paused_);}
    void replace(LevelRecord record){
        generation_.cancel();hint_.cancel();record_=std::move(record);challenge_=GameController(record_.level);
        challenge_.targets(record_.reverse_target,record_.mistake_target);challenge_.pause(true);
        ++epoch_;started_=analyzing_=user_paused_=false;analysis_epoch_=0;
    }
    void restore(const SavedSession& saved){replace(saved.record);challenge_=GameController::restore(saved.snapshot);started_=true;challenge_.pause(false);message_="已恢复上次自由空间";status_=SpaceStatus::Verified;}
    bool generate(const GenerationConfig& config,const CompositeConfig& special,std::uint32_t seed){
        if(generating()||hinting()||challenge_.busy()||lab_.busy())return false;
        suspend();const auto token=epoch_;
        bool ok=generation_.start([config,special,seed,token]{JobResult r;r.revision=token;r.generation=generate_quality(config,seed,special);return r;});
        if(ok){status_=SpaceStatus::Generating;message_="正在生成并验证，原空间仍保留";}return ok;
    }
    void cancel_generation(){generation_.cancel();status_=SpaceStatus::Cancelled;message_="已取消生成，保留原空间";resume();}
    bool request_hint(){
        if(challenge_.paused()||analyzing_||generating()||hinting()||challenge_.busy()||challenge_.state().hint_remaining()==0)return false;
        auto state=challenge_.state();auto revision=challenge_.revision();
        return hint_.start([state,revision]{JobResult r;r.revision=revision;r.solve=Solver::solve(state);return r;});
    }
    void update(float dt,float speed=1){
        if(auto result=generation_.poll()){
            if(!result->error.empty()){status_=SpaceStatus::Failed;message_="生成失败："+result->error;resume();}
            else if(result->revision==epoch_&&result->generation){auto& g=*result->generation;
                if(g.status==GenerationStatus::Success&&g.level){
                    LevelRecord r;r.seed=g.seed;r.generator_version=g.generator_version;r.config=g.config;r.composite=g.composite_config;r.level=*g.level;
                    r.level.rules.hint_budget=3;r.level.rules.undo_budget=5;r.reference=g.reference_actions;r.target_optimal=g.optimality_proven;
                    r.reverse_target=g.minimum_reversals.value_or(int(std::count_if(r.reference.begin(),r.reference.end(),[](auto a){return a.kind==ActionKind::Reverse;})));
                    replace(std::move(r));status_=SpaceStatus::Verified;message_="生成成功 · 真实引擎已验证可解";
                }else{status_=SpaceStatus::Failed;message_="未通过生成或质量验证，请调整参数或更换种子";resume();}
            }
        }
        if(auto result=hint_.poll()){if(result->solve)challenge_.accept_hint(std::move(*result->solve),result->revision);else message_="提示计算失败";}
        if(analyzing_)lab_.update(dt);else challenge_.update(dt,speed);
    }
};
}
