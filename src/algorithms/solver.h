#pragma once
#include "algorithms/topology.h"
#include <cstdint>
#include <string>

namespace unweave {
struct SearchState {
    std::uint64_t removed_mask = 0, reversed_mask = 0;
    SearchState normalized() const noexcept { return {removed_mask, reversed_mask & ~removed_mask}; }
    bool operator==(const SearchState& other) const noexcept {
        return removed_mask == other.removed_mask && reversed_mask == other.reversed_mask;
    }
};
struct SearchStateHash {
    std::size_t operator()(SearchState state) const noexcept;
};
enum class ActionKind { Extract, Reverse };
struct SolverAction { ActionKind kind = ActionKind::Extract; int arrow_id = 0; };
enum class SolveStatus { SOLVED, UNSOLVABLE, TIMEOUT };
struct SearchLimits {
    std::size_t max_arrows = 16, max_nodes = 100000;
    double max_ms = 2000;
};
struct SolveResult {
    SolveStatus status = SolveStatus::TIMEOUT;
    std::optional<int> minimum_reversals;
    std::vector<SolverAction> actions;
    std::size_t visited_nodes = 0, expanded_nodes = 0, peak_queue = 0;
    double elapsed_ms = 0;
    std::string message;
    bool used_topology = false;
};
bool apply_action(GameState& state, SolverAction action);
bool replay_solution(GameState state, const std::vector<SolverAction>& actions);
class StateSearchSolver {
public:
    static SolveResult solve(const GameState& state, const SearchLimits& limits = {});
};
enum class HintStatus { Available, NoResource, Complete, Unsolvable, Timeout };
struct HintResult {
    HintStatus status = HintStatus::NoResource;
    SolveResult solve;
    std::optional<SolverAction> action;
    bool consumed = false;
};
class Solver {
public:
    static SolveResult solve(const GameState& state, const SearchLimits& limits = {});
    // Only an effective hint consumes one resource. Does not execute the action.
    static HintResult hint(GameState& state, const SearchLimits& limits = {});
};
}
