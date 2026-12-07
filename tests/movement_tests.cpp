#include "engine/movement.h"
#include <iostream>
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
GameState make(Point3D size, std::vector<ArrowDefinition> arrows) {
    LevelDefinition level; level.dimensions = size; level.arrows = std::move(arrows);
    return GameState(level);
}
void unchanged(const GameState& state, const GameState& before) {
    check(state.grid().cells() == before.grid().cells(), "Simulation changed occupancy");
    check(state.arrows().size() == before.arrows().size(), "Simulation changed state count");
    for (std::size_t i = 0; i < state.arrows().size(); ++i) {
        check(state.arrows()[i].removed == before.arrows()[i].removed &&
              state.arrows()[i].reversed == before.arrows()[i].reversed, "Simulation changed flags");
        check(state.level().arrows[i].path == before.level().arrows[i].path,
              "Simulation changed static geometry");
    }
    check(state.consistent(), "Simulation left inconsistent state");
}
void verify_trace(const GameState& state, const SimulationResult& result, int id) {
    check(result.trajectory.size() == result.steps + 1, "Frame count");
    const auto& initial = result.trajectory.front();
    const auto delta = direction_vector(direction_between(initial[0], initial[1]));
    for (std::size_t t = 1; t < result.trajectory.size(); ++t) {
        const auto& prev = result.trajectory[t - 1];
        const auto& body = result.trajectory[t];
        check(prev.size() == body.size(), "Body length changed");
        check(body.front() == Point3D{prev.front().x + delta.x, prev.front().y + delta.y,
                                     prev.front().z + delta.z}, "Head did not move straight");
        for (std::size_t j = 1; j < body.size(); ++j)
            check(body[j] == prev[j - 1], "Body did not follow original path");
        for (std::size_t i = 0; i < body.size(); ++i) {
            for (std::size_t j = i + 1; j < body.size(); ++j)
                check(body[i] != body[j], "Trace self-overlap");
            if (state.grid().contains(body[i]))
                check(state.grid().occupant(body[i]) == 0 || state.grid().occupant(body[i]) == id,
                      "Trace passed through another arrow");
        }
    }
    if (result.success) {
        for (auto p : result.trajectory.back()) check(!state.grid().contains(p), "Premature success");
        check(result.removed_arrow == id && !result.failed_step &&
              result.failure == SimulationFailure::None, "Success metadata");
    } else check(!result.removed_arrow, "Failure has state delta");
}
void straight() {
    for (auto d : {Direction::PositiveX, Direction::NegativeX, Direction::PositiveY,
                   Direction::NegativeY, Direction::PositiveZ, Direction::NegativeZ}) {
        const auto v = direction_vector(d);
        auto state = make({5, 5, 5}, {arrow(7, {{2, 2, 2}, {2-v.x, 2-v.y, 2-v.z}})});
        const auto before = state;
        const auto r = MovementEngine::simulate(state, 7);
        check(r.success && r.steps == 4, "Six-axis straight extraction");
        verify_trace(state, r, 7); unchanged(state, before);
    }
}
void turns() {
    auto state = make({4, 3, 3}, {arrow(1, {{2, 0, 0}, {1, 0, 0}, {1, 1, 0},
                                          {1, 1, 1}, {1, 2, 1}, {1, 2, 2}})});
    const auto before = state;
    const auto r = MovementEngine::simulate(state, 1);
    check(r.success && r.steps == 7, "3D bent extraction step count");
    verify_trace(state, r, 1); unchanged(state, before);
}
void self() {
    auto state = make({4, 3, 1}, {arrow(5, {{1, 0, 0}, {0, 0, 0}, {0, 1, 0},
                                           {1, 1, 0}, {2, 1, 0}, {2, 0, 0}, {3, 0, 0}})});
    const auto before = state;
    const auto r = MovementEngine::simulate(state, 5);
    check(!r.success && r.failure == SimulationFailure::SelfCollision &&
          r.blocking_arrow == 5 && r.collision_position == Point3D{2, 0, 0} &&
          r.steps == 0 && r.failed_step == 1, "Self-collision details");
    verify_trace(state, r, 5); unchanged(state, before);
    // Collision after one valid step: the target is not yet the releasing tail.
    state = make({5, 3, 1}, {arrow(5, {{1, 0, 0}, {0, 0, 0}, {0, 1, 0}, {1, 1, 0},
                                     {2, 1, 0}, {3, 1, 0}, {3, 0, 0}, {4, 0, 0}, {4, 1, 0}})});
    const auto later = MovementEngine::simulate(state, 5);
    check(later.failure == SimulationFailure::SelfCollision && later.steps == 1 &&
          later.failed_step == 2, "Delayed self-collision");
    verify_trace(state, later, 5);
}
void tail() {
    auto state = make({4, 2, 1}, {arrow(1, {{1, 0, 0}, {0, 0, 0}, {0, 1, 0},
                                          {1, 1, 0}, {2, 1, 0}, {2, 0, 0}})});
    const auto r = MovementEngine::simulate(state, 1);
    check(r.success && r.trajectory[1].front() == r.trajectory[0].back(),
          "Head may enter simultaneously released tail");
    verify_trace(state, r, 1);
    // Original body cells that have already been released must not stay blocked.
    check(r.trajectory[2].front() == Point3D{3, 0, 0}, "Continued motion after tail entry");
}
void outside() {
    auto state = make({2, 2, 1}, {arrow(1, {{1, 0, 0}, {0, 0, 0}, {0, 1, 0}, {1, 1, 0}})});
    const auto r = MovementEngine::simulate(state, 1);
    check(r.success && r.steps == 4, "Head exiting must not finish extraction");
    check(!state.grid().contains(r.trajectory[1].front()) &&
          state.grid().contains(r.trajectory[1].back()), "Partially outside frame retained");
    verify_trace(state, r, 1);
}
void blocked() {
    auto state = make({6, 2, 1}, {arrow(7, {{1, 0, 0}, {0, 0, 0}}),
                                arrow(42, {{4, 0, 0}, {4, 1, 0}})});
    const auto before = state;
    const auto r = MovementEngine::simulate(state, 7);
    check(!r.success && r.failure == SimulationFailure::ExternalCollision &&
          r.blocking_arrow == 42 && r.collision_position == Point3D{4, 0, 0} &&
          r.steps == 2 && r.failed_step == 3, "External collision details after partial movement");
    verify_trace(state, r, 7); unchanged(state, before);
    const auto repeat = MovementEngine::simulate(state, 7);
    check(repeat.trajectory == r.trajectory && repeat.failure == r.failure, "Repeatable failed simulation");
}
void sequence() {
    auto state = make({6, 2, 1}, {arrow(7, {{1, 0, 0}, {0, 0, 0}}),
                                arrow(42, {{4, 1, 0}, {4, 0, 0}})});
    check(!MovementEngine::simulate(state, 7).success, "First arrow initially blocked");
    for (int id : {42, 7}) {
        const auto r = MovementEngine::simulate(state, id);
        check(r.success, "Manual reference sequence must extract");
        verify_trace(state, r, id);
        check(!state.arrow(id).removed, "Success must not commit implicitly");
        state.remove_arrow(*r.removed_arrow);
        check(state.consistent(), "Committed extraction consistency");
    }
    for (int cell : state.grid().cells()) check(cell == 0, "Level not completely cleared");
    check(MovementEngine::simulate(state, 7).failure == SimulationFailure::AlreadyRemoved,
          "Removed arrow rejected");
    check(MovementEngine::simulate(state, 99).failure == SimulationFailure::UnknownArrow,
          "Unknown arrow rejected");
}
void unsupported() {
    for (int feature = 0; feature < 4; ++feature) {
        LevelDefinition level; level.dimensions = {4, 2, 1};
        level.arrows = {arrow(1, {{1, 0, 0}, {0, 0, 0}}), arrow(2, {{2, 1, 0}, {3, 1, 0}})};
        if (feature == 0) level.rules.restricted_exits = true;
        if (feature == 1) level.arrows[0].reversible = true;
        if (feature == 2) level.arrows[0].key_ids = {2};
        if (feature == 3) level.arrows[0].symbiosis_group = 1;
        GameState state(level); const auto before = state;
        const auto r = MovementEngine::simulate(state, 1);
        if (feature == 0) check(r.failure == SimulationFailure::ClosedBoundary, "Closed boundary enforced");
        if (feature == 1) check(r.success, "Reversible arrow supports current direction");
        if (feature == 2) check(r.failure == SimulationFailure::Locked, "Lock enforced");
        if (feature == 3) check(r.failure == SimulationFailure::InvalidGroup, "Singleton group rejected");
        unchanged(state, before);
    }
}
}
int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::runtime_error("Expected a test name");
        const std::string name = argv[1];
        if (name == "straight") straight(); else if (name == "turns") turns();
        else if (name == "self") self(); else if (name == "tail") tail();
        else if (name == "outside") outside(); else if (name == "blocked") blocked();
        else if (name == "sequence") sequence(); else if (name == "unsupported") unsupported();
        else throw std::runtime_error("Unknown test name");
        std::cout << name << " passed\n"; return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n'; return 1;
    }
}
