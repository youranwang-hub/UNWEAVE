#include "algorithms/generator.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
using namespace unweave;
namespace {
void check(bool b, const char* message) { if (!b) throw std::runtime_error(message); }
template<class F> void rejects(F f) {
    try { f(); } catch (const std::invalid_argument&) { return; }
    throw std::runtime_error("Expected invalid_argument");
}
ArrowDefinition a(int id, std::vector<Point3D> path, int group = 0) {
    ArrowDefinition result; result.id=id; result.path=std::move(path);
    if (group) result.symbiosis_group=group;
    return result;
}
LevelDefinition level(Point3D dimensions, std::vector<ArrowDefinition> arrows) {
    LevelDefinition l; l.dimensions=dimensions; l.arrows=std::move(arrows); return l;
}
void same(const GameState& x, const GameState& y) {
    check(x.grid().cells()==y.grid().cells() && x.reverse_remaining()==y.reverse_remaining() &&
          x.undo_remaining()==y.undo_remaining(), "State or resources changed on failed transaction");
    for (std::size_t i=0;i<x.arrows().size();++i)
        check(x.arrows()[i].removed==y.arrows()[i].removed && x.arrows()[i].reversed==y.arrows()[i].reversed &&
              x.level().arrows[i].path==y.level().arrows[i].path, "Flags or geometry changed");
    check(x.consistent(), "State inconsistent");
}
void reverse() {
    auto l=level({4,3,1}, {a(1,{{1,0,0},{0,0,0},{0,1,0}})});
    l.arrows[0].reversible=true; l.rules.reverse_budget=2; l.rules.undo_budget=2;
    GameState s(l); const auto geometry=s.grid().cells();
    s.reverse_arrow(1);
    auto r=MovementEngine::simulate(s,1);
    check(r.success && r.trajectory[0].front()==Point3D{0,1,0} &&
          r.trajectory[1].front()==Point3D{0,2,0}, "Reversed head/direction");
    check(s.reverse_remaining()==1 && s.grid().cells()==geometry && !s.arrow(1).removed,
          "Reverse is flag-only and does not extract");
    s.undo_reverse(); check(!s.arrow(1).reversed && s.reverse_remaining()==2 && s.undo_remaining()==1,
                           "Undo reverse refunds budget and consumes undo");
    s.reverse_arrow(1); s.reverse_arrow(1);
    auto before=s; rejects([&]{s.reverse_arrow(1);}); same(s,before);
    s.undo_reverse(); before=s; rejects([&]{s.undo_reverse();}); same(s,before);
    check(s.level().arrows[0].path==l.arrows[0].path, "Original path immutable");
    s.remove_arrow(1); rejects([&]{s.reverse_arrow(1);});
    GameState ordinary(level({2,1,1},{a(1,{{1,0,0},{0,0,0}})}));
    rejects([&]{ordinary.reverse_arrow(1);});
    auto dependency=level({4,2,1},{a(1,{{1,0,0},{0,0,0}}),a(2,{{3,0,0},{3,1,0}})});
    dependency.arrows[0].reversible=true; dependency.rules.reverse_budget=1;
    GameState changing(dependency);
    check(DependencyGraph::build(changing).indegrees()[0]==1,"Initial physical dependency");
    changing.reverse_arrow(1);
    check(DependencyGraph::build(changing).indegrees()[0]==0,"Dependencies rebuilt after reverse");
}
void locks() {
    auto l=level({4,2,1},{a(1,{{1,0,0},{0,0,0}}),a(2,{{3,1,0},{2,1,0}})});
    l.arrows[0].key_ids={2}; GameState s(l); const auto before=s;
    auto r=MovementEngine::extract(s,1);
    check(r.failure==SimulationFailure::Locked && r.blocking_arrow==2, "Locked until key removed"); same(s,before);
    auto g=DependencyGraph::build(s);
    check(g.edges().size()==1 && g.edges()[0].kind==DependencyKind::Logical &&
          g.edges()[0].prerequisite==2 && g.edges()[0].dependent==1, "Logical dependency direction");
    check(TopologicalSolver::solve(s).status==TopologicalStatus::Solved, "Lock topological solve");
    check(MovementEngine::extract(s,2).success && MovementEngine::extract(s,1).success, "Key unlock");
    l.arrows[1].key_ids={1};
    check(TopologicalSolver::solve(GameState(l)).status==TopologicalStatus::Cycle, "Logical cycle");
    l=level({5,2,1},{a(1,{{1,0,0},{0,0,0}}),a(2,{{3,0,0},{3,1,0}})});
    l.arrows[0].key_ids={2};
    const auto both=DependencyGraph::build(GameState(l));
    check(both.edges().size()==2 && both.indegrees()[0]==1,
          "Physical and logical labels retained with a single indegree");
}
void group() {
    auto l=level({6,2,1},{a(1,{{5,0,0},{4,0,0}},7),a(2,{{1,1,0},{0,1,0}},7)});
    GameState s(l); const auto before=s;
    auto r=MovementEngine::simulate(s,2); same(s,before);
    check(r.success && r.removed_arrows==std::vector<int>({1,2}) && r.steps==6, "Whole group selected");
    check(r.member_trajectories[0].frames.size()==3 && r.member_trajectories[1].frames.size()==7,
          "Completed member stops while other continues");
    const auto g=DependencyGraph::build(s);
    check(g.ids().size()==1 && g.groups()[0]==std::vector<int>({1,2}), "Group supernode");
    check(TopologicalSolver::solve(s).order==std::vector<int>{1}, "One operation per group");
    check(verify_solution(s,{2}), "Any member selects group in reference replay");
    check(MovementEngine::extract(s,2).success && s.arrow(1).removed && s.arrow(2).removed && s.consistent(),
          "Atomic group commit");
    // The following member may enter another member's simultaneously freed tail.
    l=level({5,1,1},{a(1,{{1,0,0},{0,0,0}},1),a(2,{{3,0,0},{2,0,0}},1)});
    check(MovementEngine::simulate(GameState(l),1).success, "Cross-member tail release allowed");
}
void conflicts() {
    check(CollisionDetector::swept_conflict({-2,0,0},{-1,0,0},{-1,0,0},{-2,0,0}),
          "Outside-map opposite segment exchange");
    check(CollisionDetector::swept_conflict({-1,-2,0},{-1,-1,0},{-2,-1,0},{-1,-1,0}),
          "Outside-map perpendicular destination crossing");
    check(!CollisionDetector::swept_conflict({-3,0,0},{-2,0,0},{-2,0,0},{-1,0,0}),
          "Following released tail is not a segment exchange");
    // Opposing heads; destination exchange and body collision are both forbidden.
    auto l=level({4,1,1},{a(1,{{1,0,0},{0,0,0}},1),a(2,{{2,0,0},{3,0,0}},1)});
    GameState s(l); auto before=s;
    auto r=MovementEngine::extract(s,1);
    check(r.failure==SimulationFailure::GroupConflict && r.removed_arrows.empty(), "Opposing exchange"); same(s,before);
    check(TopologicalSolver::solve(s).status==TopologicalStatus::ConstraintFailure,
          "Group conflict remains an independent graph constraint");
    // First head targets the other member's still-occupied head.
    l=level({3,3,1},{a(1,{{1,1,0},{0,1,0}},1),a(2,{{2,1,0},{2,0,0}},1)});
    s=GameState(l); before=s; r=MovementEngine::extract(s,1);
    check(r.failure==SimulationFailure::GroupConflict, "Still-occupied group body"); same(s,before);
    l=level({4,4,1},{a(1,{{1,2,0},{0,2,0}},1),a(2,{{2,1,0},{2,0,0}},1)});
    s=GameState(l); before=s; r=MovementEngine::extract(s,1);
    check(r.failure==SimulationFailure::GroupConflict && r.collision_position==Point3D{2,2,0}, "Crossing destinations"); same(s,before);
    // One member can move initially, but another is blocked externally.
    l=level({6,3,1},{a(1,{{5,0,0},{4,0,0}},1),a(2,{{1,2,0},{0,2,0}},1),a(3,{{4,2,0},{4,1,0}})});
    s=GameState(l); before=s; r=MovementEngine::extract(s,1);
    check(r.failure==SimulationFailure::ExternalCollision && r.steps==2 &&
          r.member_trajectories[0].frames.size()==3, "Group failure after a member completed"); same(s,before);
    const auto g=DependencyGraph::build(s);
    check(g.ids().size()==2 && g.indegrees()[0]==1, "Blocker to supernode");
}
void exits() {
    auto l=level({2,2,1},{a(1,{{1,0,0},{0,0,0},{0,1,0},{1,1,0}})});
    l.rules.restricted_exits=true;
    l.exits={{{1,0,0},Direction::PositiveX}};
    GameState s(l); const auto before=s;
    auto r=MovementEngine::extract(s,1);
    check(r.success, "Bent body follows head through same exit");
    l.exits={{{1,0,0},Direction::NegativeY}};
    s=GameState(l); auto blocked=s; r=MovementEngine::extract(s,1);
    check(r.failure==SimulationFailure::ClosedBoundary, "Matching cell with wrong face rejected"); same(s,blocked);
    l.exits.clear(); s=GameState(l); blocked=s;
    check(MovementEngine::extract(s,1).failure==SimulationFailure::ClosedBoundary, "Closed boundary"); same(s,blocked);
    check(DependencyGraph::build(s).constraints()[0].reason==SimulationFailure::ClosedBoundary,
          "Exit failure independent constraint");
    // Check each of six outward directions.
    for (auto d : {Direction::PositiveX,Direction::NegativeX,Direction::PositiveY,
                   Direction::NegativeY,Direction::PositiveZ,Direction::NegativeZ}) {
        const auto v=direction_vector(d);
        auto face=level({3,3,3},{a(1,{{1+v.x,1+v.y,1+v.z},{1,1,1}})});
        face.rules.restricted_exits=true; face.exits={{{1+v.x,1+v.y,1+v.z},d}};
        check(MovementEngine::simulate(GameState(face),1).success,"Six exit faces");
    }
    (void)before;
}
void combined() {
    auto l=level({4,3,1},{a(1,{{1,0,0},{0,0,0}},9),a(2,{{1,2,0},{0,2,0}},9),a(3,{{3,1,0},{2,1,0}})});
    l.arrows[0].reversible=true; l.arrows[0].key_ids={3}; l.rules.reverse_budget=1;
    l.rules.restricted_exits=true;
    l.exits={{{0,0,0},Direction::NegativeX},{{3,2,0},Direction::PositiveX},{{3,1,0},Direction::PositiveX}};
    GameState s(l); s.reverse_arrow(1); const auto before=s;
    check(MovementEngine::extract(s,2).failure==SimulationFailure::Locked,"Group all keys checked"); same(s,before);
    check(MovementEngine::extract(s,3).success,"Key through permitted exit");
    check(MovementEngine::extract(s,2).success && s.arrow(1).removed && s.arrow(2).removed && s.consistent(),
          "Reverse plus lock plus symbiosis plus restricted exits");
    // Internal key cannot be supplied by simultaneous group removal.
    l.rules.restricted_exits=false; l.arrows[0].key_ids={2};
    auto invalid=GameState(l);
    check(TopologicalSolver::solve(invalid).status==TopologicalStatus::ConstraintFailure,"Internal group lock infeasible");
}
void configuration() {
    auto l=level({4,2,1},{a(1,{{1,0,0},{0,0,0}}),a(2,{{1,1,0},{0,1,0}})});
    SpecialMechanismConfig c; c.reversible_ids={1}; c.symbiosis_groups={{1,2}};
    c.restricted_exits=true; c.exits={{{3,0,0},Direction::PositiveX},{{3,1,0},Direction::PositiveX}};
    auto configured=LevelGenerator::configure_specials(l,c);
    check(verify_solution(GameState(configured),{1}),"Configured specials validated");
    c.exits.clear(); rejects([&]{LevelGenerator::configure_specials(l,c);});
    c={}; c.reversible_ids={99}; rejects([&]{LevelGenerator::configure_specials(l,c);});
    c={}; c.initially_reversed_ids={1};
    configured=LevelGenerator::configure_specials(l,c);
    check(GameState(configured).arrow(1).reversed && configured.arrows[0].path==l.arrows[0].path,
          "Explicit initial reverse configuration validated without geometry mutation");
}
}
int main(int argc,char** argv) {
    try {
        if(argc!=2) throw std::runtime_error("Expected test name");
        std::string n=argv[1];
        if(n=="reverse")reverse(); else if(n=="locks")locks(); else if(n=="group")group();
        else if(n=="conflicts")conflicts(); else if(n=="exits")exits(); else if(n=="combined")combined();
        else if(n=="configuration")configuration(); else throw std::runtime_error("Unknown test");
        std::cout<<n<<" passed\n"; return 0;
    } catch(const std::exception& e) { std::cerr<<"FAIL: "<<e.what()<<'\n'; return 1; }
}
