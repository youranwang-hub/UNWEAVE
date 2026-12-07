#include "algorithms/generator.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
using namespace unweave;
namespace {
void check(bool b,const char* message){if(!b)throw std::runtime_error(message);}
ArrowDefinition a(int id,std::vector<Point3D> path){ArrowDefinition r;r.id=id;r.path=std::move(path);return r;}
LevelDefinition forced(int rows,int budget) {
    LevelDefinition l;l.dimensions={3,rows,1};l.rules.restricted_exits=true;l.rules.reverse_budget=budget;l.rules.hint_budget=5;
    for(int y=0;y<rows;++y){auto arrow=a(10+y,{{1,y,0},{0,y,0}});arrow.reversible=true;l.arrows.push_back(arrow);
        l.exits.push_back({{0,y,0},Direction::NegativeX});}
    return l;
}
void solved_cost(const GameState& s,int cost){
    const auto r=Solver::solve(s);
    check(r.status==SolveStatus::SOLVED && r.minimum_reversals==cost,"Wrong optimal reverse cost");
    check(replay_solution(s,r.actions),"Solution not legal under real rules");
    check(std::count_if(r.actions.begin(),r.actions.end(),[](auto x){return x.kind==ActionKind::Reverse;})==cost,
          "Action reverse count differs from proven cost");
    std::cout<<"optimal_cost="<<cost<<" visited="<<r.visited_nodes<<" expanded="<<r.expanded_nodes
             <<" peak_queue="<<r.peak_queue<<" solve_ms="<<r.elapsed_ms<<'\n';
}
void optimal(){
    auto l=forced(1,3);l.exits.push_back({{2,0,0},Direction::PositiveX});
    GameState zero(l);solved_cost(zero,0);
    solved_cost(GameState(forced(1,1)),1);solved_cost(GameState(forced(2,2)),2);solved_cost(GameState(forced(3,3)),3);
    auto plain=l;plain.arrows[0].reversible=false;
    check(Solver::solve(GameState(plain)).used_topology,"Fixed direction should use topology");
    check(!Solver::solve(zero).used_topology,"Reversible state should use search");
    check(StateSearchSolver::solve(GameState(plain)).minimum_reversals==0,"Explicit search zero cost");
    LevelDefinition deadlock;deadlock.dimensions={5,1,1};deadlock.rules.reverse_budget=1;
    deadlock.arrows={a(1,{{1,0,0},{0,0,0}}),a(2,{{3,0,0},{4,0,0}})};
    for(auto& arrow:deadlock.arrows)arrow.reversible=true;
    solved_cost(GameState(deadlock),1);
}
void budgets(){
    check(Solver::solve(GameState(forced(2,1))).status==SolveStatus::UNSOLVABLE,"Insufficient budget must be unsolvable");
    check(Solver::solve(GameState(forced(1,0))).status==SolveStatus::UNSOLVABLE,"Zero budget exhausted");
    auto s=GameState(forced(2,2));s.reverse_arrow(10);
    solved_cost(s,1);check(s.reverse_remaining()==1 && s.arrow(10).reversed && !s.arrow(11).removed,
                         "Solve must preserve existing flags/resources");
    auto consumed=GameState(forced(1,2));consumed.reverse_arrow(10);consumed.reverse_arrow(10);
    check(Solver::solve(consumed).status==SolveStatus::UNSOLVABLE,"Use remaining, not original budget");
    auto done=GameState(forced(1,1));done.reverse_arrow(10);MovementEngine::extract(done,10);
    solved_cost(done,0);
    check(!apply_action(done,{ActionKind::Reverse,10}),"Cannot reverse removed arrow");
    check(!replay_solution(GameState(forced(1,1)),{{ActionKind::Extract,10}}),"Illegal replay rejected");
}
void limits(){
    const GameState s(forced(1,1));
    SearchLimits limits;limits.max_nodes=1;
    check(Solver::solve(s,limits).status==SolveStatus::TIMEOUT,"Node exhaustion cannot mean unsolvable");
    limits={};limits.max_ms=0;
    check(Solver::solve(s,limits).status==SolveStatus::TIMEOUT,"Time exhaustion cannot mean unsolvable");
    auto plain=forced(1,0);plain.arrows[0].reversible=false;
    check(Solver::solve(GameState(plain),limits).status==SolveStatus::TIMEOUT,"Unified topology time limit");
    limits={};limits.max_arrows=0;
    check(Solver::solve(s,limits).status==SolveStatus::TIMEOUT,"Applicability limit cannot mean unsolvable");
    auto many=forced(17,17);
    check(Solver::solve(GameState(many)).status==SolveStatus::TIMEOUT,"Default search size cap");
    auto result=StateSearchSolver::solve(GameState(forced(65,65)),SearchLimits{100,100000,2000});
    check(result.status==SolveStatus::TIMEOUT,"Avoid shifting beyond 64 bits");
    auto high=GameState(forced(64,1));
    for(int i=0;i<63;++i)high.remove_arrow(10+i);
    const auto bit63=StateSearchSolver::solve(high,SearchLimits{64,1000,2000});
    check(bit63.status==SolveStatus::SOLVED && bit63.minimum_reversals==1 &&
          replay_solution(high,bit63.actions),"Bit 63 and all-ones goal mask");
}
void canonical(){
    check(SearchState{3,7}.normalized()==SearchState{3,4},"Removed direction bits must be cleared");
    check(SearchState{3,3}.normalized()==SearchState{3,0}.normalized(),"Canonical terminal identity");
    auto l=forced(1,1);l.exits.push_back({{2,0,0},Direction::PositiveX});
    const auto r=StateSearchSolver::solve(GameState(l));
    check(r.status==SolveStatus::SOLVED && r.visited_nodes<=3 && r.minimum_reversals==0,"Hash canonical deduplication");
}
void mechanisms(){
    auto l=forced(2,2);l.arrows[0].symbiosis_group=4;l.arrows[1].symbiosis_group=4;
    solved_cost(GameState(l),2);
    auto s=GameState(l);const auto result=Solver::solve(s);
    check(std::count_if(result.actions.begin(),result.actions.end(),[](auto a){return a.kind==ActionKind::Extract;})==1,
          "Symbiosis is one zero-cost transaction");
    l.arrows[0].symbiosis_group.reset();l.arrows[1].symbiosis_group.reset();l.arrows[1].key_ids={10};
    solved_cost(GameState(l),2);
    l.arrows[0].key_ids={11};
    check(Solver::solve(GameState(l)).status==SolveStatus::UNSOLVABLE,"Reversal cannot bypass key cycle");
}
void hints(){
    auto s=GameState(forced(1,1));const auto cells=s.grid().cells();
    auto hint=Solver::hint(s);
    check(hint.consumed && hint.action && hint.action->kind==ActionKind::Reverse && s.hint_remaining()==4,
          "Effective reverse hint consumes exactly one");
    check(s.grid().cells()==cells && !s.arrow(10).reversed,"Hint does not execute move");
    check(apply_action(s,*hint.action),"Hint legal");
    hint=Solver::hint(s);check(hint.action && hint.action->kind==ActionKind::Extract,"Next extraction hint");
    check(apply_action(s,*hint.action),"Extraction hint legal");
    const auto remaining=s.hint_remaining();hint=Solver::hint(s);
    check(!hint.consumed && !hint.action && s.hint_remaining()==remaining,"Completed state gives no charged hint");
    s=GameState(forced(1,1));SearchLimits limit;limit.max_ms=0;
    hint=Solver::hint(s,limit);
    check(hint.solve.status==SolveStatus::TIMEOUT && !hint.consumed && s.hint_remaining()==5,"Timeout never charges hint");
    s=GameState(forced(1,0));hint=Solver::hint(s);
    check(!hint.consumed && s.hint_remaining()==5,"Unsolvable never charges hint");
    auto l=forced(1,1);l.rules.hint_budget=0;s=GameState(l);
    const auto no_resource=Solver::hint(s);
    check(no_resource.status==HintStatus::NoResource && !no_resource.action && s.hint_remaining()==0,"No hint resource");
    l=forced(2,2);l.arrows[0].symbiosis_group=1;l.arrows[1].symbiosis_group=1;
    s=GameState(l);s.reverse_arrow(10);s.reverse_arrow(11);hint=Solver::hint(s);
    check(hint.action && hint.action->kind==ActionKind::Extract &&
          MovementEngine::members(s,hint.action->arrow_id).size()==2,"Hint selects whole symbiosis group");
}
void composite(){
    GenerationConfig base;CompositeConfig special;
    int success=0,failure=0;double ms=0;
    for(std::uint32_t seed=0;seed<100;++seed){
        const auto r=LevelGenerator::generate_composite(base,seed,special);ms+=r.elapsed_ms;
        const auto repeat=LevelGenerator::generate_composite(base,seed,special);
        check(r.status==repeat.status,"Composite reproducibility status");
        if(r.status!=GenerationStatus::Success){++failure;check(!r.level && r.reference_actions.empty(),"No unverified output");continue;}
        ++success;check(r.level && replay_solution(GameState(*r.level),r.reference_actions),"Composite real replay");
        check(r.level->rules.restricted_exits && r.level->exits.size()>0,"Restricted exits injected");
        check(std::count_if(r.level->arrows.begin(),r.level->arrows.end(),[](const auto& a){return a.initially_reversed;})==1,
              "Initial reverse injected");
        check(std::any_of(r.level->arrows.begin(),r.level->arrows.end(),[](const auto& a){return !a.key_ids.empty();}),"Lock injected");
        check(std::count_if(r.level->arrows.begin(),r.level->arrows.end(),[](const auto& a){return a.symbiosis_group.has_value();})==2,
              "Symbiosis pair injected");
        check(r.reference_actions.size()==repeat.reference_actions.size(),"Composite reproducibility action count");
        for(std::size_t i=0;i<r.reference_actions.size();++i)
            check(r.reference_actions[i].kind==repeat.reference_actions[i].kind &&
                  r.reference_actions[i].arrow_id==repeat.reference_actions[i].arrow_id,"Composite deterministic actions");
        for(std::size_t i=0;i<r.level->arrows.size();++i)
            check(r.level->arrows[i].path==repeat.level->arrows[i].path &&
                  r.level->arrows[i].initially_reversed==repeat.level->arrows[i].initially_reversed,"Composite deterministic geometry");
        if(r.optimality_proven)check(r.minimum_reversals.has_value(),"Proof needs exact cost");
    }
    std::cout<<"composite seeds=100 success="<<success<<" injection_or_base_failures="<<failure<<" generation_ms="<<ms<<'\n';
    check(success>0,"Batch must exercise successful compound levels");
    special.search_limits.max_ms=0;
    auto fallback=LevelGenerator::generate_composite(base,123,special);
    check(fallback.status==GenerationStatus::Success && !fallback.optimality_proven && !fallback.minimum_reversals &&
          replay_solution(GameState(*fallback.level),fallback.reference_actions),"Timeout accepts only replayed witness, no optimality claim");
    special.reverse_budget=0;
    auto invalid=LevelGenerator::generate_composite(base,123,special);
    check(invalid.status==GenerationStatus::InvalidConfig && !invalid.level,"Invalid injection budget rejected");
    special={};special.lock_count=100;special.max_injection_attempts=1;
    const auto rejected=LevelGenerator::generate_composite(base,123,special);
    check(rejected.status==GenerationStatus::AttemptLimit && !rejected.level && rejected.reference_actions.empty() &&
          !rejected.minimum_reversals && !rejected.optimality_proven,"Rejected compound must not retain base-level proof");
    auto raw=forced(1,1);raw.arrows[0].reversible=false;
    SpecialMechanismConfig explicit_config;explicit_config.reversible_ids={10};explicit_config.reverse_budget=1;
    explicit_config.restricted_exits=true;explicit_config.exits=raw.exits;
    const auto configured=LevelGenerator::configure_specials(raw,explicit_config);
    solved_cost(GameState(configured),1);
}
}
int main(int argc,char**argv){try{
    if(argc!=2)throw std::runtime_error("Expected test name");std::string n=argv[1];
    if(n=="optimal")optimal();else if(n=="budgets")budgets();else if(n=="limits")limits();
    else if(n=="canonical")canonical();else if(n=="mechanisms")mechanisms();else if(n=="hints")hints();
    else if(n=="composite")composite();else throw std::runtime_error("Unknown test");
    std::cout<<n<<" passed\n";return 0;
}catch(const std::exception&e){std::cerr<<"FAIL: "<<e.what()<<'\n';return 1;}}
