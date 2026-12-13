#pragma once
#include "application/game_controller.h"
#include "algorithms/generator.h"
#include "algorithms/trace.h"
#include <future>
namespace unweave {
struct LabAnalysis {AlgorithmTrace trace;SolveResult solve;std::optional<GenerationResult> generation;bool topology_only=false;};
class AlgorithmLab {
 std::optional<GameState> source_;LevelDefinition initial_;GameController game_;std::future<LabAnalysis> pending_;
 std::optional<std::size_t> seek_target_;bool seek_solution_=false;
 std::optional<LabAnalysis> analysis_;std::size_t cursor_=0,action_=0;bool events_auto_=false,solution_auto_=false;double clock_=0;
public:
 explicit AlgorithmLab(LevelDefinition level):initial_(std::move(level)),game_(initial_){}
 void load(LevelDefinition level);
 void load(const GameState& state);
 bool analyze(bool force_search=false);
 bool analyze_topology();
 bool generate(std::uint32_t seed);
 void update(float seconds);
 bool step_event();bool step_solution();void reset();
 bool seek(std::size_t target,bool solution=false);
 bool seeking()const{return seek_target_.has_value();}
 void pause(){seek_target_.reset();events_auto_=solution_auto_=false;game_.pause(true);}
 void play_events(){pause();game_.pause(false);events_auto_=true;}
 void play_solution(){pause();game_.pause(false);solution_auto_=true;}
 bool busy()const{return pending_.valid();}
 bool playing()const{return events_auto_||solution_auto_;}
 const GameController& game()const{return game_;}
 GameController& game(){return game_;}
 const std::optional<LabAnalysis>& analysis()const{return analysis_;}
 const AlgorithmEvent* event()const{return analysis_&&cursor_>0?&analysis_->trace.events[cursor_-1]:nullptr;}
 std::size_t cursor()const{return cursor_;}
 std::size_t action_cursor()const{return action_;}
 GameState source_state()const{return source_.value_or(GameState(initial_));}
 const LevelDefinition& initial()const{return initial_;}
private:void reset_state();
};
}
