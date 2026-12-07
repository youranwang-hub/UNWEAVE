#include "application/algorithm_lab.h"
#include "application/storage.h"
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>
using namespace unweave;
void check(bool b,const char* message){if(!b)throw std::runtime_error(message);}
void wait(AlgorithmLab& lab){auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(15);while(lab.busy()){lab.update(0);if(std::chrono::steady_clock::now()>deadline)throw std::runtime_error("Lab worker timeout");std::this_thread::yield();}}
int main(){try{
 auto levels=load_campaign(std::filesystem::u8path(UNWEAVE_DATA_DIR)/"levels");
 for(int index:{0,10,20}){
  const GameState original(levels[index].level);const auto plain=Solver::solve(original);AlgorithmTrace trace;SolveResult observed;
  {TraceScope scope(trace);observed=Solver::solve(original);}
  check(active_trace==nullptr,"Trace scope restored");check(observed.status==plain.status&&observed.minimum_reversals==plain.minimum_reversals&&observed.actions.size()==plain.actions.size(),"Observer changes solver result");
  check(replay_solution(original,observed.actions),"Observed solution real replay");check(!trace.events.empty(),"No real algorithm events");
  for(const auto& e:trace.events){check(e.queue.size()<=trace.max_queue,"Queue bound");if(e.kind==TraceKind::SearchRelax)check(e.state.reversed==(e.state.reversed&~e.state.removed),"Canonical event state");if(e.kind==TraceKind::TopologyPop)check(e.node_ids.size()==e.indegrees.size(),"Degree node labels");}
  AlgorithmLab lab(levels[index].level);check(lab.analyze(),"Analyze start");wait(lab);std::size_t events=0;
  while(lab.step_event()){++events;lab.update(100);check(lab.game().state().consistent(),"Event state inconsistent");}
  check(events==lab.analysis()->trace.events.size(),"Missing event replay");lab.reset();
  while(lab.step_solution()){lab.update(100);check(lab.game().state().consistent(),"Operation state inconsistent");}
  check(lab.game().complete(),"Lab solution did not clear scene");check(original.consistent()&&!original.arrow(original.level().arrows[0].id).removed,"Lab changed source state");
 }
 GenerationConfig c;c.dimensions={4,4,4};c.min_length=3;c.max_length=7;c.target_fill=.4;c.turn_probability=.7;auto plain=LevelGenerator::generate(c,301);AlgorithmTrace generated;GenerationResult traced;{TraceScope scope(generated);traced=LevelGenerator::generate(c,301);}check(plain.status==traced.status&&plain.level->arrows.size()==traced.level->arrows.size(),"Generation observer changes result");
 std::size_t accepted=0;for(const auto& e:generated.events)if(e.kind==TraceKind::GenerationAccepted){LevelDefinition prefix;prefix.dimensions=c.dimensions;prefix.arrows=e.generated;check(MovementEngine::simulate(GameState(prefix),e.arrow_id).success,"Accepted event invalid");++accepted;}check(accepted==traced.level->arrows.size(),"Insertion events missing");
 AlgorithmTrace bounded;bounded.max_events=1;{TraceScope scope(bounded);check(Solver::solve(GameState(levels[10].level)).status==SolveStatus::SOLVED,"Bounded trace interrupted solver");}check(bounded.events.size()==1&&bounded.truncated,"Trace storage unbounded");
 AlgorithmLab lab(levels[0].level);check(lab.generate(301),"Generate start");wait(lab);while(lab.step_event()){lab.update(100);check(lab.game().state().consistent(),"Generation event inconsistent");}lab.reset();while(lab.step_solution())lab.update(100);check(lab.game().complete(),"Generated reference not playable");check(lab.analyze(),"Analyze generated map");wait(lab);check(!lab.analysis()->solve.actions.empty(),"Reanalysis accidentally solved empty generation preview");
 lab.reset();lab.play_events();for(int frame=0;frame<10000&&lab.playing();++frame)lab.update(0.1f);check(lab.cursor()==lab.analysis()->trace.events.size(),"Topology automatic playback stopped during animation");
 std::cout<<"lab topology/search/generation traces and independent real replay passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
