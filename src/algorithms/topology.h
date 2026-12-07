#pragma once
#include "engine/movement.h"

namespace unweave {
struct DependencyConstraint {
    int arrow_id;
    SimulationFailure reason;
};
enum class DependencyKind { Physical, Logical };
struct DependencyEdge { int prerequisite; int dependent; DependencyKind kind; };
struct TopologicalOrder {
    bool acyclic = false;
    std::vector<int> order;
    std::optional<std::size_t> longest_chain; // Number of nodes; empty DAG = 0.
};
class DependencyGraph {
public:
    explicit DependencyGraph(std::vector<int> ids);
    static DependencyGraph build(const GameState& state);
    void add_edge(int prerequisite, int dependent, DependencyKind kind = DependencyKind::Physical);
    const std::vector<std::vector<int>>& groups() const { return groups_; }
    const std::vector<DependencyEdge>& edges() const { return edges_; }
    const std::vector<int>& ids() const { return ids_; }
    const std::vector<std::vector<std::size_t>>& adjacency() const { return adjacency_; }
    const std::vector<std::size_t>& indegrees() const { return indegrees_; }
    const std::vector<DependencyConstraint>& constraints() const { return constraints_; }
    TopologicalOrder sort() const;
private:
    std::size_t index(int id) const;
    std::vector<int> ids_;
    std::vector<std::vector<std::size_t>> adjacency_;
    std::vector<std::size_t> indegrees_;
    std::vector<DependencyConstraint> constraints_;
    std::vector<std::vector<int>> groups_;
    std::vector<DependencyEdge> edges_;
};
enum class TopologicalStatus { Solved, Cycle, ConstraintFailure, VerificationFailure };
struct TopologicalResult {
    TopologicalStatus status = TopologicalStatus::VerificationFailure;
    std::vector<int> order;
    std::vector<DependencyConstraint> constraints;
};
bool verify_solution(GameState state, const std::vector<int>& order);
class TopologicalSolver {
public:
    static TopologicalResult solve(const GameState& state);
};
struct DifficultyMetrics {
    std::size_t volume = 0, arrow_count = 0, dependency_edges = 0;
    double fill_ratio = 0, average_length = 0, average_turns = 0, initially_removable_ratio = 0;
    std::optional<std::size_t> longest_chain;
};
class DifficultyEvaluator {
public:
    static DifficultyMetrics evaluate(const GameState& state);
};
}
