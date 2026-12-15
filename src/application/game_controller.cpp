#include "application/game_controller.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include <stdexcept>

namespace unweave {
LevelDefinition prototype_level() {
    LevelDefinition l; l.dimensions={5,4,4};
    auto add=[&](int id,std::vector<Point3D> path,int group=0) {
        ArrowDefinition a; a.id=id; a.path=std::move(path);
        if(group) a.symbiosis_group=group;
        l.arrows.push_back(std::move(a));
    };
    add(1,{{1,1,1},{0,1,1},{0,0,1},{0,0,0}});
    add(2,{{3,2,1},{3,1,1}});
    add(3,{{2,1,3},{1,1,3},{1,0,3}},1);
    add(4,{{2,3,3},{1,3,3}},1);
    return l;
}
void AnimationManager::start(SimulationResult result,int selected) {
    result_=std::move(result); selected_=selected; elapsed_=0;
    duration_=result_.success?std::max(0.16f,static_cast<float>(result_.steps)*0.16f):0.45f;
    busy_=true;
}
void AnimationManager::update(float seconds) {
    if(!busy_)return;
    elapsed_+=std::max(0.0f,seconds); if(elapsed_>=duration_)busy_=false;
}
float AnimationManager::step_position() const { return std::min(elapsed_/0.16f,static_cast<float>(result_.steps)); }
float AnimationManager::rebound() const { return result_.success?0.0f:0.16f*std::sin(3.14159265f*std::clamp(elapsed_/duration_,0.0f,1.0f)); }
GameController::GameController(LevelDefinition level):level_(std::move(level)),state_(level_){}
GameController GameController::inspection(const GameState& state){GameController game(state.level());game.state_=state;return game;}
bool GameController::request_extract(int id) {
    if(busy() || paused_ || complete())return false;
    auto result=MovementEngine::simulate(state_,id);
    if(result.failure==SimulationFailure::UnknownArrow || result.failure==SimulationFailure::AlreadyRemoved)return false;
    if(result.success) message_="正在抽离…";
    else {
        ++mistakes_;
        switch(result.failure) {
        case SimulationFailure::ExternalCollision: message_="被箭头阻挡："+std::to_string(*result.blocking_arrow);break;
        case SimulationFailure::SelfCollision: message_="路径与自身相撞";break;
        case SimulationFailure::Locked:message_="尚未解锁：请先消除钥匙";break;
        case SimulationFailure::ClosedBoundary:message_="该方向没有开放出口";break;
        default:message_="共生同步运动冲突";break;
        }
    }
    animation_.start(std::move(result),id);pending_=true;return true;
}
void GameController::update(float seconds,float animation_speed) {
    if(paused_)return;
    if(!complete())elapsed_+=std::max(0.0f,seconds);
    animation_.update(seconds*animation_speed);
    if(!pending_ || busy())return;
    pending_=false;
    if(animation_.result().success) {
        history_.push_back(state_);
        const auto committed=MovementEngine::extract(state_,animation_.selected());
        if(committed.success){actions_.push_back({ActionKind::Extract,animation_.selected()});++revision_;}
        else history_.pop_back();
        message_=committed.success?(complete()?"结构已解构，可重新挑战":"箭头已抽离"):
                                  "状态已改变，本次抽离取消";
    }
}
void GameController::reset() {
    if(busy())return;
    state_=GameState(level_);animation_=AnimationManager{};pending_=false;message_="选择箭头以尝试抽离";
    history_.clear();actions_.clear();mistakes_=hints_used_=undos_used_=0;elapsed_=0;paused_=false;++revision_;
}
bool GameController::complete() const {
    return std::all_of(state_.arrows().begin(),state_.arrows().end(),[](const auto& a){return a.removed;});
}
bool GameController::reverse(int id) {
    if(busy() || paused_ || complete())return false;
    auto next=state_;
    try { next.reverse_arrow(id); } catch(const std::exception& e){message_="无法反向：请检查箭头资格或剩余资源";return false;}
    history_.push_back(state_);state_=std::move(next);actions_.push_back({ActionKind::Reverse,id});
    animation_=AnimationManager{};++revision_;message_="方向已反转";return true;
}
bool GameController::undo() {
    if(busy() || paused_ || history_.empty() || state_.undo_remaining()==0)return false;
    state_=history_.back();history_.pop_back();actions_.pop_back();++undos_used_;
    state_.hint_remaining_=level_.rules.hint_budget-hints_used_;
    state_.undo_remaining_=level_.rules.undo_budget-undos_used_;
    state_.reverse_history_.clear();animation_=AnimationManager{};
    ++revision_;message_="已撤销上一次成功操作";return true;
}
HintResult GameController::accept_hint(SolveResult result,std::size_t revision) {
    HintResult hint;hint.solve=std::move(result);
    if(revision!=revision_ || busy() || paused_ || state_.hint_remaining()==0)return hint;
    hint_arrow_=0;
    hint.status=hint.solve.status==SolveStatus::TIMEOUT?HintStatus::Timeout:
        hint.solve.status==SolveStatus::UNSOLVABLE?HintStatus::Unsolvable:HintStatus::Complete;
    if(hint.solve.status==SolveStatus::SOLVED && !hint.solve.actions.empty()) {
        auto probe=state_;
        if(!apply_action(probe,hint.solve.actions.front()))return hint;
        hint.action=hint.solve.actions.front();hint.status=HintStatus::Available;hint.consumed=true;
        ++hints_used_;--state_.hint_remaining_;++revision_;
        hint_arrow_=hint.action->arrow_id;hint_revision_=revision_;
        message_=(hint.action->kind==ActionKind::Reverse?"提示：反向箭头 ":"提示：抽离箭头或共生组 ")+std::to_string(hint.action->arrow_id);
    }else message_=hint.status==HintStatus::Timeout?"求解达到限制，尚无法确定可解性":"剩余反向预算内无解";
    return hint;
}
HintResult GameController::request_hint(const SearchLimits& limits) {
    return accept_hint(Solver::solve(state_,limits),revision_);
}
int GameController::stars() const {
    if(!complete())return 0;
    return 1+(reverse_used()<=reverse_target_ && mistakes_<=mistake_target_?1:0)+(hints_used_==0 && undos_used_==0?1:0);
}
ControllerSnapshot GameController::snapshot() const {
    return {level_,actions_,state_.arrows(),mistakes_,hints_used_,undos_used_,elapsed_,reverse_target_,mistake_target_,paused_};
}
GameController GameController::restore(const ControllerSnapshot& s) {
    if(s.mistakes<0 || s.hints_used<0 || s.hints_used>s.level.rules.hint_budget ||
       s.undos_used<0 || s.undos_used>s.level.rules.undo_budget || !std::isfinite(s.elapsed) || s.elapsed<0 ||
       s.reverse_target<0 || s.mistake_target<0)throw std::invalid_argument("Invalid session counters");
    GameController game(s.level);
    for(auto action:s.actions) {
        game.history_.push_back(game.state_);
        if(!apply_action(game.state_,action))throw std::invalid_argument("Illegal session action history");
        game.actions_.push_back(action);
    }
    if(s.expected_states.size()!=game.state_.arrows().size())throw std::invalid_argument("Session state count mismatch");
    for(std::size_t i=0;i<s.expected_states.size();++i)
        if(s.expected_states[i].removed!=game.state_.arrows()[i].removed || s.expected_states[i].reversed!=game.state_.arrows()[i].reversed)
            throw std::invalid_argument("Session state/history mismatch");
    game.mistakes_=s.mistakes;game.hints_used_=s.hints_used;game.undos_used_=s.undos_used;game.elapsed_=s.elapsed;
    game.reverse_target_=s.reverse_target;game.mistake_target_=s.mistake_target;game.paused_=s.paused;
    game.state_.hint_remaining_=s.level.rules.hint_budget-s.hints_used;
    game.state_.undo_remaining_=s.level.rules.undo_budget-s.undos_used;
    game.message_="已恢复当前关卡";return game;
}
}
