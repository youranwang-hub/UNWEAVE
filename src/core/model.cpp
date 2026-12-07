#include "core/model.h"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <unordered_set>

namespace unweave {
bool operator==(Point3D a, Point3D b) noexcept {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}
bool operator!=(Point3D a, Point3D b) noexcept { return !(a == b); }

Point3D direction_vector(Direction direction) {
    switch (direction) {
    case Direction::PositiveX: return {1, 0, 0};
    case Direction::NegativeX: return {-1, 0, 0};
    case Direction::PositiveY: return {0, 1, 0};
    case Direction::NegativeY: return {0, -1, 0};
    case Direction::PositiveZ: return {0, 0, 1};
    case Direction::NegativeZ: return {0, 0, -1};
    }
    throw std::invalid_argument("Invalid direction");
}

Direction direction_between(Point3D head, Point3D body) {
    const auto dx = std::int64_t{head.x} - body.x;
    const auto dy = std::int64_t{head.y} - body.y;
    const auto dz = std::int64_t{head.z} - body.z;
    if (dx == 1 && dy == 0 && dz == 0) return Direction::PositiveX;
    if (dx == -1 && dy == 0 && dz == 0) return Direction::NegativeX;
    if (dx == 0 && dy == 1 && dz == 0) return Direction::PositiveY;
    if (dx == 0 && dy == -1 && dz == 0) return Direction::NegativeY;
    if (dx == 0 && dy == 0 && dz == 1) return Direction::PositiveZ;
    if (dx == 0 && dy == 0 && dz == -1) return Direction::NegativeZ;
    throw std::invalid_argument("Path cells must be face-adjacent");
}

SpatialGrid::SpatialGrid(Point3D dimensions) : dimensions_(dimensions) {
    if (dimensions.x <= 0 || dimensions.y <= 0 || dimensions.z <= 0)
        throw std::invalid_argument("Grid dimensions must be positive");
    std::size_t volume = 1;
    for (int extent : {dimensions.x, dimensions.y, dimensions.z}) {
        const auto size = static_cast<std::size_t>(extent);
        if (volume > cells_.max_size() / size)
            throw std::length_error("Grid volume exceeds vector capacity");
        volume *= size;
    }
    cells_.resize(volume, 0);
}
bool SpatialGrid::contains(Point3D p) const noexcept {
    return p.x >= 0 && p.y >= 0 && p.z >= 0 &&
           p.x < dimensions_.x && p.y < dimensions_.y && p.z < dimensions_.z;
}
std::size_t SpatialGrid::index(Point3D p) const {
    if (!contains(p)) throw std::out_of_range("Grid coordinate out of bounds");
    return static_cast<std::size_t>(p.x) + static_cast<std::size_t>(p.y) * dimensions_.x +
           static_cast<std::size_t>(p.z) * dimensions_.x * dimensions_.y;
}
int SpatialGrid::occupant(Point3D p) const { return cells_[index(p)]; }
void SpatialGrid::validate_path(const ArrowDefinition& arrow) const {
    if (arrow.id <= 0) throw std::invalid_argument("Arrow ID must be positive");
    if (arrow.path.size() < 2) throw std::invalid_argument("Arrow needs at least two cells");
    std::unordered_set<std::size_t> visited;
    for (std::size_t i = 0; i < arrow.path.size(); ++i) {
        const auto cell = index(arrow.path[i]);
        if (!visited.insert(cell).second) throw std::invalid_argument("Repeated path coordinate");
        if (cells_[cell] != 0) throw std::invalid_argument("Overlapping arrow");
        if (i != 0) (void)direction_between(arrow.path[i - 1], arrow.path[i]);
    }
}
void SpatialGrid::place(const ArrowDefinition& arrow) {
    validate_path(arrow);
    if (std::find(cells_.begin(), cells_.end(), arrow.id) != cells_.end())
        throw std::invalid_argument("Duplicate arrow ID");
    for (auto point : arrow.path) cells_[index(point)] = arrow.id;
}
void SpatialGrid::remove(int id) {
    if (id <= 0) throw std::invalid_argument("Arrow ID must be positive");
    if (std::find(cells_.begin(), cells_.end(), id) == cells_.end())
        throw std::out_of_range("Unknown arrow ID");
    std::replace(cells_.begin(), cells_.end(), id, 0);
}

void validate_level(const LevelDefinition& level) {
    SpatialGrid grid(level.dimensions);
    std::unordered_set<int> ids;
    for (const auto& arrow : level.arrows) {
        grid.place(arrow);
        ids.insert(arrow.id);
        if (arrow.initially_reversed && !arrow.reversible)
            throw std::invalid_argument("Initial reverse requires a reversible arrow");
        if (arrow.symbiosis_group && *arrow.symbiosis_group <= 0)
            throw std::invalid_argument("Group ID must be positive");
    }
    for (const auto& arrow : level.arrows) {
        std::unordered_set<int> keys;
        for (int key : arrow.key_ids) {
            if (key == arrow.id || ids.count(key) == 0 || !keys.insert(key).second)
                throw std::invalid_argument("Invalid key reference");
        }
    }
    if (level.rules.reverse_budget < 0 || level.rules.hint_budget < 0 || level.rules.undo_budget < 0)
        throw std::invalid_argument("Resource budgets cannot be negative");
    for (std::size_t i = 0; i < level.exits.size(); ++i) {
        const auto& exit = level.exits[i];
        if (!grid.contains(exit.cell)) throw std::invalid_argument("Exit must be on boundary");
        const auto delta = direction_vector(exit.outward);
        // In-bounds coordinates are at most INT_MAX-1, so adding a unit is safe.
        const Point3D outside{exit.cell.x + delta.x, exit.cell.y + delta.y, exit.cell.z + delta.z};
        if (grid.contains(outside)) throw std::invalid_argument("Exit must point outward");
        for (std::size_t j = 0; j < i; ++j)
            if (level.exits[j].cell == exit.cell && level.exits[j].outward == exit.outward)
                throw std::invalid_argument("Duplicate exit");
    }
}

bool is_consistent(const LevelDefinition& level, const std::vector<ArrowState>& states,
                   const SpatialGrid& grid) {
    if (grid.dimensions() != level.dimensions || states.size() != level.arrows.size()) return false;
    try {
        validate_level(level);
        SpatialGrid expected(level.dimensions);
        for (std::size_t i = 0; i < states.size(); ++i) {
            if (states[i].reversed && !level.arrows[i].reversible) return false;
            if (!states[i].removed) expected.place(level.arrows[i]);
        }
        return expected.cells() == grid.cells();
    } catch (const std::invalid_argument&) { return false;
    } catch (const std::out_of_range&) { return false;
    } catch (const std::length_error&) { return false; }
}

GameState::GameState(const LevelDefinition& level) : level_(level), grid_(level.dimensions) {
    validate_level(level_);
    reverse_remaining_ = level.rules.reverse_budget;
    undo_remaining_ = level.rules.undo_budget;
    hint_remaining_ = level.rules.hint_budget;
    states_.reserve(level_.arrows.size());
    for (const auto& arrow : level_.arrows) {
        grid_.place(arrow);
        states_.push_back({false, arrow.initially_reversed});
    }
}
std::size_t GameState::arrow_index(int id) const {
    for (std::size_t i = 0; i < level_.arrows.size(); ++i)
        if (level_.arrows[i].id == id) return i;
    throw std::out_of_range("Unknown arrow ID");
}
const ArrowState& GameState::arrow(int id) const { return states_[arrow_index(id)]; }
void GameState::remove_arrow(int id) {
    auto& state = states_[arrow_index(id)];
    if (state.removed) throw std::invalid_argument("Arrow already removed");
    grid_.remove(id);
    state.removed = true;
    reverse_history_.clear();
}
void GameState::reverse_arrow(int id) {
    const auto i = arrow_index(id);
    if (states_[i].removed || !level_.arrows[i].reversible || reverse_remaining_ == 0)
        throw std::invalid_argument("Reverse unavailable");
    reverse_history_.push_back(id);
    states_[i].reversed = !states_[i].reversed;
    --reverse_remaining_;
}
void GameState::undo_reverse() {
    if (reverse_history_.empty() || undo_remaining_ == 0)
        throw std::invalid_argument("No reverse action or undo resource available");
    const auto i = arrow_index(reverse_history_.back());
    states_[i].reversed = !states_[i].reversed;
    reverse_history_.pop_back(); ++reverse_remaining_; --undo_remaining_;
}
bool GameState::consistent() const { return is_consistent(level_, states_, grid_); }
}
