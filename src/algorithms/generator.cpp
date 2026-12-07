#include "algorithms/generator.h"
#include "algorithms/trace.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <limits>
#include <random>
#include <utility>
#include <stdexcept>

namespace unweave {
LevelDefinition LevelGenerator::configure_specials(LevelDefinition level, const SpecialMechanismConfig& config) {
    auto find = [&](int id) -> ArrowDefinition& {
        for (auto& a : level.arrows) if (a.id == id) return a;
        throw std::invalid_argument("Unknown special-mechanism arrow ID");
    };
    for (int id : config.reversible_ids) find(id).reversible = true;
    for (int id : config.initially_reversed_ids) {
        auto& a = find(id); a.reversible = true; a.initially_reversed = true;
    }
    for (const auto& lock : config.locks) find(lock.arrow_id).key_ids = lock.key_ids;
    int group = 0;
    if (!config.symbiosis_groups.empty())
        for (const auto& a : level.arrows) if (a.symbiosis_group)
            throw std::invalid_argument("Configure groups on an ungrouped base level");
    for (const auto& members : config.symbiosis_groups) {
        if (members.size() < 2) throw std::invalid_argument("Symbiosis needs at least two members");
        ++group;
        for (int id : members) {
            auto& a = find(id);
            if (a.symbiosis_group) throw std::invalid_argument("Duplicate symbiosis membership");
            a.symbiosis_group = group;
        }
    }
    level.rules.restricted_exits = config.restricted_exits;
    level.rules.reverse_budget = config.reverse_budget; level.exits = config.exits;
    validate_level(level);
    if (Solver::solve(GameState(level)).status != SolveStatus::SOLVED)
        throw std::invalid_argument("Special configuration has no validated solution within solver limits");
    return level;
}
namespace {
// Explicit mapping avoids implementation-defined standard distribution/shuffle algorithms.
std::size_t pick(std::mt19937& rng, std::size_t count) {
    return static_cast<std::size_t>(rng()) % count;
}
struct WalkFrame { std::array<int, 6> directions; std::size_t next = 0; };
const std::array<Point3D, 6> offsets{{{1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}, {0,0,1}, {0,0,-1}}};
std::vector<Point3D> walk(const SpatialGrid& grid, std::size_t length,
                         const GenerationConfig& config, std::mt19937& rng, GenerationResult& stats) {
    const auto size = grid.dimensions();
    Point3D start{static_cast<int>(pick(rng, size.x)), static_cast<int>(pick(rng, size.y)),
                  static_cast<int>(pick(rng, size.z))};
    if (grid.occupant(start) != 0) return {};
    std::vector<Point3D> path{start};
    auto frame = [&]() {
        WalkFrame f{{0,1,2,3,4,5}, 0};
        for (std::size_t i = 6; i > 1; --i) std::swap(f.directions[i-1], f.directions[pick(rng, i)]);
        if (path.size() > 1) {
            const bool prefer_turn = static_cast<double>(rng()) / 4294967296.0 < config.turn_probability;
            const auto a = path[path.size()-2], b = path.back();
            const Point3D delta{b.x-a.x, b.y-a.y, b.z-a.z};
            for (std::size_t i = 0; i < 6; ++i)
                if (offsets[f.directions[i]] == delta) {
                    // Randomized DFS tries the preferred kind first, with fallback/backtracking.
                    if (prefer_turn) {
                        const int straight = f.directions[i];
                        for (std::size_t j = i; j < 5; ++j) f.directions[j] = f.directions[j+1];
                        f.directions[5] = straight;
                    } else std::swap(f.directions[0], f.directions[i]);
                    break;
                }
        }
        return f;
    };
    std::vector<WalkFrame> stack{frame()};
    std::size_t nodes = 0;
    while (!path.empty() && nodes < config.max_walk_nodes) {
        if (path.size() == length) return path;
        auto& current = stack.back();
        if (current.next == 6) {
            stack.pop_back(); path.pop_back(); ++stats.backtracks; continue;
        }
        const auto delta = offsets[current.directions[current.next++]];
        const auto p = path.back();
        Point3D next{p.x+delta.x, p.y+delta.y, p.z+delta.z};
        ++nodes; ++stats.walk_nodes;
        if (!grid.contains(next) || grid.occupant(next) != 0 ||
            std::find(path.begin(), path.end(), next) != path.end()) continue;
        path.push_back(next); stack.push_back(frame());
    }
    if (path.size() == length) return path;
    return {};
}
}
GenerationResult LevelGenerator::generate(const GenerationConfig& config, std::uint32_t seed) {
    const auto started = std::chrono::steady_clock::now();
    GenerationResult result; result.config = config; result.seed = seed;
    auto finish = [&](GenerationStatus status, const char* message) {
        result.status = status; result.message = message;
        result.elapsed_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now()-started).count();
        return result;
    };
    const auto d = config.dimensions;
    if (d.x <= 0 || d.y <= 0 || d.z <= 0 || !std::isfinite(config.target_fill) ||
        config.target_fill <= 0 || config.target_fill > 1 || !std::isfinite(config.turn_probability) ||
        config.turn_probability < 0 || config.turn_probability > 1 || config.min_length < 2 ||
        config.max_length < config.min_length || config.max_walk_nodes == 0)
        return finish(GenerationStatus::InvalidConfig, "Invalid dimensions, fill, length, probability or walk budget");
    // Keep volume and arrow IDs representable; allocation failure remains a standard exception.
    std::size_t volume = 1;
    for (int extent : {d.x, d.y, d.z}) {
        if (volume > static_cast<std::size_t>(std::numeric_limits<int>::max()) / extent)
            return finish(GenerationStatus::InvalidConfig, "Map volume exceeds generator ID capacity");
        volume *= extent;
    }
    if (config.max_length > volume) return finish(GenerationStatus::InvalidConfig, "Arrow length exceeds map volume");
    SpatialGrid grid(d);
    LevelDefinition level; level.dimensions = d;
    std::mt19937 rng(seed);
    const auto target = static_cast<std::size_t>(std::ceil(config.target_fill * static_cast<double>(volume)));
    std::size_t occupied = 0;
    while (occupied < target && result.attempts < config.max_attempts) {
        ++result.attempts;
        if(active_trace && active_trace->accepting()){AlgorithmEvent e;e.kind=TraceKind::GenerationAttempt;e.attempt=result.attempts;active_trace->append(std::move(e));}
        const auto length = config.min_length + pick(rng, config.max_length-config.min_length+1);
        auto path = walk(grid, length, config, rng, result);
        if (path.empty()) { ++result.path_rejections; continue; }
        ArrowDefinition candidate;
        candidate.id = static_cast<int>(level.arrows.size()+1); candidate.path = std::move(path);
        level.arrows.push_back(candidate);
        if (!MovementEngine::simulate(GameState(level), candidate.id).success) {
            level.arrows.pop_back(); ++result.motion_rejections; continue;
        }
        grid.place(candidate); occupied += candidate.path.size();
        if(active_trace && active_trace->accepting()){AlgorithmEvent e;e.kind=TraceKind::GenerationAccepted;e.attempt=result.attempts;e.arrow_id=candidate.id;e.generated=level.arrows;active_trace->append(std::move(e));}
    }
    if (occupied < target) return finish(GenerationStatus::AttemptLimit, "Target fill not reached within attempt budget");
    std::vector<int> reference;
    for (auto it = level.arrows.rbegin(); it != level.arrows.rend(); ++it) reference.push_back(it->id);
    const GameState state(level);
    if (!verify_solution(state, reference))
        return finish(GenerationStatus::VerificationFailure, "Reverse insertion reference failed real movement validation");
    result.difficulty = DifficultyEvaluator::evaluate(state);
    result.reference_solution = std::move(reference); result.level = std::move(level);
    for (int id : result.reference_solution) result.reference_actions.push_back({ActionKind::Extract, id});
    result.minimum_reversals = 0; result.optimality_proven = true;
    return finish(GenerationStatus::Success, "Verified ordinary level generated");
}
}
