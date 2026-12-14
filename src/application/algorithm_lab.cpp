#include "application/algorithm_lab.h"
#include <chrono>
#include <algorithm>
namespace unweave {
void AlgorithmLab::reset_state(){game_=source_?GameController::inspection(*source_):GameController(initial_);if(analysis_&&analysis_->generation){auto empty=initial_;empty.arrows.clear();game_=GameController(empty);}cursor_=action_=0;solution_pending_=false;pause();clock_=0;}
void AlgorithmLab::load(LevelDefinition level){if(busy())return;live_=nullptr;source_.reset();initial_=std::move(level);analysis_.reset();reset_state();}
void AlgorithmLab::load(const GameState& state){if(busy())return;live_=nullptr;source_=state;initial_=state.level();analysis_.reset();reset_state();}
void AlgorithmLab::bind(GameController& game){if(busy())return;live_=&game;live_revision_=game.revision();source_=game.state();initial_=game.state().level();analysis_.reset();reset_state();}
bool AlgorithmLab::analyze(bool force_search){if(busy()||game().busy())return false;if(live_){source_=live_->state();live_revision_=live_->revision();}reset_state();auto state=source_state();pending_=std::async(std::launch::async,[state,force_search]{LabAnalysis r;TraceScope scope(r.trace);r.solve=force_search?StateSearchSolver::solve(state):Solver::solve(state);return r;});return true;}
bool AlgorithmLab::analyze_topology(){
 if(busy()||game().busy())return false;if(live_){source_=live_->state();live_revision_=live_->revision();}reset_state();auto state=source_state();
 pending_=std::async(std::launch::async,[state]{LabAnalysis r;r.topology_only=true;TraceScope scope(r.trace);auto start=std::chrono::steady_clock::now();auto t=TopologicalSolver::solve(state);r.solve.used_topology=true;
 const bool unknown=t.status==TopologicalStatus::VerificationFailure ||
     std::any_of(t.constraints.begin(),t.constraints.end(),[](auto c){return c.reason==SimulationFailure::CoordinateOverflow;});
 r.solve.status=unknown?SolveStatus::TIMEOUT:t.status==TopologicalStatus::Solved?SolveStatus::SOLVED:SolveStatus::UNSOLVABLE;
 if(t.status==TopologicalStatus::Solved){r.solve.minimum_reversals=0;for(int id:t.order)r.solve.actions.push_back({ActionKind::Extract,id});}
 r.solve.elapsed_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();return r;});return true;
}
bool AlgorithmLab::generate(std::uint32_t seed){if(busy()||live_)return false;source_.reset();pause();pending_=std::async(std::launch::async,[seed]{LabAnalysis r;TraceScope scope(r.trace);GenerationConfig c;c.dimensions={4,4,4};c.min_length=3;c.max_length=7;c.target_fill=0.4;c.turn_probability=0.7;r.generation=LevelGenerator::generate(c,seed);return r;});return true;}
void AlgorithmLab::poll_analysis(){
 if(pending_.valid()&&pending_.wait_for(std::chrono::seconds(0))==std::future_status::ready){
  LabAnalysis result;
  try { result=pending_.get(); }
  catch(const std::exception&) { result.failed=true; }
  if(discard_pending_ || (live_ && live_revision_!=live_->revision())){
   discard_pending_=false;
   clear_analysis();
   return;
  }
  analysis_=std::move(result);
  if(analysis_->generation){auto& events=analysis_->trace.events;events.erase(std::remove_if(events.begin(),events.end(),[](const auto& e){return e.kind!=TraceKind::GenerationAttempt&&e.kind!=TraceKind::GenerationAccepted;}),events.end());}if(analysis_->generation&&analysis_->generation->level)initial_=*analysis_->generation->level;reset_state();}
}
void AlgorithmLab::update(float seconds,float speed){
 poll_analysis();
 if(live_ && live_->paused())return;
 if(seek_target_){
  for(int i=0;i<4&&seek_target_;++i){auto cursor=seek_solution_?action_:cursor_;if(cursor>=*seek_target_){seek_target_.reset();game_.pause(true);break;}
   bool advanced=seek_solution_?step_solution():step_event();game_.update(100);if(!advanced){seek_target_.reset();game_.pause(true);break;}
  }return;
 }
 game().update(seconds,speed);if(live_)game_.update(seconds,speed);
 if(live_&&live_->revision()!=live_revision_){
  if(solution_pending_){live_revision_=live_->revision();solution_pending_=false;}
  else if(!busy()){clear_analysis();}
 }
 clock_+=seconds;
 if(clock_>=0.25){clock_=0;if(events_auto_&&!game_.busy()&&!step_event())events_auto_=false;if(solution_auto_&&!game().busy()&&!step_solution())solution_auto_=false;}
}
bool AlgorithmLab::seek(std::size_t target,bool solution){
 if(busy()||!analysis_||(live_&&(solution||live_->busy())))return false;std::size_t count=solution?(analysis_->generation?analysis_->generation->reference_actions.size():analysis_->solve.actions.size()):analysis_->trace.events.size();
 auto committed=action_;reset_state();if(live_)action_=committed;seek_solution_=solution;seek_target_=std::min(target,count);return true;
}
void AlgorithmLab::reset(){if(live_)clear_analysis();else if(!busy())reset_state();}
bool AlgorithmLab::step_event(){
 if(busy()||!analysis_||game_.busy()||cursor_>=analysis_->trace.events.size())return false;
 if(action_>0&&!live_){reset_state();}
 game_.pause(false);
 const auto& e=analysis_->trace.events[cursor_++];
 if(e.kind==TraceKind::SearchPop||e.kind==TraceKind::SearchRelax){
  auto level=initial_;for(std::size_t i=0;i<level.arrows.size();++i)level.arrows[i].initially_reversed=(e.state.reversed&(std::uint64_t{1}<<i))!=0;
  level.rules.reverse_budget=source_state().reverse_remaining()-e.cost;GameState state(level);
  for(std::size_t i=0;i<level.arrows.size();++i)if(e.state.removed&(std::uint64_t{1}<<i))state.remove_arrow(level.arrows[i].id);
  game_=GameController::inspection(state);
 }else if(e.kind==TraceKind::TopologyPop){
  const auto graph=DependencyGraph::build(game_.state());
  if(graph.constraints().empty()&&e.arrow_id&&!game_.state().arrow(e.arrow_id).removed){
   game_.request_extract(e.arrow_id);
   // Shared mode renders the live board. Finish the invisible event before the next click.
   if(live_)game_.update(game_.animation().duration());
  }
 }else if(e.kind==TraceKind::GenerationAccepted){auto level=initial_;level.arrows=e.generated;level.exits.clear();level.rules.restricted_exits=false;game_=GameController(level);}
 return true;
}
bool AlgorithmLab::step_solution(){
 if(busy()||!analysis_||game().busy())return false;
 game().pause(false);
 const auto& actions=analysis_->generation?analysis_->generation->reference_actions:analysis_->solve.actions;
 const bool solved=analysis_->generation?analysis_->generation->status==GenerationStatus::Success:analysis_->solve.status==SolveStatus::SOLVED;
 if(!solved||action_>=actions.size())return false;
 // A verified solution always starts at its original state, independent of inspection cursor.
 if(!live_&&action_==0){game_=source_?GameController::inspection(*source_):GameController(initial_);cursor_=0;}
 const auto a=actions[action_];bool applied=a.kind==ActionKind::Reverse?game().reverse(a.arrow_id):game().request_extract(a.arrow_id);
 if(applied){++action_;if(live_){live_revision_=live_->revision();solution_pending_=a.kind==ActionKind::Extract;}}return applied;
}
}
