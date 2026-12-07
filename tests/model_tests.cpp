#include "core/model.h"

#include <climits>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

using namespace unweave;

namespace {
void check(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
template<class Exception, class Function>
void rejects(Function operation) {
    try { operation(); }
    catch (const Exception&) { return; }
    throw std::runtime_error("Expected exception was not thrown");
}
ArrowDefinition arrow(int id, std::vector<Point3D> path) {
    ArrowDefinition result;
    result.id = id;
    result.path = std::move(path);
    return result;
}
LevelDefinition fixture() {
    LevelDefinition level;
    level.dimensions = {4, 3, 2};
    level.arrows = {
        arrow(7, {{2, 0, 0}, {1, 0, 0}, {1, 1, 0}, {1, 1, 1}}),
        arrow(42, {{3, 2, 1}, {2, 2, 1}, {2, 2, 0}})
    };
    return level;
}
void coordinates() {
    check(Point3D{} == Point3D{0, 0, 0}, "Point defaults");
    check(Point3D{1, 2, 3} != Point3D{1, 2, 4}, "Point equality");
    for (auto direction : {Direction::PositiveX, Direction::NegativeX,
                           Direction::PositiveY, Direction::NegativeY,
                           Direction::PositiveZ, Direction::NegativeZ}) {
        const auto delta = direction_vector(direction);
        check(direction_between(delta, {}) == direction, "Six direction round trip");
    }
    rejects<std::invalid_argument>([] { direction_between({}, {}); });
    rejects<std::invalid_argument>([] { direction_between({1, 1, 0}, {}); });
    rejects<std::invalid_argument>([] { direction_between({INT_MAX, 0, 0}, {INT_MIN, 0, 0}); });
    rejects<std::invalid_argument>([] { direction_vector(static_cast<Direction>(99)); });
    check(!ArrowState{}.removed && !ArrowState{}.reversed, "State defaults");
}
void grid() {
    for (int width = 1; width <= 5; ++width)
        for (int height = 1; height <= 4; ++height)
            for (int depth = 1; depth <= 3; ++depth) {
                SpatialGrid grid({width, height, depth});
                std::size_t expected = 0;
                for (int z = 0; z < depth; ++z)
                    for (int y = 0; y < height; ++y)
                        for (int x = 0; x < width; ++x) {
                            check(grid.index({x, y, z}) == expected++, "Contiguous XYZ mapping");
                            check(grid.occupant({x, y, z}) == 0, "Initially empty");
                        }
                check(grid.cells().size() == expected, "Volume");
                for (Point3D p : {Point3D{-1, 0, 0}, {0, -1, 0}, {0, 0, -1},
                                  {width, 0, 0}, {0, height, 0}, {0, 0, depth}}) {
                    check(!grid.contains(p), "Boundary check");
                    rejects<std::out_of_range>([&] { grid.index(p); });
                    rejects<std::out_of_range>([&] { grid.occupant(p); });
                }
            }
    rejects<std::invalid_argument>([] { SpatialGrid grid({0, 1, 1}); });
    rejects<std::invalid_argument>([] { SpatialGrid grid({1, -1, 1}); });
    rejects<std::invalid_argument>([] { SpatialGrid grid({1, 1, 0}); });
    rejects<std::length_error>([] { SpatialGrid grid({INT_MAX, INT_MAX, INT_MAX}); });
}
void paths() {
    SpatialGrid grid({4, 3, 2});
    grid.validate_path(fixture().arrows.front());
    for (auto path : std::vector<std::vector<Point3D>>{
             {}, {{0, 0, 0}}, {{0, 0, 0}, {1, 0, 0}, {0, 0, 0}},
             {{0, 0, 0}, {2, 0, 0}}, {{0, 0, 0}, {1, 1, 0}},
             {{0, 0, 0}, {1, 1, 1}}}) {
        const auto before = grid.cells();
        rejects<std::invalid_argument>([&] { grid.place(arrow(1, path)); });
        check(grid.cells() == before, "Invalid path must not mutate grid");
    }
    for (Point3D p : {Point3D{-1, 0, 0}, {4, 0, 0}, {0, 3, 0}, {0, 0, 2}}) {
        rejects<std::out_of_range>([&] { grid.place(arrow(1, {{0, 0, 0}, p})); });
    }
    for (int id : {0, -1})
        rejects<std::invalid_argument>([&] { grid.place(arrow(id, {{0, 0, 0}, {1, 0, 0}})); });
}
void placement() {
    const auto level = fixture();
    SpatialGrid grid(level.dimensions);
    grid.place(level.arrows[0]);
    for (auto p : level.arrows[0].path) check(grid.occupant(p) == 7, "Placed ID");
    const auto before = grid.cells();
    // Overlap occurs late in the candidate, after an otherwise free cell.
    rejects<std::invalid_argument>([&] { grid.place(arrow(9, {{0, 0, 0}, {1, 0, 0}})); });
    rejects<std::invalid_argument>([&] { grid.place(arrow(7, {{0, 2, 0}, {1, 2, 0}})); });
    check(grid.cells() == before, "Failed placements atomic");
    grid.place(level.arrows[1]);
    rejects<std::invalid_argument>([&] { grid.remove(0); });
    rejects<std::out_of_range>([&] { grid.remove(999); });
    grid.remove(7);
    for (auto p : level.arrows[0].path) check(grid.occupant(p) == 0, "Removed cells");
    for (auto p : level.arrows[1].path) check(grid.occupant(p) == 42, "Other arrow preserved");
    rejects<std::out_of_range>([&] { grid.remove(7); });
    grid.place(level.arrows[0]);
    grid.remove(42);
    grid.remove(7);
    for (auto cell : grid.cells()) check(cell == 0, "Grid fully cleared");
}
void level() {
    auto data = fixture();
    check(!data.rules.restricted_exits && data.rules.reverse_budget == 0 &&
          data.rules.hint_budget == 0 && data.rules.undo_budget == 0, "Rule defaults");
    data.arrows[0].reversible = true;
    data.arrows[0].initially_reversed = true;
    data.arrows[0].key_ids = {42};
    data.arrows[0].symbiosis_group = 3;
    data.arrows[1].symbiosis_group = 3;
    data.rules = {true, 2, 3, 4};
    data.exits = {{{0, 0, 0}, Direction::NegativeX}, {{0, 0, 0}, Direction::NegativeY},
                  {{3, 2, 1}, Direction::PositiveX}, {{3, 2, 1}, Direction::PositiveY},
                  {{0, 0, 0}, Direction::NegativeZ}, {{3, 2, 1}, Direction::PositiveZ}};
    validate_level(data);
    GameState state(data);
    check(state.arrow(7).reversed && state.consistent(), "Initial orientation stored");
    check(state.level().arrows[0].key_ids == std::vector<int>{42} &&
          state.level().arrows[0].symbiosis_group == 3 && state.level().exits.size() == 6,
          "Special mechanism metadata retained");
    auto bad = data;
    bad.arrows[0].reversible = false;
    rejects<std::invalid_argument>([&] { validate_level(bad); });
    for (auto keys : std::vector<std::vector<int>>{{7}, {99}, {42, 42}}) {
        bad = data; bad.arrows[0].key_ids = keys;
        rejects<std::invalid_argument>([&] { validate_level(bad); });
    }
    bad = data; bad.arrows[0].symbiosis_group = 0;
    rejects<std::invalid_argument>([&] { validate_level(bad); });
    for (int resource = 0; resource < 3; ++resource) {
        bad = data;
        if (resource == 0) bad.rules.reverse_budget = -1;
        if (resource == 1) bad.rules.hint_budget = -1;
        if (resource == 2) bad.rules.undo_budget = -1;
        rejects<std::invalid_argument>([&] { validate_level(bad); });
    }
    for (Exit exit : std::vector<Exit>{{{1, 1, 0}, Direction::PositiveX},
                                      {{0, 0, 0}, Direction::PositiveX},
                                      {{-1, 0, 0}, Direction::NegativeX}}) {
        bad = data; bad.exits = {exit};
        rejects<std::invalid_argument>([&] { validate_level(bad); });
    }
    bad = data; bad.exits.push_back(bad.exits.front());
    rejects<std::invalid_argument>([&] { validate_level(bad); });
    bad = data; bad.arrows[1].id = 7;
    rejects<std::invalid_argument>([&] { GameState invalid(bad); });
    LevelDefinition empty;
    check(GameState(empty).consistent(), "Empty level is structurally valid");
}
void state() {
    auto data = fixture();
    GameState first(data);
    GameState second(data);
    check(first.consistent() && second.consistent(), "Initial consistency");
    const auto original_cells = first.grid().cells();
    data.arrows[0].path.clear();
    check(first.level().arrows[0].path.size() == 4, "Owns static snapshot");
    auto states = first.arrows();
    states[0].removed = true;
    check(!is_consistent(first.level(), states, first.grid()), "Detect stale occupied cells");
    states = first.arrows(); states.pop_back();
    check(!is_consistent(first.level(), states, first.grid()), "Detect state count mismatch");
    states = first.arrows(); states[0].reversed = true;
    check(!is_consistent(first.level(), states, first.grid()), "Detect invalid orientation");
    SpatialGrid empty(first.level().dimensions);
    check(!is_consistent(first.level(), first.arrows(), empty), "Detect missing occupancy");
    check(!is_consistent(first.level(), first.arrows(), SpatialGrid({1, 1, 1})), "Detect wrong dimensions");
    SpatialGrid extra = first.grid();
    extra.place(arrow(99, {{0, 2, 0}, {1, 2, 0}}));
    check(!is_consistent(first.level(), first.arrows(), extra), "Detect unknown occupancy");
    rejects<std::out_of_range>([&] { first.remove_arrow(99); });
    rejects<std::out_of_range>([&] { first.arrow(99); });
    check(first.grid().cells() == original_cells, "Unknown ID must not mutate");
    first.remove_arrow(7);
    check(first.arrow(7).removed && first.consistent(), "Removal updates state and grid");
    check(!second.arrow(7).removed && second.grid().cells() == original_cells,
          "Independent dynamic states");
    check(first.level().arrows[0].path == second.level().arrows[0].path,
          "Removal preserves static geometry");
    rejects<std::invalid_argument>([&] { first.remove_arrow(7); });
    check(first.consistent(), "Repeated removal leaves consistency intact");
    first.remove_arrow(42);
    check(first.arrow(42).removed && first.consistent(), "All removed consistency");
}
}

int main(int argc, char** argv) {
    try {
        if (argc != 2) throw std::runtime_error("Expected one test case name");
        const std::string name = argv[1];
        if (name == "coordinates") coordinates();
        else if (name == "grid") grid();
        else if (name == "paths") paths();
        else if (name == "placement") placement();
        else if (name == "level") level();
        else if (name == "state") state();
        else throw std::runtime_error("Unknown test case");
        std::cout << name << " passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
