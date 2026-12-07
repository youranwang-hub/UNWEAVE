#include "algorithms/generator.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

using namespace unweave;
namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
ArrowDefinition arrow(int id, std::vector<Point3D> path) {
    ArrowDefinition a; a.id = id; a.path = std::move(path); return a;
}
GameState make(Point3D dimensions, std::vector<ArrowDefinition> arrows) {
    LevelDefinition level; level.dimensions = dimensions; level.arrows = std::move(arrows);
    return GameState(level);
}
void graph() {
    DependencyGraph g({7, 42, 99, 100});
    g.add_edge(7, 42); g.add_edge(7, 42); g.add_edge(42, 99); g.add_edge(7, 99);
    check(g.indegrees() == std::vector<std::size_t>{0, 1, 2, 0}, "Deduplicated indegrees");
    const auto order = g.sort();
    check(order.acyclic && order.longest_chain == 3 && order.order.size() == 4, "DAG sorting");
    auto position = [&](int id) { return std::find(order.order.begin(), order.order.end(), id); };
    check(position(7) < position(42) && position(42) < position(99), "Prerequisite direction");
    g.add_edge(99, 7);
    check(!g.sort().acyclic && !g.sort().longest_chain, "Cycle must have no longest chain");
    check(DependencyGraph({}).sort().longest_chain == 0, "Empty DAG");
    DependencyGraph self({1}); self.add_edge(1, 1);
    check(!self.sort().acyclic, "Self-loop cycle");
    bool rejected = false;
    try { DependencyGraph invalid({1, 1}); } catch (const std::invalid_argument&) { rejected = true; }
    check(rejected, "Invalid graph IDs rejected");
}
void dependencies() {
    auto state = make({8, 2, 1}, {
        arrow(7, {{1,0,0}, {0,0,0}}),
        arrow(42, {{3,0,0}, {3,1,0}, {4,1,0}, {4,0,0}}),
        arrow(99, {{5,0,0}, {5,1,0}})});
    const auto before = state.grid().cells();
    const auto g = DependencyGraph::build(state);
    check(g.constraints().empty() && g.indegrees() == std::vector<std::size_t>{2,0,0},
          "Must collect both blockers beyond first collision, deduplicating same arrow cells");
    check(g.adjacency()[1] == std::vector<std::size_t>{0} &&
          g.adjacency()[2] == std::vector<std::size_t>{0}, "Blocker to dependent edges");
    const auto solved = TopologicalSolver::solve(state);
    check(solved.status == TopologicalStatus::Solved && verify_solution(state, solved.order), "Real replay");
    check(!verify_solution(state, {7,42,99}) && !verify_solution(state, {42,42,99,7}) &&
          !verify_solution(state, {42,99}), "Invalid references rejected");
    check(state.grid().cells() == before && state.consistent(), "Analysis must not mutate input");
    const auto metrics = DifficultyEvaluator::evaluate(state);
    check(metrics.volume == 16 && metrics.arrow_count == 3 && metrics.dependency_edges == 2 &&
          metrics.longest_chain == 2 && std::abs(metrics.fill_ratio-0.5) < 1e-12 &&
          std::abs(metrics.average_length-8.0/3) < 1e-12 &&
          std::abs(metrics.average_turns-2.0/3) < 1e-12 &&
          std::abs(metrics.initially_removable_ratio-2.0/3) < 1e-12, "Difficulty metrics");
    state.remove_arrow(42);
    check(DependencyGraph::build(state).ids() == std::vector<int>{7,99}, "Ignore removed arrows");
    auto cycle = make({5,1,1}, {arrow(1, {{1,0,0},{0,0,0}}), arrow(2, {{3,0,0},{4,0,0}})});
    check(TopologicalSolver::solve(cycle).status == TopologicalStatus::Cycle, "Physical cycle");
    check(!DifficultyEvaluator::evaluate(cycle).longest_chain, "Cyclic difficulty has no longest chain");
}
void actual_constraints() {
    auto state = make({5,3,2}, {arrow(1, {{1,0,0},{0,0,0},{0,1,0},{1,1,0},{2,1,0},
                                         {3,1,0},{3,0,0},{4,0,0},{4,1,0}}),
                               arrow(2, {{2,0,0},{2,0,1}})});
    const auto g = DependencyGraph::build(state);
    check(g.indegrees()[0] == 1 && !g.constraints().empty() &&
          g.constraints()[0].arrow_id == 1 && g.constraints()[0].reason == SimulationFailure::SelfCollision,
          "Self-collision behind external blocker must be an independent constraint");
    check(TopologicalSolver::solve(state).status == TopologicalStatus::ConstraintFailure,
          "Self-collision must prevent topological solution");
    LevelDefinition special; special.dimensions = {2,1,1};
    special.arrows = {arrow(1, {{1,0,0},{0,0,0}})}; special.rules.restricted_exits = true;
    check(TopologicalSolver::solve(GameState(special)).status == TopologicalStatus::ConstraintFailure,
          "Unsupported boundary cannot be treated as free exit");
}
void same_level(const GenerationResult& a, const GenerationResult& b) {
    check(a.status == b.status && a.attempts == b.attempts && a.walk_nodes == b.walk_nodes &&
          a.backtracks == b.backtracks && a.path_rejections == b.path_rejections &&
          a.motion_rejections == b.motion_rejections && a.reference_solution == b.reference_solution,
          "Deterministic generation metadata");
    check(a.level.has_value() == b.level.has_value(), "Deterministic success");
    if (a.level) {
        check(a.level->arrows.size() == b.level->arrows.size(), "Deterministic arrow count");
        for (std::size_t i = 0; i < a.level->arrows.size(); ++i)
            check(a.level->arrows[i].path == b.level->arrows[i].path &&
                  a.level->arrows[i].id == b.level->arrows[i].id, "Deterministic geometry");
    }
}
void generation() {
    GenerationConfig config;
    const auto result = LevelGenerator::generate(config, 123);
    check(result.status == GenerationStatus::Success && result.level &&
          result.difficulty.fill_ratio >= config.target_fill, "Verified target-fill generation");
    validate_level(*result.level);
    check(verify_solution(GameState(*result.level), result.reference_solution), "Generator reference replay");
    check(TopologicalSolver::solve(GameState(*result.level)).status == TopologicalStatus::Solved,
          "Generated graph solvable");
    same_level(result, LevelGenerator::generate(config, 123));
    for (int kind = 0; kind < 7; ++kind) {
        auto bad = config;
        if (kind == 0) bad.dimensions.x = 0;
        if (kind == 1) bad.target_fill = std::numeric_limits<double>::quiet_NaN();
        if (kind == 2) bad.target_fill = 1.1;
        if (kind == 3) bad.min_length = 1;
        if (kind == 4) bad.max_length = 1;
        if (kind == 5) bad.turn_probability = -0.1;
        if (kind == 6) bad.max_walk_nodes = 0;
        const auto failure = LevelGenerator::generate(bad, 0);
        check(failure.status == GenerationStatus::InvalidConfig && !failure.level &&
              failure.reference_solution.empty(), "Invalid parameters must not publish a level");
    }
    config.max_attempts = 0;
    const auto limited = LevelGenerator::generate(config, 0);
    check(limited.status == GenerationStatus::AttemptLimit && limited.attempts == 0 && !limited.level,
          "Attempt budget termination");
    config = {}; config.max_walk_nodes = 1; config.min_length = config.max_length = 6; config.max_attempts = 4;
    const auto walk_limited = LevelGenerator::generate(config, 0);
    check(walk_limited.status == GenerationStatus::AttemptLimit && walk_limited.walk_nodes <= 4 &&
          !walk_limited.level, "Walk node budget termination");
}
void batch() {
    for (int profile = 0; profile < 2; ++profile) {
        GenerationConfig config;
        if (profile == 1) {
            config.dimensions = {1,1,3}; config.min_length = config.max_length = 2;
            config.target_fill = 1; config.max_attempts = 30;
        }
        const int count = profile == 0 ? 100 : 20;
        int success = 0, attempts_exhausted = 0;
        double total_ms = 0;
        std::size_t path_rejections = 0, motion_rejections = 0, backtracks = 0;
        for (int seed = 0; seed < count; ++seed) {
            const auto r = LevelGenerator::generate(config, static_cast<std::uint32_t>(seed));
            total_ms += r.elapsed_ms; path_rejections += r.path_rejections;
            motion_rejections += r.motion_rejections; backtracks += r.backtracks;
            if (r.status == GenerationStatus::Success) {
                ++success; check(r.level.has_value(), "Success needs level");
                validate_level(*r.level);
                for (const auto& a : r.level->arrows)
                    check(a.path.size() >= config.min_length && a.path.size() <= config.max_length,
                          "Generated length range");
                check(verify_solution(GameState(*r.level), r.reference_solution), "Batch real reference replay");
                check(TopologicalSolver::solve(GameState(*r.level)).status == TopologicalStatus::Solved,
                      "Batch topological replay");
            } else {
                check(r.status == GenerationStatus::AttemptLimit && !r.level && r.reference_solution.empty(),
                      "Unexpected batch failure or exposed partial level");
                ++attempts_exhausted;
            }
            same_level(r, LevelGenerator::generate(config, static_cast<std::uint32_t>(seed)));
        }
        std::cout << "profile=" << (profile == 0 ? "ordinary_4x4x4_fill_0.35" : "impossible_1x1x3_length2_fill1")
                  << " seeds=" << count << " success=" << success << " rate=" << 100.0*success/count
                  << "% attempt_limit=" << attempts_exhausted << " generation_ms=" << total_ms
                  << " path_rejections=" << path_rejections << " motion_rejections=" << motion_rejections
                  << " backtracks=" << backtracks << '\n';
        if (profile == 0) check(success > 0, "Batch must exercise successful generation");
        else check(success == 0 && attempts_exhausted == count, "Impossible packing must fail safely");
    }
}
}
int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::runtime_error("Expected a test name");
        const std::string name = argv[1];
        if (name == "graph") graph(); else if (name == "dependencies") dependencies();
        else if (name == "constraints") actual_constraints(); else if (name == "generation") generation();
        else if (name == "batch") batch(); else throw std::runtime_error("Unknown test");
        std::cout << name << " passed\n"; return 0;
    } catch (const std::exception& error) { std::cerr << "FAIL: " << error.what() << '\n'; return 1; }
}
