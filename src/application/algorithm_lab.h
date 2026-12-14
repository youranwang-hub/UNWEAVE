#pragma once
#include "application/game_controller.h"
#include "algorithms/generator.h"
#include "algorithms/trace.h"
#include <future>
namespace unweave {
struct LabAnalysis {AlgorithmTrace trace;SolveResult solve;std::optional<GenerationResult> generation;bool topology_only=false;bool failed=false;};
class AlgorithmLab {
 GameController* live_=nullptr;
 std::size_t live_revision_=0;bool solution_pending_=false, discard_pending_=false;
 std::optional<GameState> source_;LevelDefinition initial_;GameController game_;std::future<LabAnalysis> pending_;
 std::optional<std::size_t> seek_target_;bool seek_solution_=false;
 std::optional<LabAnalysis> analysis_;std::size_t cursor_=0,action_=0;bool events_auto_=false,solution_auto_=false;double clock_=0;
public:
 explicit AlgorithmLab(LevelDefinition level):initial_(std::move(level)),game_(initial_){}
 void load(LevelDefinition level);
 void load(const GameState& state);
 void bind(GameController& game);
 void unbind(){discard_pending_=busy();pause();live_=nullptr;solution_pending_=false;}
 bool shared_session()const{return live_!=nullptr;}
 bool analyze(bool force_search=false);
 bool analyze_topology();
 void clear_analysis(){if(!busy()){if(live_){source_=live_->state();live_revision_=live_->revision();}analysis_.reset();reset_state();}}
 bool generate(std::uint32_t seed);
 void poll_analysis();
 void update(float seconds,float speed=1);
 bool step_event();bool step_solution();void reset();
 bool seek(std::size_t target,bool solution=false);
 bool seeking()const{return seek_target_.has_value();}
 void pause(){seek_target_.reset();events_auto_=solution_auto_=false;game_.pause(true);}
 void play_events(){pause();game_.pause(false);events_auto_=true;}
 void play_solution(){pause();game_.pause(false);solution_auto_=true;}
 bool busy()const{return pending_.valid();}
 bool playing()const{return events_auto_||solution_auto_;}
 const GameController& game()const{return live_?*live_:game_;}
 GameController& game(){return live_?*live_:game_;}
 const std::optional<LabAnalysis>& analysis()const{return analysis_;}
 const AlgorithmEvent* event()const{return analysis_&&cursor_>0?&analysis_->trace.events[cursor_-1]:nullptr;}
 std::size_t cursor()const{return cursor_;}
 std::size_t action_cursor()const{return action_;}
 GameState source_state()const{return source_?*source_:GameState(initial_);}
 const GameState& bound_source()const{return source_.value();}
 const LevelDefinition& initial()const{return initial_;}
private:void reset_state();
};
}
