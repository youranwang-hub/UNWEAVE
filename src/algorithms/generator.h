#pragma once
#include "algorithms/solver.h"
#include <cstdint>
#include <string>

namespace unweave {
struct SpecialMechanismConfig {
    std::vector<int> reversible_ids;
    std::vector<int> initially_reversed_ids;
    struct Lock { int arrow_id; std::vector<int> key_ids; };
    std::vector<Lock> locks;
    std::vector<std::vector<int>> symbiosis_groups;
    bool restricted_exits = false;
    std::vector<Exit> exits;
    int reverse_budget = 0;
};
struct GenerationConfig {
    Point3D dimensions{4, 4, 4};
    double target_fill = 0.35;
    std::size_t min_length = 2, max_length = 6;
    double turn_probability = 0.5;
    std::size_t max_attempts = 500, max_walk_nodes = 1000;
};
struct CompositeConfig {
    std::size_t reverse_count = 1, lock_count = 1, symbiosis_pairs = 1;
    bool restricted_exits = true;
    int reverse_budget = 3;
    std::size_t max_injection_attempts = 32;
    SearchLimits search_limits;
};
enum class GenerationStatus { Success, InvalidConfig, AttemptLimit, VerificationFailure };
struct GenerationResult {
    GenerationStatus status = GenerationStatus::InvalidConfig;
    std::string message;
    std::uint32_t seed = 0;
    std::string generator_version = "ordinary-v1";
    GenerationConfig config;
    std::optional<LevelDefinition> level; // Only verified success publishes a level.
    std::vector<int> reference_solution;
    DifficultyMetrics difficulty;
    std::size_t attempts = 0, path_rejections = 0, motion_rejections = 0;
    std::size_t walk_nodes = 0, backtracks = 0;
    double elapsed_ms = 0;
    std::vector<SolverAction> reference_actions;
    std::optional<int> minimum_reversals;
    bool optimality_proven = false;
    std::optional<CompositeConfig> composite_config;
};
class LevelGenerator {
public:
    static GenerationResult generate(const GenerationConfig& config, std::uint32_t seed);
    static GenerationResult generate_composite(const GenerationConfig& config, std::uint32_t seed,
                                               const CompositeConfig& specials = {});
    // Explicit configuration interface; no automatic reverse-search injection in phase 04.
    static LevelDefinition configure_specials(LevelDefinition level, const SpecialMechanismConfig& config);
};
}
