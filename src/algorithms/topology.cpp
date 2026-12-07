#include "algorithms/topology.h"
#include "algorithms/trace.h"
#include <algorithm>
#include <queue>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace unweave {
DependencyGraph::DependencyGraph(std::vector<int> ids) : ids_(std::move(ids)),
    adjacency_(ids_.size()), indegrees_(ids_.size(), 0) {
    std::unordered_set<int> unique;
    for (int id : ids_) if (id <= 0 || !unique.insert(id).second)
        throw std::invalid_argument("Graph IDs must be unique positive integers");
    for (int id : ids_) groups_.push_back({id});
}
std::size_t DependencyGraph::index(int id) const {
    auto it = std::find(ids_.begin(), ids_.end(), id);
    if (it == ids_.end()) throw std::out_of_range("Unknown graph node");
    return static_cast<std::size_t>(it - ids_.begin());
}
void DependencyGraph::add_edge(int from, int to, DependencyKind kind) {
    const auto a = index(from), b = index(to);
    if (std::none_of(edges_.begin(), edges_.end(), [&](const auto& e) {
        return e.prerequisite == from && e.dependent == to && e.kind == kind;
    })) edges_.push_back({from, to, kind});
    auto& edges = adjacency_[a];
    if (std::find(edges.begin(), edges.end(), b) == edges.end()) {
        edges.push_back(b); ++indegrees_[b];
    }
}
DependencyGraph DependencyGraph::build(const GameState& state) {
    std::vector<int> ids;
    std::vector<std::vector<int>> groups;
    std::unordered_set<int> assigned;
    for (const auto& arrow : state.level().arrows) {
        if (state.arrow(arrow.id).removed || assigned.count(arrow.id)) continue;
        ids.push_back(arrow.id);
        groups.push_back(MovementEngine::members(state, arrow.id));
        for (int member : groups.back()) assigned.insert(member);
    }
    DependencyGraph graph(ids);
    graph.groups_ = groups;
    auto representative = [&](int member) {
        for (std::size_t i = 0; i < groups.size(); ++i)
            if (std::find(groups[i].begin(), groups[i].end(), member) != groups[i].end()) return ids[i];
        throw std::out_of_range("Missing active group");
    };
    // Keep current geometry, direction and removals; omit only locks for physical analysis.
    auto physical_level = state.level();
    for (auto& arrow : physical_level.arrows) {
        arrow.key_ids.clear(); arrow.initially_reversed = state.arrow(arrow.id).reversed;
    }
    GameState physical(physical_level);
    for (const auto& arrow : physical_level.arrows)
        if (state.arrow(arrow.id).removed) physical.remove_arrow(arrow.id);
    for (std::size_t i = 0; i < ids.size(); ++i) {
        const int id = ids[i];
        for (int member : groups[i]) {
            for (const auto& arrow : state.level().arrows) if (arrow.id == member)
                for (int key : arrow.key_ids) if (!state.arrow(key).removed) {
                    const int source = representative(key);
                    graph.add_edge(source, id, DependencyKind::Logical);
                    if (source == id) graph.constraints_.push_back({member, SimulationFailure::Locked});
                }
        }
        auto temporary = physical;
        while (true) {
            const auto result = MovementEngine::simulate(temporary, id);
            if (result.success) break;
            if (result.failure != SimulationFailure::ExternalCollision) {
                graph.constraints_.push_back({id, result.failure}); break;
            }
            const int blocker = *result.blocking_arrow;
            graph.add_edge(representative(blocker), id);
            for (int member : MovementEngine::members(temporary, blocker))
                if (!temporary.arrow(member).removed) temporary.remove_arrow(member);
        }
    }
    return graph;
}
TopologicalOrder DependencyGraph::sort() const {
    auto degrees = indegrees_;
    std::vector<std::size_t> distance(ids_.size(), 1);
    std::queue<std::size_t> ready;
    for (std::size_t i = 0; i < ids_.size(); ++i) if (degrees[i] == 0) ready.push(i);
    auto trace_queue=[&](TraceKind kind,int id){if(active_trace && active_trace->accepting()){AlgorithmEvent e;e.kind=kind;e.arrow_id=id;e.indegrees=degrees;e.node_ids=ids_;e.queue_size=ready.size();auto copy=ready;while(!copy.empty()&&e.ready.size()<active_trace->max_queue){e.ready.push_back(ids_[copy.front()]);copy.pop();}active_trace->append(std::move(e));}};
    trace_queue(TraceKind::TopologyReady,0);
    TopologicalOrder result;
    std::size_t longest = 0;
    while (!ready.empty()) {
        const auto node = ready.front(); ready.pop();
        result.order.push_back(ids_[node]);
        longest = std::max(longest, distance[node]);
        for (auto next : adjacency_[node]) {
            distance[next] = std::max(distance[next], distance[node] + 1);
            if (--degrees[next] == 0) ready.push(next);
        }
        trace_queue(TraceKind::TopologyPop,ids_[node]);
    }
    result.acyclic = result.order.size() == ids_.size();
    if (result.acyclic) result.longest_chain = longest;
    return result;
}
bool verify_solution(GameState state, const std::vector<int>& order) {
    for (int id : order) {
        const auto result = MovementEngine::extract(state, id);
        if (!result.success) return false;
    }
    return std::all_of(state.arrows().begin(), state.arrows().end(),
                       [](const auto& arrow) { return arrow.removed; });
}
TopologicalResult TopologicalSolver::solve(const GameState& state) {
    const auto graph = DependencyGraph::build(state);
    if (!graph.constraints().empty()) return {TopologicalStatus::ConstraintFailure, {}, graph.constraints()};
    const auto sorted = graph.sort();
    if (!sorted.acyclic) return {TopologicalStatus::Cycle, {}, {}};
    if (!verify_solution(state, sorted.order)) return {TopologicalStatus::VerificationFailure, {}, {}};
    return {TopologicalStatus::Solved, sorted.order, {}};
}
DifficultyMetrics DifficultyEvaluator::evaluate(const GameState& state) {
    DifficultyMetrics metrics;
    metrics.volume = state.grid().cells().size();
    std::size_t length = 0, turns = 0, removable = 0;
    for (const auto& arrow : state.level().arrows) {
        if (state.arrow(arrow.id).removed) continue;
        ++metrics.arrow_count; length += arrow.path.size();
        for (std::size_t i = 2; i < arrow.path.size(); ++i)
            if (direction_between(arrow.path[i-2], arrow.path[i-1]) !=
                direction_between(arrow.path[i-1], arrow.path[i])) ++turns;
        if (MovementEngine::simulate(state, arrow.id).success) ++removable;
    }
    const auto graph = DependencyGraph::build(state);
    for (const auto& edges : graph.adjacency()) metrics.dependency_edges += edges.size();
    if (graph.constraints().empty()) metrics.longest_chain = graph.sort().longest_chain;
    metrics.fill_ratio = static_cast<double>(length) / metrics.volume;
    if (metrics.arrow_count != 0) {
        const auto count = static_cast<double>(metrics.arrow_count);
        metrics.average_length = length / count;
        metrics.average_turns = turns / count;
        metrics.initially_removable_ratio = removable / count;
    }
    return metrics;
}
}
