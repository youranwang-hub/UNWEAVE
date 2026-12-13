#include "application/algorithm_lab.h"
#include <chrono>
#include <algorithm>
namespace unweave {
void AlgorithmLab::reset_state(){game_=source_?GameController::inspection(*source_):GameController(initial_);if(analysis_&&analysis_->generation){auto empty=initial_;empty.arrows.clear();game_=GameController(empty);}cursor_=action_=0;pause();clock_=0;}
void AlgorithmLab::load(LevelDefinition level){if(busy())return;source_.reset();initial_=std::move(level);analysis_.reset();reset_state();}
void AlgorithmLab::load(const GameState& state){if(busy())return;source_=state;initial_=state.level();analysis_.reset();reset_state();}
bool AlgorithmLab::analyze(bool force_search){if(busy())return false;reset_state();auto state=source_.value_or(GameState(initial_));pending_=std::async(std::launch::async,[state,force_search]{LabAnalysis r;TraceScope scope(r.trace);r.solve=force_search?StateSearchSolver::solve(state):Solver::solve(state);return r;});return true;}
bool AlgorithmLab::analyze_topology(){
 if(busy())return false;reset_state();auto state=source_.value_or(GameState(initial_));
 pending_=std::async(std::launch::async,[state]{LabAnalysis r;r.topology_only=true;TraceScope scope(r.trace);auto start=std::chrono::steady_clock::now();auto t=TopologicalSolver::solve(state);r.solve.used_topology=true;
 r.solve.status=t.status==TopologicalStatus::Solved?SolveStatus::SOLVED:SolveStatus::UNSOLVABLE;
 if(t.status==TopologicalStatus::Solved){r.solve.minimum_reversals=0;for(int id:t.order)r.solve.actions.push_back({ActionKind::Extract,id});}
 r.solve.elapsed_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();return r;});return true;
}
bool AlgorithmLab::generate(std::uint32_t seed){if(busy())return false;source_.reset();pause();pending_=std::async(std::launch::async,[seed]{LabAnalysis r;TraceScope scope(r.trace);GenerationConfig c;c.dimensions={4,4,4};c.min_length=3;c.max_length=7;c.target_fill=0.4;c.turn_probability=0.7;r.generation=LevelGenerator::generate(c,seed);return r;});return true;}
void AlgorithmLab::update(float seconds){
 if(pending_.valid()&&pending_.wait_for(std::chrono::seconds(0))==std::future_status::ready){analysis_=pending_.get();if(analysis_->generation){auto& events=analysis_->trace.events;events.erase(std::remove_if(events.begin(),events.end(),[](const auto& e){return e.kind!=TraceKind::GenerationAttempt&&e.kind!=TraceKind::GenerationAccepted;}),events.end());}if(analysis_->generation&&analysis_->generation->level)initial_=*analysis_->generation->level;reset_state();}
 if(seek_target_){
  for(int i=0;i<4&&seek_target_;++i){auto cursor=seek_solution_?action_:cursor_;if(cursor>=*seek_target_){seek_target_.reset();game_.pause(true);break;}
   bool advanced=seek_solution_?step_solution():step_event();game_.update(100);if(!advanced){seek_target_.reset();game_.pause(true);break;}
  }return;
 }
 game_.update(seconds);clock_+=seconds;
 if(clock_>=0.25){clock_=0;if(events_auto_&&!game_.busy()&&!step_event())events_auto_=false;if(solution_auto_&&!game_.busy()&&!step_solution())solution_auto_=false;}
}
bool AlgorithmLab::seek(std::size_t target,bool solution){
 if(busy()||!analysis_)return false;std::size_t count=solution?(analysis_->generation?analysis_->generation->reference_actions.size():analysis_->solve.actions.size()):analysis_->trace.events.size();
 reset_state();seek_solution_=solution;seek_target_=std::min(target,count);return true;
}
void AlgorithmLab::reset(){if(!busy())reset_state();}
bool AlgorithmLab::step_event(){
 if(busy()||!analysis_||game_.busy()||cursor_>=analysis_->trace.events.size())return false;
 if(action_>0){reset_state();}
 game_.pause(false);
 const auto& e=analysis_->trace.events[cursor_++];
 if(e.kind==TraceKind::SearchPop||e.kind==TraceKind::SearchRelax){
  auto level=initial_;for(std::size_t i=0;i<level.arrows.size();++i)level.arrows[i].initially_reversed=(e.state.reversed&(std::uint64_t{1}<<i))!=0;
  level.rules.reverse_budget=source_state().reverse_remaining()-e.cost;GameState state(level);
  for(std::size_t i=0;i<level.arrows.size();++i)if(e.state.removed&(std::uint64_t{1}<<i))state.remove_arrow(level.arrows[i].id);
  game_=GameController::inspection(state);
 }else if(e.kind==TraceKind::TopologyPop){
  const auto graph=DependencyGraph::build(game_.state());
  if(graph.constraints().empty()&&e.arrow_id&&!game_.state().arrow(e.arrow_id).removed)game_.request_extract(e.arrow_id);
 }else if(e.kind==TraceKind::GenerationAccepted){auto level=initial_;level.arrows=e.generated;level.exits.clear();level.rules.restricted_exits=false;game_=GameController(level);}
 return true;
}
bool AlgorithmLab::step_solution(){
 if(busy()||!analysis_||game_.busy())return false;
 game_.pause(false);
 const auto& actions=analysis_->generation?analysis_->generation->reference_actions:analysis_->solve.actions;
 const bool solved=analysis_->generation?analysis_->generation->status==GenerationStatus::Success:analysis_->solve.status==SolveStatus::SOLVED;
 if(!solved||action_>=actions.size())return false;
 // A verified solution always starts at its original state, independent of inspection cursor.
 if(action_==0){game_=source_?GameController::inspection(*source_):GameController(initial_);cursor_=0;}
 const auto a=actions[action_];bool applied=a.kind==ActionKind::Reverse?game_.reverse(a.arrow_id):game_.request_extract(a.arrow_id);
 if(applied)++action_;return applied;
}
}
