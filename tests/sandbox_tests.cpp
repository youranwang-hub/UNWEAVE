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
 auto levels=load_campaign(std::filesystem::u8path(UNWEAVE_DATA_DIR)/"levels");SandboxSession session(levels.at(4));session.start();
 // Switch before the first poll. A completed future must not lock out the next analysis.
 SandboxSession background(levels.front());background.start();
 check(background.enter_analysis()&&background.lab().analyze_topology(),"Background topology");
 background.enter_challenge();
 auto first=levels.front().reference.front();
 check(first.kind==ActionKind::Extract&&background.challenge().request_extract(first.arrow_id),"First extraction");
 background.update(10);wait(background);
 check(background.enter_analysis()&&!background.lab().analysis(),"Stale result blocked or replaced new analysis");
 check(background.challenge().actions().size()==1&&background.challenge().elapsed()==10,"Double update on return");
 background.toggle_pause();background.update(1);
 check(background.challenge().paused()&&background.challenge().elapsed()==10,"Lab pause advanced clock");
 background.toggle_pause();
 SandboxSession rapid(levels.front());rapid.start();
 check(rapid.enter_analysis()&&rapid.lab().analyze_topology(),"Rapid topology");wait(rapid);
 auto count=rapid.lab().analysis()->trace.events.size();
 check(count>2,"Insufficient topology steps");
 for(std::size_t i=0;i<count;++i){
     rapid.lab().pause();
     check(rapid.lab().step_event(),"Next event frozen by private animation");
     rapid.update(.01f);
 }
 check(rapid.challenge().actions().empty()&&rapid.lab().cursor()==count,"Event changed challenge");
 check(rapid.lab().step_solution(),"Playback unavailable");
 rapid.update(rapid.challenge().animation().duration()*.55f,2);
 check(!rapid.challenge().busy()&&rapid.challenge().can_undo(),"Lab speed or undo availability");
 auto& challenge=session.challenge();
 auto extract=[&](GameController& game){auto solve=Solver::solve(game.state());check(solve.status==SolveStatus::SOLVED&&!solve.actions.empty(),"No fixture solution");auto a=solve.actions.front();check(a.kind==ActionKind::Extract&&game.request_extract(a.arrow_id),"Expected real extraction");session.update(100);};
 extract(challenge);extract(challenge);check(challenge.snapshot().actions.size()==2,"Challenge did not reach step two");
 check(session.enter_analysis()&&&session.lab().game()==&challenge,"Lab is not bound to shared controller");
 const auto two=challenge.snapshot();check(session.lab().analyze_topology(),"Topology analysis did not start");wait(session);identical(two,challenge.snapshot());
 // Algorithm events are observations, not committed search-branch states.
 while(session.lab().step_event())session.update(100);
 check(challenge.snapshot().actions.size()==2,"Observing algorithm events committed gameplay");
 extract(session.lab().game());extract(session.lab().game());extract(session.lab().game());
 check(challenge.snapshot().actions.size()==5,"Lab actions did not advance shared progress to five");
 const auto five=challenge.snapshot();const auto grid=challenge.state().grid().cells();session.enter_challenge();identical(five,challenge.snapshot());check(grid==challenge.state().grid().cells(),"Tab return changed occupancy");
 check(challenge.undo()&&challenge.snapshot().actions.size()==4&&challenge.undos_used()==1,"Undo did not cross lab/challenge boundary");
 check(session.enter_analysis(),"Reenter analysis failed");check(session.lab().game().snapshot().actions.size()==4,"Lab did not reflect challenge undo");
 check(session.lab().analyze_topology(),"Recompute failed");wait(session);
 const auto four=challenge.snapshot();check(session.lab().step_solution(),"Live solution playback did not start");session.update(100);
 check(challenge.snapshot().actions.size()==five.actions.size(),"Solution playback did not commit one action");
 auto committed_cursor=session.lab().action_cursor();session.lab().step_event();session.update(0);check(session.lab().action_cursor()==committed_cursor,"Observing events lost committed playback cursor");
 if(session.lab().analysis()&&!session.lab().analysis()->trace.events.empty()){check(session.lab().seek(1,false),"Event seek rejected");wait(session);while(session.lab().seeking())session.update(0);check(session.lab().action_cursor()==committed_cursor,"Event seeking rewound shared operation cursor");}
 const auto committed=challenge.snapshot();session.lab().reset();identical(committed,challenge.snapshot());
 check(!session.lab().analysis(),"Reset did not clear analysis result");session.enter_challenge();
 session.toggle_pause();check(challenge.paused(),"Pause not set");check(session.enter_analysis(),"Paused analysis entry failed");session.enter_challenge();check(challenge.paused(),"Player pause lost across tabs");session.toggle_pause();
 // The live controller carries resources and full undo history, not only geometry.
 SandboxSession reversals(levels.at(14));reversals.start();check(reversals.enter_analysis(),"Reverse lab entry failed");
 int reversible=0;for(const auto& a:reversals.challenge().state().level().arrows)if(a.reversible){reversible=a.id;break;}
 auto budget=reversals.challenge().state().reverse_remaining();check(reversible&&reversals.lab().game().reverse(reversible),"Live reversal failed");reversals.update(0);reversals.enter_challenge();
 check(reversals.challenge().state().reverse_remaining()==budget-1&&reversals.challenge().undo()&&reversals.challenge().state().reverse_remaining()==budget,"Shared reversal resources/undo lost");
 SandboxSession automatic(levels.at(4));automatic.start();check(automatic.enter_analysis()&&automatic.lab().analyze_topology(),"Automatic shared solve entry failed");wait(automatic);automatic.lab().play_solution();
 for(int tick=0;tick<500&&(automatic.lab().playing()||automatic.challenge().busy());++tick)automatic.update(1);
 check(automatic.challenge().complete(),"Automatic shared playback stopped before completion");automatic.enter_challenge();check(automatic.challenge().complete()&&!automatic.challenge().snapshot().actions.empty(),"Completed playback lost on tab return");
 const auto stable=challenge.snapshot();GenerationConfig invalid;invalid.dimensions={0,0,0};CompositeConfig special;special.reverse_count=special.lock_count=special.symbiosis_pairs=0;special.restricted_exits=false;
 check(session.generate(invalid,special,1),"Invalid generation task did not start");wait(session);identical(stable,challenge.snapshot());
 GenerationConfig small;small.dimensions={3,3,3};small.min_length=2;small.max_length=4;small.target_fill=.2;
 check(session.generate(small,special,2),"Generation task did not start");session.cancel_generation();wait(session);identical(stable,challenge.snapshot());
 check(session.generate(small,special,3),"Stale task did not start");session.replace(levels.at(0));auto epoch=session.epoch();wait(session);check(session.epoch()==epoch&&session.record().number==levels[0].number,"Stale worker replaced space");
 SavedSession saved{levels[4],stable,false};session.restore(saved);identical(stable,session.challenge().snapshot());
 session.restart();check(session.challenge().snapshot().actions.empty()&&session.challenge().state().consistent()&&!session.analysis_current(),"Restart failed");
 std::cout<<"sandbox shared session: challenge 2 + lab 3 = 5; shared playback, resources, undo, observations and restore passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
