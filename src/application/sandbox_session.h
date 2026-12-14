#pragma once
#include "application/storage.h"
#include <algorithm>
#include "application/algorithm_lab.h"
#include "application/background_job.h"
#include "application/quality.h"
#include <atomic>
#include <memory>

namespace unweave {
// Owns one playable space. The laboratory binds to the same controller; algorithm traces remain observations.
// No rendering types are permitted in this class.
enum class SpaceStatus { Example, Generating, Verified, Failed, Cancelled };
class SandboxSession {
    SpaceStatus status_=SpaceStatus::Example;
    LevelRecord record_;
    GameController challenge_;
    AlgorithmLab lab_;
    BackgroundJob generation_, hint_;
    std::shared_ptr<std::atomic_bool> generation_cancel_;
    std::uint32_t requested_seed_=0;
    std::size_t epoch_=1, analysis_epoch_=0, analysis_revision_=0;
    bool analyzing_=false, lab_paused_=false, started_=false, user_paused_=false;
    std::string message_="示例空间 · 可调整参数并生成";
public:
    explicit SandboxSession(LevelRecord record):record_(std::move(record)),challenge_(record_.level),lab_(record_.level){challenge_.pause(true);}
    ~SandboxSession(){if(generation_cancel_)generation_cancel_->store(true);}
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
            lab_.bind(challenge_);analysis_epoch_=epoch_;analysis_revision_=challenge_.revision();
        }
        started_=true;lab_paused_=false;challenge_.pause(false);analyzing_=true;return true;
    }
    void enter_challenge(){lab_.pause();analyzing_=false;challenge_.pause(!started_||user_paused_);}
    void start(){started_=true;user_paused_=false;enter_challenge();}
    void toggle_pause(){
        bool& paused=analyzing_?lab_paused_:user_paused_;
        paused=!paused;
        resume();
    }
    void restart(){if(challenge_.busy()||generating()||hinting())return;challenge_.reset();started_=true;analyzing_=user_paused_=false;lab_.pause();}
    void suspend(){challenge_.pause(true);lab_.pause();}
    void resume(){challenge_.pause(!started_||(analyzing_?lab_paused_:user_paused_));}
    void replace(LevelRecord record){
        if(generation_cancel_)generation_cancel_->store(true);
        generation_.cancel();hint_.cancel();record_=std::move(record);challenge_=GameController(record_.level);lab_.unbind();
        challenge_.targets(record_.reverse_target,record_.mistake_target);challenge_.pause(true);
        ++epoch_;started_=analyzing_=user_paused_=false;analysis_epoch_=0;
    }
    void use_design(LevelRecord record){if(!replay_solution(GameState(record.level),record.reference))throw std::invalid_argument("Unverified editor design");replace(std::move(record));status_=SpaceStatus::Verified;message_="自定义空间 · 已验证可解";}
    void restore(const SavedSession& saved){replace(saved.record);challenge_=GameController::restore(saved.snapshot);started_=true;challenge_.pause(false);message_="已恢复上次自由空间";status_=SpaceStatus::Verified;}
    bool generate(const GenerationConfig& config,const CompositeConfig& special,std::uint32_t seed){
        if(generating()||hinting()||challenge_.busy()||lab_.busy())return false;
        suspend();const auto token=epoch_;
        auto cancel=std::make_shared<std::atomic_bool>(false);
        bool ok=generation_.start([config,special,seed,token,cancel]{JobResult r;r.revision=token;r.generation=generate_sandbox_space(config,seed,special,[cancel]{return cancel->load();});return r;});
        if(ok){generation_cancel_=cancel;requested_seed_=seed;status_=SpaceStatus::Generating;message_="正在为你挑选可解空间，原空间仍保留";}return ok;
    }
    void cancel_generation(){if(generation_cancel_)generation_cancel_->store(true);generation_.cancel();status_=SpaceStatus::Cancelled;message_="已取消生成，保留原空间";resume();}
    bool request_hint(){
        if(challenge_.paused()||analyzing_||generating()||hinting()||challenge_.busy()||challenge_.state().hint_remaining()==0)return false;
        auto state=challenge_.state();auto revision=challenge_.revision();
        return hint_.start([state,revision]{JobResult r;r.revision=revision;r.solve=Solver::solve(state);return r;});
    }
    void update(float dt,float speed=1){
        if(auto result=generation_.poll()){
            if(!result->error.empty()){status_=SpaceStatus::Failed;message_="暂时无法创建空间，请重试；原空间已保留";resume();}
            else if(result->revision==epoch_&&result->generation){auto& g=*result->generation;
                if(g.status==GenerationStatus::Success&&g.level){
                    LevelRecord r;r.seed=g.seed;r.generator_version=g.generator_version;r.config=g.config;r.composite=g.composite_config;r.level=*g.level;
                    r.level.rules.hint_budget=3;r.level.rules.undo_budget=5;r.reference=g.reference_actions;r.target_optimal=g.optimality_proven;
                    r.reverse_target=g.minimum_reversals.value_or(int(std::count_if(r.reference.begin(),r.reference.end(),[](auto a){return a.kind==ActionKind::Reverse;})));
                    bool selected_seed=r.seed!=requested_seed_;
                    replace(std::move(r));status_=SpaceStatus::Verified;message_=selected_seed?"空间已创建 · 已自动挑选可解方案，种子已更新":"空间已创建 · 已验证可解";
                }else{status_=SpaceStatus::Failed;
                    message_=g.status==GenerationStatus::InvalidConfig?"空间尺寸与箭头设置不兼容，请缩短箭头或减少特殊机制数量；原空间已保留":
                        g.status==GenerationStatus::AttemptLimit?"当前设置较难排布，请降低填充率或减少特殊机制数量后重试；原空间已保留":
                        "还没找到合适的空间，请换个种子，或试试交织模板；原空间已保留";
                    resume();}
            }
        }
        if(auto result=hint_.poll()){if(result->solve)challenge_.accept_hint(std::move(*result->solve),result->revision);else message_="提示计算失败";}
        if(analyzing_)lab_.update(dt,speed);
        else {
            challenge_.update(dt,speed);
            lab_.poll_analysis(); // Drain completed tasks even after leaving the laboratory.
        }
    }
};
}
