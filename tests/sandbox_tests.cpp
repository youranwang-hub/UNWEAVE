#include "application/sandbox_session.h"
#include <chrono>
#include <thread>
#include <iostream>
#include <stdexcept>
using namespace unweave;
namespace {
void check(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
void wait(SandboxSession& session){auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(20);while(session.generating()||session.lab().busy()||session.hinting()){session.update(0);if(std::chrono::steady_clock::now()>deadline)throw std::runtime_error("Sandbox worker timeout");std::this_thread::yield();}}
void identical(const ControllerSnapshot& a,const ControllerSnapshot& b){
 check(a.actions.size()==b.actions.size()&&a.mistakes==b.mistakes&&a.hints_used==b.hints_used&&a.undos_used==b.undos_used&&a.elapsed==b.elapsed,"Challenge counters/history changed by analysis");
 check(a.expected_states.size()==b.expected_states.size(),"Challenge geometry changed");
 for(std::size_t i=0;i<a.expected_states.size();++i)check(a.expected_states[i].removed==b.expected_states[i].removed&&a.expected_states[i].reversed==b.expected_states[i].reversed,"Challenge state changed by analysis");
}
}
int main(){try{
 auto levels=load_campaign(std::filesystem::u8path(UNWEAVE_DATA_DIR)/"levels");SandboxSession session(levels.at(10));session.start();
 auto& challenge=session.challenge();
 // Exercise multiple real operations, including reversed orientation and removed occupancy.
 for(int i=0;i<3&&!challenge.complete();++i){auto solve=Solver::solve(challenge.state());check(solve.status==SolveStatus::SOLVED&&!solve.actions.empty(),"Fixture not solvable");auto a=solve.actions.front();check(a.kind==ActionKind::Reverse?challenge.reverse(a.arrow_id):challenge.request_extract(a.arrow_id),"Fixture action rejected");session.update(100);}
 check(session.enter_analysis(),"Topology source handoff failed");check(session.lab().analyze_topology(),"Topology analysis did not start");wait(session);check(session.lab().analysis()->topology_only&&session.lab().analysis()->solve.used_topology,"Topology selector dispatched a different algorithm");session.enter_challenge();
 const auto before=challenge.snapshot();const auto grid=challenge.state().grid().cells();const auto budget=challenge.state().reverse_remaining();
 check(session.enter_analysis()&&session.analysis_current(),"Snapshot source not current");check(session.lab().analyze(true),"Search did not start");wait(session);
 check(replay_solution(challenge.state(),session.lab().analysis()->solve.actions),"Snapshot solution invalid");
 while(session.lab().step_solution())session.update(100);
 check(session.lab().game().complete(),"Snapshot replay incomplete");identical(before,challenge.snapshot());check(grid==challenge.state().grid().cells()&&budget==challenge.state().reverse_remaining(),"Analysis modified occupancy/resources");
 session.enter_challenge();session.toggle_pause();check(session.challenge().paused(),"Pause not set");check(session.enter_analysis(),"Paused analysis handoff failed");session.enter_challenge();check(session.challenge().paused(),"Analysis lost player pause");session.toggle_pause();check(!session.challenge().paused(),"Pause not restored");check(session.enter_analysis(),"Resume analysis failed");
 const auto cursor=session.lab().action_cursor();session.enter_challenge();check(session.enter_analysis(),"Second tab switch failed");check(session.lab().action_cursor()==cursor,"Unchanged source lost replay cursor");session.enter_challenge();
 check(challenge.undo(),"Challenge history lost on tab switch");check(!session.analysis_current(),"Undo did not invalidate source");check(session.enter_analysis()&&session.analysis_current(),"New source not captured");check(!session.lab().analysis(),"Old analysis retained after source change");session.enter_challenge();
 const auto stable=challenge.snapshot();GenerationConfig invalid;invalid.dimensions={0,0,0};CompositeConfig special;special.reverse_count=special.lock_count=special.symbiosis_pairs=0;special.restricted_exits=false;
 check(session.generate(invalid,special,1),"Invalid generation task did not start");wait(session);identical(stable,challenge.snapshot());
 GenerationConfig small;small.dimensions={3,3,3};small.min_length=2;small.max_length=4;small.target_fill=.2;
 check(session.generate(small,special,2),"Generation task did not start");session.cancel_generation();wait(session);identical(stable,challenge.snapshot());
 // A completed worker for an obsolete epoch must not replace a newer session.
 check(session.generate(small,special,3),"Stale task did not start");session.replace(levels.at(0));auto epoch=session.epoch();wait(session);check(session.epoch()==epoch&&session.record().number==levels[0].number,"Stale worker replaced space");
 SavedSession saved{levels[10],stable,false};session.restore(saved);identical(stable,session.challenge().snapshot());
 session.restart();check(session.challenge().snapshot().actions.empty()&&session.challenge().state().consistent()&&!session.analysis_current(),"Restart did not reset challenge/invalidate analysis");
 std::cout<<"sandbox snapshot isolation, tab retention, undo invalidation, failure/cancel/stale worker and restore passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
