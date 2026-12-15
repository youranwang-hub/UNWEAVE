#pragma once
#include "engine/movement.h"
#include "algorithms/solver.h"
#include <string>

namespace unweave {
struct ControllerSnapshot {
    LevelDefinition level;
    std::vector<SolverAction> actions;
    std::vector<ArrowState> expected_states;
    int mistakes=0, hints_used=0, undos_used=0;
    double elapsed=0;
    int reverse_target=0, mistake_target=0;
    bool paused=false;
};
LevelDefinition prototype_level();
class AnimationManager {
public:
    void start(SimulationResult result, int selected);
    void update(float seconds);
    bool busy() const { return busy_; }
    float duration() const { return duration_; }
    float step_position() const;
    float rebound() const;
    const SimulationResult& result() const { return result_; }
    int selected() const { return selected_; }
private:
    SimulationResult result_;
    float elapsed_ = 0, duration_ = 0;
    int selected_ = 0;
    bool busy_ = false;
};
class GameController {
public:
    explicit GameController(LevelDefinition level = prototype_level());
    static GameController inspection(const GameState& state);
    bool request_extract(int id);
    void update(float seconds, float animation_speed=1);
    void reset();
    bool reverse(int id);
    bool undo();
    bool can_undo() const { return !busy() && !paused_ && !history_.empty() && state_.undo_remaining()>0; }
    bool can_reverse(int id) const {
        if (busy() || paused_ || !state_.reverse_remaining()) return false;
        for (const auto& a:state_.level().arrows)
            if (a.id==id) return a.reversible && !state_.arrow(id).removed;
        return false;
    }
    const std::vector<SolverAction>& actions() const { return actions_; }
    int hint_arrow() const { return !busy() && revision_==hint_revision_ ? hint_arrow_ : 0; }
    HintResult request_hint(const SearchLimits& limits = {});
    HintResult accept_hint(SolveResult result, std::size_t revision);
    void pause(bool paused) { paused_=paused; }
    bool paused() const { return paused_; }
    std::size_t revision() const { return revision_; }
    int mistakes() const { return mistakes_; }
    int hints_used() const { return hints_used_; }
    int undos_used() const { return undos_used_; }
    double elapsed() const { return elapsed_; }
    int reverse_used() const { return level_.rules.reverse_budget-state_.reverse_remaining(); }
    int stars() const;
    void targets(int reverse, int mistakes) { reverse_target_=reverse;mistake_target_=mistakes; }
    ControllerSnapshot snapshot() const;
    static GameController restore(const ControllerSnapshot& snapshot);
    const GameState& state() const { return state_; }
    const AnimationManager& animation() const { return animation_; }
    bool busy() const { return animation_.busy(); }
    bool complete() const;
    const std::string& message() const { return message_; }
private:
    LevelDefinition level_;
    GameState state_;
    AnimationManager animation_;
    bool pending_ = false;
    std::string message_ = "选择箭头以尝试抽离";
    std::vector<GameState> history_;
    std::vector<SolverAction> actions_;
    int mistakes_=0,hints_used_=0,undos_used_=0,reverse_target_=0,mistake_target_=0;
    double elapsed_=0;
    bool paused_=false;
    std::size_t revision_=0, hint_revision_=0;
    int hint_arrow_=0;
};
}
