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
 // Remaining-state handoff must retain removed arrows, orientation and budget.
 GameController challenge(levels[10].level);auto plan=Solver::solve(challenge.state());
 check(!plan.actions.empty(),"No challenge action");const auto first=plan.actions.front();
 check(first.kind==ActionKind::Reverse?challenge.reverse(first.arrow_id):challenge.request_extract(first.arrow_id),"Challenge action failed");challenge.update(100);
 const auto before=challenge.snapshot();AlgorithmLab remaining(levels[0].level);remaining.load(challenge.state());check(remaining.analyze(),"Remaining analysis start");wait(remaining);
 check(replay_solution(challenge.state(),remaining.analysis()->solve.actions),"Remaining solution mismatch");
 while(remaining.step_solution())remaining.update(100);check(remaining.game().complete(),"Remaining replay failed");
 remaining.reset();check(remaining.game().state().reverse_remaining()==challenge.state().reverse_remaining(),"Remaining budget reset");
 for(const auto& arrow:challenge.state().level().arrows){check(remaining.game().state().arrow(arrow.id).removed==challenge.state().arrow(arrow.id).removed,"Removed arrow resurrected");check(remaining.game().state().arrow(arrow.id).reversed==challenge.state().arrow(arrow.id).reversed,"Orientation lost");}
 check(challenge.snapshot().actions.size()==before.actions.size(),"Analysis mutated challenge history");
 check(remaining.analyze(true),"Remaining search reanalysis");wait(remaining);
 while(remaining.step_event()){auto e=remaining.event();if(e&&(e->kind==TraceKind::SearchPop||e->kind==TraceKind::SearchRelax))check(remaining.game().state().reverse_remaining()==challenge.state().reverse_remaining()-e->cost,"Search inspection restored spent reverse budget");remaining.update(100);}

 // Seeking uses the same real events/actions, including backwards to the captured source.
 AlgorithmLab timeline(levels[0].level);check(timeline.analyze(),"Timeline analyze");wait(timeline);
 check(timeline.seek(timeline.analysis()->trace.events.size()),"Timeline seek start");for(int i=0;i<10000&&timeline.seeking();++i)timeline.update(0);
 check(!timeline.seeking()&&timeline.cursor()==timeline.analysis()->trace.events.size(),"Timeline events incomplete");
 check(timeline.seek(0),"Timeline backward seek");timeline.update(0);check(timeline.cursor()==0&&timeline.game().state().grid().cells()==GameState(levels[0].level).grid().cells(),"Timeline backward did not restore source");
 check(timeline.seek(timeline.analysis()->solve.actions.size(),true),"Solution seek start");for(int i=0;i<10000&&timeline.seeking();++i)timeline.update(0);check(timeline.game().complete(),"Solution timeline real replay failed");
 GenerationConfig c;c.dimensions={4,4,4};c.min_length=3;c.max_length=7;c.target_fill=.4;c.turn_probability=.7;auto plain=LevelGenerator::generate(c,301);AlgorithmTrace generated;GenerationResult traced;{TraceScope scope(generated);traced=LevelGenerator::generate(c,301);}check(plain.status==traced.status&&plain.level->arrows.size()==traced.level->arrows.size(),"Generation observer changes result");
 std::size_t accepted=0;for(const auto& e:generated.events)if(e.kind==TraceKind::GenerationAccepted){LevelDefinition prefix;prefix.dimensions=c.dimensions;prefix.arrows=e.generated;check(MovementEngine::simulate(GameState(prefix),e.arrow_id).success,"Accepted event invalid");++accepted;}check(accepted==traced.level->arrows.size(),"Insertion events missing");
 AlgorithmTrace bounded;bounded.max_events=1;{TraceScope scope(bounded);check(Solver::solve(GameState(levels[10].level)).status==SolveStatus::SOLVED,"Bounded trace interrupted solver");}check(bounded.events.size()==1&&bounded.truncated,"Trace storage unbounded");
 AlgorithmLab lab(levels[0].level);check(lab.generate(301),"Generate start");wait(lab);while(lab.step_event()){lab.update(100);check(lab.game().state().consistent(),"Generation event inconsistent");}lab.reset();while(lab.step_solution())lab.update(100);check(lab.game().complete(),"Generated reference not playable");check(lab.analyze(),"Analyze generated map");wait(lab);check(!lab.analysis()->solve.actions.empty(),"Reanalysis accidentally solved empty generation preview");
 lab.reset();lab.play_events();for(int frame=0;frame<10000&&lab.playing();++frame)lab.update(0.1f);check(lab.cursor()==lab.analysis()->trace.events.size(),"Topology automatic playback stopped during animation");
 std::cout<<"lab topology/search/generation traces and independent real replay passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
