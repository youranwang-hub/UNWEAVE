#pragma once

#include <cstddef>
#include <optional>
#include <vector>

namespace unweave {

struct Point3D {
    int x = 0;
    int y = 0;
    int z = 0;
};
bool operator==(Point3D a, Point3D b) noexcept;
bool operator!=(Point3D a, Point3D b) noexcept;

enum class Direction { PositiveX, NegativeX, PositiveY, NegativeY, PositiveZ, NegativeZ };
Point3D direction_vector(Direction direction);
// Returns the direction from the adjacent body cell to the head.
Direction direction_between(Point3D head, Point3D body);

struct ArrowDefinition {
    int id = 0; // Positive IDs; zero is reserved for empty cells.
    std::vector<Point3D> path; // Original head first, tail last.
    bool reversible = false;
    bool initially_reversed = false;
    std::vector<int> key_ids;
    std::optional<int> symbiosis_group;
};

struct ArrowState {
    bool removed = false;
    bool reversed = false;
};

struct Exit {
    Point3D cell;
    Direction outward = Direction::PositiveX;
};

struct RuleConfig {
    bool restricted_exits = false;
    int reverse_budget = 0;
    int hint_budget = 0;
    int undo_budget = 0;
};

struct LevelDefinition {
    Point3D dimensions{1, 1, 1};
    std::vector<ArrowDefinition> arrows;
    std::vector<Exit> exits;
    RuleConfig rules;
};

class SpatialGrid {
public:
    explicit SpatialGrid(Point3D dimensions);
    Point3D dimensions() const noexcept { return dimensions_; }
    bool contains(Point3D point) const noexcept;
    std::size_t index(Point3D point) const;
    int occupant(Point3D point) const;
    const std::vector<int>& cells() const noexcept { return cells_; }
    // Invalid input throws before changing any cell.
    void validate_path(const ArrowDefinition& arrow) const;
    void place(const ArrowDefinition& arrow);
    void remove(int arrow_id);
private:
    Point3D dimensions_;
    std::vector<int> cells_;
};

// Validates geometry and static metadata, without executing special rules.
void validate_level(const LevelDefinition& level);
bool is_consistent(const LevelDefinition& level, const std::vector<ArrowState>& states,
                   const SpatialGrid& grid);

class GameState {
public:
    // Owns a snapshot so later edits to the caller's definition cannot change it.
    explicit GameState(const LevelDefinition& level);
    const LevelDefinition& level() const noexcept { return level_; }
    const SpatialGrid& grid() const noexcept { return grid_; }
    const std::vector<ArrowState>& arrows() const noexcept { return states_; }
    const ArrowState& arrow(int id) const;
    // Data operation only: the future rule engine must authorize removal first.
    void remove_arrow(int id);
    void reverse_arrow(int id);
    void undo_reverse(); // Undo consecutive reverse actions; extraction history is phase 07.
    int reverse_remaining() const noexcept { return reverse_remaining_; }
    int undo_remaining() const noexcept { return undo_remaining_; }
    int hint_remaining() const noexcept { return hint_remaining_; }
    bool consistent() const;
private:
    friend class StateSearchSolver;
    friend class Solver;
    friend class GameController;
    std::size_t arrow_index(int id) const;
    LevelDefinition level_;
    SpatialGrid grid_;
    std::vector<ArrowState> states_; // Same order as level_.arrows; IDs need not be contiguous.
    int reverse_remaining_ = 0, undo_remaining_ = 0;
    int hint_remaining_ = 0;
    std::vector<int> reverse_history_;
};
}
