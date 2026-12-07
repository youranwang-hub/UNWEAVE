#include "algorithms/solver.h"
#include "algorithms/trace.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <stdexcept>
#include <unordered_map>

namespace unweave {
std::size_t SearchStateHash::operator()(SearchState state) const noexcept {
    auto mix = [](std::uint64_t x) {
        x ^= x >> 30; x *= 0xbf58476d1ce4e5b9ULL;
        x ^= x >> 27; x *= 0x94d049bb133111ebULL; return x ^ (x >> 31);
    };
    return static_cast<std::size_t>(mix(state.removed_mask) ^ (mix(state.reversed_mask) << 1));
}
bool apply_action(GameState& state, SolverAction action) {
    try {
        if (action.kind == ActionKind::Reverse) { state.reverse_arrow(action.arrow_id); return true; }
        if (action.kind == ActionKind::Extract) return MovementEngine::extract(state, action.arrow_id).success;
        return false;
    } catch (const std::invalid_argument&) { return false;
    } catch (const std::out_of_range&) { return false; }
}
bool replay_solution(GameState state, const std::vector<SolverAction>& actions) {
    for (auto action : actions) if (!apply_action(state, action)) return false;
    return std::all_of(state.arrows().begin(), state.arrows().end(), [](const auto& a) { return a.removed; });
}
SolveResult StateSearchSolver::solve(const GameState& initial, const SearchLimits& limits) {
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    SolveResult result;
    auto elapsed = [&] { return std::chrono::duration<double, std::milli>(Clock::now()-start).count(); };
    auto finish = [&](SolveStatus status, const char* message) {
        result.status = status; result.message = message; result.elapsed_ms = elapsed(); return result;
    };
    const auto& definitions = initial.level().arrows;
    const auto count = definitions.size();
    if (count > 64 || count > limits.max_arrows || !std::isfinite(limits.max_ms) || limits.max_ms < 0)
        return finish(SolveStatus::TIMEOUT, "Search applicability limit");
    SearchState root;
    for (std::size_t i = 0; i < count; ++i) {
        if (initial.arrows()[i].removed) root.removed_mask |= std::uint64_t{1} << i;
        if (initial.arrows()[i].reversed) root.reversed_mask |= std::uint64_t{1} << i;
    }
    root = root.normalized();
    const auto full = count == 64 ? ~std::uint64_t{0} : (std::uint64_t{1} << count)-1;
    if (root.removed_mask == full) {
        result.minimum_reversals = 0; return finish(SolveStatus::SOLVED, "Already complete");
    }
    if (limits.max_nodes == 0 || elapsed() >= limits.max_ms)
        return finish(SolveStatus::TIMEOUT, "Search node or time limit");
    struct Node { int distance; SearchState parent; SolverAction action; bool has_parent; };
    struct Queued { SearchState state; int distance; };
    std::unordered_map<SearchState, Node, SearchStateHash> nodes;
    nodes.emplace(root, Node{0, {}, {}, false});
    std::deque<Queued> queue{{root, 0}};
    result.visited_nodes = 1; result.peak_queue = 1;
    auto trace_queue=[&](TraceKind kind,SearchState key,int distance,SolverAction action){if(active_trace && active_trace->accepting()){AlgorithmEvent e;e.kind=kind;e.arrow_id=action.arrow_id;e.action=static_cast<int>(action.kind);e.cost=distance;e.state={key.removed_mask,key.reversed_mask,distance};e.visited=nodes.size();e.queue_size=queue.size();for(const auto& q:queue){if(e.queue.size()>=active_trace->max_queue)break;e.queue.push_back({q.state.removed_mask,q.state.reversed_mask,q.distance});}active_trace->append(std::move(e));}};
    auto materialize = [&](SearchState key, int distance) {
        auto state = initial;
        state.reverse_history_.clear();
        state.reverse_remaining_ = initial.reverse_remaining()-distance;
        for (std::size_t i = 0; i < count; ++i) {
            const auto bit = std::uint64_t{1} << i;
            if ((key.removed_mask & bit) && !state.states_[i].removed) state.remove_arrow(definitions[i].id);
            state.states_[i].reversed = (key.reversed_mask & bit) != 0;
        }
        return state;
    };
    while (!queue.empty()) {
        if (elapsed() >= limits.max_ms) return finish(SolveStatus::TIMEOUT, "Search time limit");
        const auto current = queue.front(); queue.pop_front();
        if (nodes.at(current.state).distance != current.distance) continue;
        ++result.expanded_nodes;
        trace_queue(TraceKind::SearchPop,current.state,current.distance,{});
        if (current.state.removed_mask == full) {
            auto key = current.state;
            while (nodes.at(key).has_parent) {
                const auto node = nodes.at(key); result.actions.push_back(node.action); key = node.parent;
            }
            std::reverse(result.actions.begin(), result.actions.end());
            if (!replay_solution(initial, result.actions)) {
                result.actions.clear(); return finish(SolveStatus::TIMEOUT, "Solution replay failed");
            }
            if (elapsed() >= limits.max_ms) {
                result.actions.clear(); return finish(SolveStatus::TIMEOUT, "Search time limit during verification");
            }
            result.minimum_reversals = current.distance;
            return finish(SolveStatus::SOLVED, "Minimum reverse cost proven by 0-1 BFS");
        }
        const auto state = materialize(current.state, current.distance);
        auto relax = [&](SearchState next, int weight, SolverAction action) {
            next = next.normalized();
            const int distance = current.distance+weight;
            const auto found = nodes.find(next);
            if (found != nodes.end() && found->second.distance <= distance) return true;
            if (found == nodes.end() && nodes.size() >= limits.max_nodes) return false;
            nodes.insert_or_assign(next, Node{distance, current.state, action, true});
            if (weight == 0) queue.push_front({next, distance}); else queue.push_back({next, distance});
            trace_queue(TraceKind::SearchRelax,next,distance,action);
            result.visited_nodes = nodes.size(); result.peak_queue = std::max(result.peak_queue, queue.size());
            return true;
        };
        for (std::size_t i = 0; i < count; ++i) {
            if (elapsed() >= limits.max_ms) return finish(SolveStatus::TIMEOUT, "Search time limit");
            if (state.arrows()[i].removed) continue;
            const int id = definitions[i].id;
            const auto members = MovementEngine::members(state, id);
            if (members.front() == id) {
                const auto extraction = MovementEngine::simulate(state, id);
                if (extraction.failure == SimulationFailure::CoordinateOverflow)
                    return finish(SolveStatus::TIMEOUT, "Coordinate representation limit");
                if (extraction.success) {
                    auto next = current.state;
                    for (int removed : extraction.removed_arrows)
                        for (std::size_t j = 0; j < count; ++j) if (definitions[j].id == removed)
                            next.removed_mask |= std::uint64_t{1} << j;
                    if (!relax(next, 0, {ActionKind::Extract, id}))
                        return finish(SolveStatus::TIMEOUT, "Search node limit");
                }
            }
            if (definitions[i].reversible && state.reverse_remaining() > 0) {
                auto reversed = state; reversed.reverse_arrow(id); // Real resource and rule validation.
                auto next = current.state; next.reversed_mask ^= std::uint64_t{1} << i;
                if (!relax(next, 1, {ActionKind::Reverse, id}))
                    return finish(SolveStatus::TIMEOUT, "Search node limit");
            }
        }
    }
    return finish(SolveStatus::UNSOLVABLE, "Complete search exhausted within remaining reverse budget");
}
SolveResult Solver::solve(const GameState& state, const SearchLimits& limits) {
    const auto& defs = state.level().arrows;
    for (std::size_t i = 0; i < defs.size(); ++i)
        if (!state.arrows()[i].removed && defs[i].reversible) return StateSearchSolver::solve(state, limits);
    const auto start = std::chrono::steady_clock::now();
    if (!std::isfinite(limits.max_ms) || limits.max_ms <= 0) {
        SolveResult limited; limited.message = "Solver time limit"; return limited;
    }
    const auto topology = TopologicalSolver::solve(state);
    SolveResult result; result.used_topology = true;
    result.elapsed_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now()-start).count();
    if (result.elapsed_ms >= limits.max_ms) {
        result.message = "Topology verification time limit"; return result;
    }
    if (topology.status == TopologicalStatus::Solved) {
        result.status = SolveStatus::SOLVED; result.minimum_reversals = 0;
        for (int id : topology.order) result.actions.push_back({ActionKind::Extract, id});
        result.message = "Fixed-direction topological solution verified";
    } else {
        result.status = SolveStatus::UNSOLVABLE;
        for (const auto& c : topology.constraints)
            if (c.reason == SimulationFailure::CoordinateOverflow) result.status = SolveStatus::TIMEOUT;
        if (topology.status == TopologicalStatus::VerificationFailure) result.status = SolveStatus::TIMEOUT;
        result.message = "Fixed-direction dependency analysis";
    }
    result.elapsed_ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now()-start).count();
    return result;
}
HintResult Solver::hint(GameState& state, const SearchLimits& limits) {
    HintResult hint;
    if (state.hint_remaining_ == 0) { hint.solve.message = "No hint resource"; return hint; }
    hint.solve = solve(state, limits);
    hint.status = hint.solve.status == SolveStatus::TIMEOUT ? HintStatus::Timeout :
                  hint.solve.status == SolveStatus::UNSOLVABLE ? HintStatus::Unsolvable : HintStatus::Complete;
    if (hint.solve.status == SolveStatus::SOLVED && !hint.solve.actions.empty()) {
        hint.status = HintStatus::Available;
        hint.action = hint.solve.actions.front(); --state.hint_remaining_; hint.consumed = true;
    }
    return hint;
}
}
