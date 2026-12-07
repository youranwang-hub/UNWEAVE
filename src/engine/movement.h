#pragma once

#include "core/model.h"
#include <deque>

namespace unweave {
enum class SimulationFailure {
    None, UnknownArrow, AlreadyRemoved, UnsupportedMechanism,
    ExternalCollision, SelfCollision, CoordinateOverflow, Locked, ClosedBoundary,
    GroupConflict, InvalidGroup
};
struct Collision {
    SimulationFailure reason = SimulationFailure::None;
    std::optional<int> blocking_arrow;
    std::optional<Point3D> position;
};
class CollisionDetector {
public:
    // Both segments must be unit grid moves; includes out-of-map coordinates.
    static bool swept_conflict(Point3D from_a, Point3D to_a, Point3D from_b, Point3D to_b);
    // body is head-first and includes the tail released in this step.
    // The static grid's moving-arrow cells are superseded by body.
    static Collision check(const SpatialGrid& grid, int moving_id,
                           const std::deque<Point3D>& body, Point3D next_head);
};
struct SimulationResult {
    bool success = false;
    SimulationFailure failure = SimulationFailure::None;
    std::optional<int> blocking_arrow;
    std::optional<Point3D> collision_position;
    std::size_t steps = 0; // Completed steps; failed attempt is not included.
    std::optional<std::size_t> failed_step; // One-based.
    // Initial body and each completed step, including out-of-map cells.
    std::vector<std::deque<Point3D>> trajectory;
    std::optional<int> removed_arrow; // Selected ID; use removed_arrows for the full group delta.
    std::vector<int> removed_arrows;
    struct MemberTrace { int arrow_id; std::vector<std::deque<Point3D>> frames; };
    std::vector<MemberTrace> member_trajectories;
};
class MovementEngine {
public:
    // Never changes state. Returns trajectories and the complete removal delta.
    // Use extract to validate and commit the whole transaction on current state.
    static SimulationResult simulate(const GameState& state, int arrow_id);
    static std::vector<int> members(const GameState& state, int arrow_id);
    // Re-simulates the current state, then atomically commits every member on success.
    static SimulationResult extract(GameState& state, int arrow_id);
};
}
