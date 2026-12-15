#include "application/storage.h"
#include "application/quality.h"
#include "application/background_job.h"
#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>
using namespace unweave;
namespace {
void check(bool b,const char* s){if(!b)throw std::runtime_error(s);}
template<class F>void rejects(F f){try{f();}catch(const std::exception&){return;}throw std::runtime_error("Invalid state accepted");}
LevelDefinition fixture(){auto l=prototype_level();l.rules={false,3,3,5};l.arrows[0].reversible=true;return l;}
LevelRecord record(){LevelRecord r;r.level=fixture();r.seed=123;r.generator_version="manual-test-v1";r.reference={{ActionKind::Extract,2},{ActionKind::Extract,1},{ActionKind::Extract,3}};return r;}
std::filesystem::path root(){return std::filesystem::current_path()/"system-test-output"/std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());}
void resources(){
 GameController g(fixture());const auto original=g.state().grid().cells();
 check(g.request_extract(1),"Failed operation accepted for feedback");g.update(1);
 check(g.mistakes()==1&&g.state().reverse_remaining()==3&&g.state().grid().cells()==original,"Mistake costs no resources");
 const auto hint=g.request_hint();check(hint.consumed&&g.hints_used()==1&&g.state().hint_remaining()==2,"Hint consumption");
 check(hint.action&&g.hint_arrow()==hint.action->arrow_id,"Highlight recommended arrow");
 check(g.reverse(1)&&g.state().reverse_remaining()==2,"Reverse costs one");
 check(!g.hint_arrow(),"Clear highlight after state change");
 check(g.undo()&&!g.state().arrow(1).reversed&&g.state().reverse_remaining()==3&&g.state().undo_remaining()==4,"Undo reverse refund");
 check(g.hints_used()==1&&g.mistakes()==1&&g.state().hint_remaining()==2&&g.undos_used()==1,"Non-restoring counters");
 check(g.request_extract(2),"Extract request");g.update(100);check(g.state().arrow(2).removed,"Extract commit");
 check(g.undo()&&!g.state().arrow(2).removed&&g.state().grid().cells()==original&&g.state().undo_remaining()==3,"Undo extraction");
 check(g.request_extract(3),"Group request");g.update(100);check(g.state().arrow(3).removed&&g.state().arrow(4).removed,"Group commit");
 check(g.undo()&&!g.state().arrow(3).removed&&!g.state().arrow(4).removed,"Undo whole group");
 GameController no(fixture());auto before=no.state().hint_remaining();SearchLimits limits;limits.max_ms=0;
 check(no.request_hint(limits).status==HintStatus::Timeout&&no.state().hint_remaining()==before,"Timeout never charges");
 const auto revision=no.revision();const auto solution=Solver::solve(no.state());no.reverse(1);
 check(!no.accept_hint(solution,revision).consumed,"Stale asynchronous hint never charges");
}
void scoring(){
 GameController g(fixture());g.targets(0,0);check(g.stars()==0,"No completion no stars");
 g.pause(true);auto time=g.elapsed();g.update(10);check(g.elapsed()==time&&!g.request_extract(2)&&!g.reverse(1),"Pause freezes timer and actions");g.pause(false);
 g.update(0.5f,2);check(g.elapsed()==0.5,"Animation speed does not accelerate time stats");
 for(int id:{2,1,3}){g.request_extract(id);g.update(100);}check(g.stars()==3,"Perfect completion three stars");
 g.undo();check(!g.complete()&&g.undos_used()==1,"Undo completion");g.request_extract(3);g.update(100);check(g.stars()==2,"Undo forfeits third star");
 auto snapshot=g.snapshot();snapshot.mistakes=1;auto with_mistake=GameController::restore(snapshot);check(with_mistake.stars()==1,"Mistake and undo lose both bonus stars");
 g.reset();check(g.mistakes()==0&&g.undos_used()==0&&g.hints_used()==0&&g.state().undo_remaining()==5,"Restart resets resources");
}
void persistence(){
 SaveStore store(root());GameController g(fixture());g.targets(0,0);g.request_hint();g.request_extract(2);g.update(100);g.pause(true);
 store.save_session(record(),g,false);std::string warning;auto loaded=store.load_session(warning);check(loaded.has_value(),"Session loaded");
 auto restored=GameController::restore(loaded->snapshot);
 check(restored.paused()&&restored.state().grid().cells()==g.state().grid().cells()&&restored.hints_used()==1&&restored.elapsed()==g.elapsed(),"Full session state restored");
 restored.pause(false);check(restored.undo()&&!restored.state().arrow(2).removed&&restored.state().hint_remaining()==2,"Restored history supports undo without hint refund");
 auto bad=loaded->snapshot;bad.expected_states[0].removed=true;rejects([&]{GameController::restore(bad);});
 bad=loaded->snapshot;bad.actions.push_back({ActionKind::Extract,999});rejects([&]{GameController::restore(bad);});
 bad=loaded->snapshot;bad.hints_used=999;rejects([&]{GameController::restore(bad);});
 Settings settings;settings.dark=true;settings.width=1600;settings.height=900;settings.animation_speed=1.5;settings.music_volume=0.2f;settings.sound_volume=0.8f;store.save_settings(settings);auto s=store.load_settings(warning);check(s.dark&&s.width==1600&&s.animation_speed==1.5&&s.music_volume==0.2f&&s.sound_volume==0.8f,"Settings persist");
 Progress p;p.record(0,2);p.record(0,1);store.save_progress(p);check(store.load_progress(warning).stars[0]==2,"Historical maximum stars persist");
}
void corruption(){
 const auto dir=root();SaveStore store(dir);GameController g(fixture());store.save_session(record(),g,false);
 g.request_extract(2);g.update(100);store.save_session(record(),g,false);
 {std::ofstream f(dir/"session.json");f<<"{truncated";}
 std::string warning;const auto recovered=store.load_session(warning);
 check(recovered.has_value()&&!warning.empty()&&recovered->snapshot.actions.empty(),"Recover valid backup after truncation");
 {std::ofstream f(dir/"session.json.bak");f<<"not json";}
 check(!store.load_session(warning),"Both corrupt saves rejected safely");
 {std::ofstream f(dir/"settings.json");f<<"{\"version\":99}";}
 check(!store.load_settings(warning).dark&&!warning.empty(),"Unsupported version falls back safely");
 {std::ofstream f(dir/"settings.json");f<<"{\"version\":1,\"dark\":false,\"xray\":false,\"width\":1280,\"height\":800,\"speed\":1}";}
 auto legacy=store.load_settings(warning);check(legacy.music_volume==0.35f&&legacy.sound_volume==0.65f,"Legacy audio defaults");
 {std::ofstream f(dir/"settings.json");f<<"{\"version\":1,\"dark\":false,\"xray\":false,\"width\":1280,\"height\":800,\"speed\":1,\"music_volume\":9}";}
 check(store.load_settings(warning).music_volume==0.35f,"Invalid audio gain safely rejected");
 Progress p;store.save_progress(p);{std::ofstream f(dir/"progress.json.tmp");f<<"{partial";}
 check(store.load_progress(warning).stars==p.stars,"Uncommitted temporary file ignored");
}
void quality(){
 for(int i=1;i<=3;++i){auto r=SaveStore::read_level(std::filesystem::u8path(UNWEAVE_DATA_DIR)/"showcases"/(std::to_string(i)+".json"));auto m=DifficultyEvaluator::evaluate(GameState(r.level));check(m.fill_ratio>=0.48&&m.average_length>=6&&m.average_turns>=2.5&&m.initially_removable_ratio<=0.65,"Showcase quality");check(replay_solution(GameState(r.level),r.reference),"Showcase real replay");auto generated=LevelGenerator::generate(r.config,r.seed);check(generated.level.has_value()&&generated.level->arrows[0].path==r.level.arrows[0].path,"Showcase seed reproducible");}
}
void campaign(){
 const auto levels=load_campaign(std::filesystem::u8path(UNWEAVE_DATA_DIR)/"levels");check(levels.size()==25,"Campaign count");
 Progress p;check(p.unlocked(0)&&!p.unlocked(1)&&!p.unlocked(5),"Initial level/chapter gating");
 for(std::size_t i=0;i<levels.size();++i){const auto& r=levels[i];check(replay_solution(GameState(r.level),r.reference),"Stored actual campaign reference invalid");
   SearchLimits campaign_limits;campaign_limits.max_ms=30000;const auto solve=Solver::solve(GameState(r.level),campaign_limits);check(solve.status==SolveStatus::SOLVED,("Campaign solver slot "+std::to_string(i+1)).c_str());
   if(r.target_optimal)check(solve.minimum_reversals==r.reverse_target,"Optimal target accurate");
   GameController game(r.level);game.targets(r.reverse_target,r.mistake_target);
   for(auto action:solve.actions){if(action.kind==ActionKind::Reverse)check(game.reverse(action.arrow_id),"Campaign reverse");else{check(game.request_extract(action.arrow_id),"Campaign extract");game.update(100);}}
   check(game.complete()&&game.stars()==3&&p.unlocked(static_cast<int>(i)),"Campaign complete and evaluate");p.record(static_cast<int>(i),game.stars());
   auto generated=r.composite?LevelGenerator::generate_composite(r.config,r.seed,*r.composite):LevelGenerator::generate(r.config,r.seed);
   check(generated.status==GenerationStatus::Success&&generated.level->arrows.size()>=r.level.arrows.size(),"Authored campaign must retain the exact seed-derived arrow prefix");
   for(std::size_t j=0;j<r.level.arrows.size();++j)check(generated.level->arrows[j].path==r.level.arrows[j].path&&generated.level->arrows[j].initially_reversed==r.level.arrows[j].initially_reversed,"Stored geometry matches fixed seed");
 }
 check(std::all_of(p.stars.begin(),p.stars.end(),[](int n){return n==3;}),"All campaign progress unlocked");
 std::cout<<"campaign verified=25 cleared=25 stars=75 fixed_seeds_reproduced=25\n";
}
void background(){
 BackgroundJob job;std::promise<void> release;const auto gate=release.get_future().share();
 check(job.start([gate]{gate.wait();JobResult r;r.error="completed";return r;}),"Start background job");
 check(!job.poll()&&job.running(),"Polling non-blocking");job.cancel();release.set_value();
 for(int i=0;i<1000&&job.running();++i){check(!job.poll(),"Cancelled result must never publish");std::this_thread::yield();}
 while(job.running()){job.poll();std::this_thread::yield();}
 check(job.start([]{JobResult r;r.solve=Solver::solve(GameState(prototype_level()));return r;}),"Restart after cancellation");
 std::optional<JobResult> result;while(job.running()){result=job.poll();if(result)break;std::this_thread::yield();}
 check(result&&result->solve->status==SolveStatus::SOLVED,"Real asynchronous solver");
}
}
int main(int argc,char**argv){try{if(argc!=2)throw std::runtime_error("Expected test case");std::string name=argv[1];
 if(name=="quality")quality();else if(name=="resources")resources();else if(name=="scoring")scoring();else if(name=="persistence")persistence();else if(name=="corruption")corruption();else if(name=="campaign")campaign();else if(name=="background")background();else throw std::runtime_error("Unknown test");
 std::cout<<name<<" passed\n";return 0;
}catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
