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
int main(int argc,char** argv){try{
 if(argc>1&&std::string(argv[1])=="generation"){
  for(int i=0;i<4;++i){
   GenerationConfig c;c.dimensions={3+i,3+i,3+i};c.target_fill=i?.45+.025*i:.2;c.min_length=i?6:2;c.max_length=i?14:4;c.turn_probability=.75;c.max_attempts=5000;
   CompositeConfig special;special.reverse_count=i?1:0;special.lock_count=i>1?1:0;special.symbiosis_pairs=i>1?1:0;special.restricted_exits=i>1;
   int passed=0,selected=0;for(unsigned seed=100;seed<108;++seed){
    auto first=generate_quality(c,seed,special);passed+=first.status==GenerationStatus::Success;
    auto r=generate_sandbox_space(c,seed,special);selected+=r.status==GenerationStatus::Success;
    std::cout<<"template="<<i<<" request="<<seed<<" seed="<<r.seed<<" status="<<int(r.status)<<" ms="<<r.elapsed_ms<<std::endl;
    check(r.status==GenerationStatus::Success&&r.level.has_value(),"Preset failed bounded candidate selection");
    check(replay_solution(GameState(*r.level),r.reference_actions),"Selected candidate failed real replay");
    check(r.config.dimensions==c.dimensions&&r.config.target_fill==c.target_fill&&r.config.min_length==c.min_length&&r.config.max_length==c.max_length&&r.config.turn_probability==c.turn_probability,"Candidate selection changed user settings");
    auto reproduced=generate_quality(r.config,r.seed,special);
    check(reproduced.status==GenerationStatus::Success&&reproduced.level->arrows.size()==r.level->arrows.size(),"Published seed not reproducible");
    for(std::size_t j=0;j<r.level->arrows.size();++j)check(reproduced.level->arrows[j].path==r.level->arrows[j].path,"Published seed geometry changed");
   }
   std::cout<<"template="<<i<<" before="<<passed<<"/8 after="<<selected<<"/8"<<std::endl;
  }
  CompositeConfig ordinary;ordinary.reverse_count=ordinary.lock_count=ordinary.symbiosis_pairs=0;ordinary.restricted_exits=false;
  GenerationConfig impossible;impossible.dimensions={6,6,6};impossible.target_fill=.1;impossible.min_length=impossible.max_length=6;impossible.turn_probability=0;impossible.max_attempts=100;
  unsigned attempts=0;
  auto exhausted=generate_sandbox_space(impossible,100,ordinary,[&]{++attempts;return false;});
  check(exhausted.status!=GenerationStatus::Success&&!exhausted.level&&attempts>0&&attempts<=16,"Exhausted selection published a rejected level or exceeded budget");
  auto cancelled=generate_sandbox_space(impossible,100,ordinary,[]{return true;});
  check(!cancelled.level,"Cancelled selection published a candidate");
  std::cout<<"bounded failure and cancellation passed"<<std::endl;
  return 0;
 }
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
