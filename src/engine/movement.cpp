#include "engine/movement.h"
#include <algorithm>
#include <cstdint>
#include <limits>
#include <utility>

namespace unweave {
Collision CollisionDetector::check(const SpatialGrid& grid, int moving_id,
                                    const std::deque<Point3D>& body, Point3D next) {
    if (!body.empty() && std::find(body.begin(), body.end()-1, next) != body.end()-1)
        return {SimulationFailure::SelfCollision, moving_id, next};
    if (grid.contains(next)) {
        const int owner = grid.occupant(next);
        if (owner != 0 && owner != moving_id) return {SimulationFailure::ExternalCollision, owner, next};
    }
    return {};
}
namespace {
bool advance(int value, int delta, int& result) {
    if ((delta > 0 && value == std::numeric_limits<int>::max()) ||
        (delta < 0 && value == std::numeric_limits<int>::min())) return false;
    result = value + delta; return true;
}
const ArrowDefinition* definition(const GameState& state, int id) {
    for (const auto& a : state.level().arrows) if (a.id == id) return &a;
    return nullptr;
}
}
// Unit axis-aligned grid segments intersect at equal time only at destinations
// or shared midpoints (including opposite edge traversal).
bool CollisionDetector::swept_conflict(Point3D a, Point3D b, Point3D c, Point3D d) {
    return b == d || (std::int64_t{a.x}+b.x == std::int64_t{c.x}+d.x &&
                     std::int64_t{a.y}+b.y == std::int64_t{c.y}+d.y &&
                     std::int64_t{a.z}+b.z == std::int64_t{c.z}+d.z);
}
std::vector<int> MovementEngine::members(const GameState& state, int id) {
    const auto* selected = definition(state, id);
    if (!selected) return {};
    if (!selected->symbiosis_group) return {id};
    std::vector<int> result;
    for (const auto& a : state.level().arrows)
        if (a.symbiosis_group == selected->symbiosis_group) result.push_back(a.id);
    return result;
}
SimulationResult MovementEngine::simulate(const GameState& state, int id) {
    SimulationResult result;
    auto fail = [&](SimulationFailure reason, std::optional<int> blocker = {},
                    std::optional<Point3D> position = {}, bool moving = false) {
        result.failure = reason; result.blocking_arrow = blocker; result.collision_position = position;
        if (moving) result.failed_step = result.steps+1;
        return result;
    };
    const auto* selected = definition(state, id);
    if (!selected) return fail(SimulationFailure::UnknownArrow);
    if (state.arrow(id).removed) return fail(SimulationFailure::AlreadyRemoved);
    const auto ids = members(state, id);
    if (selected->symbiosis_group && ids.size() < 2) return fail(SimulationFailure::InvalidGroup);
    for (int member : ids) {
        if (state.arrow(member).removed) return fail(SimulationFailure::InvalidGroup, member);
        for (int key : definition(state, member)->key_ids)
            if (!state.arrow(key).removed) return fail(SimulationFailure::Locked, key);
    }
    struct Moving { int id; std::deque<Point3D> body; Point3D delta; bool active = true; };
    std::vector<Moving> moving;
    std::size_t selected_index = 0;
    for (int member : ids) {
        const auto& path = definition(state, member)->path;
        std::deque<Point3D> body;
        if (state.arrow(member).reversed) body.assign(path.rbegin(), path.rend());
        else body.assign(path.begin(), path.end());
        if (member == id) selected_index = moving.size();
        moving.push_back({member, body, direction_vector(direction_between(body[0], body[1])), true});
        result.member_trajectories.push_back({member, {body}});
    }
    result.trajectory.push_back(moving[selected_index].body);
    while (std::any_of(moving.begin(), moving.end(), [](const auto& m) { return m.active; })) {
        std::vector<std::deque<Point3D>> next;
        for (const auto& m : moving) {
            auto body = m.body;
            if (m.active) {
                Point3D head;
                if (!advance(body.front().x, m.delta.x, head.x) ||
                    !advance(body.front().y, m.delta.y, head.y) ||
                    !advance(body.front().z, m.delta.z, head.z))
                    return fail(SimulationFailure::CoordinateOverflow, {}, {}, true);
                body.pop_back(); body.push_front(head);
            }
            next.push_back(std::move(body));
        }
        for (std::size_t i = 0; i < moving.size(); ++i) {
            const auto& m = moving[i];
            if (!m.active) continue;
            const auto head = next[i].front();
            if (state.level().rules.restricted_exits) {
                for (std::size_t j = 0; j < m.body.size(); ++j) {
                    if (!state.grid().contains(m.body[j]) || state.grid().contains(next[i][j])) continue;
                    const auto outward = direction_between(next[i][j], m.body[j]);
                    const auto& exits = state.level().exits;
                    if (std::none_of(exits.begin(), exits.end(), [&](const auto& e) {
                        return e.cell == m.body[j] && e.outward == outward;
                    })) return fail(SimulationFailure::ClosedBoundary, {}, m.body[j], true);
                }
            }
            // All members release their tails simultaneously.
            for (std::size_t k = 0; k < moving.size(); ++k) {
                if (!moving[k].active) continue;
                const auto& other = moving[k].body;
                if (std::find(other.begin(), other.end()-1, head) != other.end()-1)
                    return fail(i == k ? SimulationFailure::SelfCollision : SimulationFailure::GroupConflict,
                                moving[k].id, head, true);
            }
            if (state.grid().contains(head)) {
                const int owner = state.grid().occupant(head);
                if (owner != 0 && std::find(ids.begin(), ids.end(), owner) == ids.end())
                    return fail(SimulationFailure::ExternalCollision, owner, head, true);
            }
        }
        // Check every body-cell segment, including segments outside the map.
        for (std::size_t i = 0; i < moving.size(); ++i) {
            if (!moving[i].active) continue;
            for (std::size_t k = i+1; k < moving.size(); ++k) {
                if (!moving[k].active) continue;
                for (std::size_t a = 0; a < moving[i].body.size(); ++a)
                    for (std::size_t b = 0; b < moving[k].body.size(); ++b)
                        if (CollisionDetector::swept_conflict(moving[i].body[a], next[i][a], moving[k].body[b], next[k][b]))
                            return fail(SimulationFailure::GroupConflict, moving[k].id, next[i][a], true);
            }
        }
        for (std::size_t i = 0; i < moving.size(); ++i) {
            auto& m = moving[i];
            if (!m.active) continue;
            m.body = std::move(next[i]);
            m.active = std::any_of(m.body.begin(), m.body.end(), [&](auto p) { return state.grid().contains(p); });
            result.member_trajectories[i].frames.push_back(m.body);
        }
        ++result.steps;
        result.trajectory.push_back(moving[selected_index].body);
    }
    result.success = true; result.removed_arrow = id; result.removed_arrows = ids;
    return result;
}
SimulationResult MovementEngine::extract(GameState& state, int id) {
    auto result = simulate(state, id);
    if (result.success) {
        auto committed = state;
        for (int member : result.removed_arrows) committed.remove_arrow(member);
        state = std::move(committed);
    }
    return result;
}
}
