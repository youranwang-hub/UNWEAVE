#include "algorithms/generator.h"
#include <algorithm>
#include <chrono>
#include <random>

namespace unweave {
GenerationResult LevelGenerator::generate_composite(const GenerationConfig& config, std::uint32_t seed,
                                                    const CompositeConfig& specials) {
    const auto start=std::chrono::steady_clock::now();
    auto result=generate(config,seed);
    result.generator_version="composite-v1"; result.composite_config=specials;
    auto finish=[&]() {
        result.elapsed_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        return result;
    };
    if (result.status!=GenerationStatus::Success) return finish();
    auto base=*result.level;
    const auto base_order=result.reference_solution;
    result.level.reset(); result.reference_solution.clear();
    result.reference_actions.clear(); result.minimum_reversals.reset(); result.optimality_proven=false;
    if (specials.reverse_budget<0 || specials.reverse_count>static_cast<std::size_t>(specials.reverse_budget) ||
        specials.reverse_count>base.arrows.size() || specials.symbiosis_pairs>base.arrows.size()/2 ||
        specials.max_injection_attempts==0) {
        result.status=GenerationStatus::InvalidConfig; result.message="Invalid composite mechanism counts or budget";
        return finish();
    }
    std::mt19937 rng(seed ^ 0x9e3779b9U);
    for (std::size_t attempt=0;attempt<specials.max_injection_attempts;++attempt) {
        auto level=base;
        auto order=base_order;
        auto find=[&](int id)->ArrowDefinition& {
            return *std::find_if(level.arrows.begin(),level.arrows.end(),[&](const auto& a){return a.id==id;});
        };
        // Only merge adjacent reference operations, accepting the merge after full real replay.
        std::size_t paired=0;
        for (std::size_t i=0;i+1<order.size() && paired<specials.symbiosis_pairs;) {
            auto candidate=level;
            const int first=order[i], second=order[i+1];
            find(first).symbiosis_group=static_cast<int>(paired+1);
            find(second).symbiosis_group=static_cast<int>(paired+1);
            auto merged=order; merged.erase(merged.begin()+static_cast<std::ptrdiff_t>(i+1));
            if (verify_solution(GameState(level),merged)) {order=std::move(merged);++paired;++i;}
            else {level=std::move(candidate);++i;}
        }
        if (paired!=specials.symbiosis_pairs) continue;
        // Locks follow the known group-level reference order, so they cannot create a key cycle.
        std::size_t locked=0;
        for (std::size_t i=1;i<order.size() && locked<specials.lock_count;++i) {
            find(order[i]).key_ids={order[i-1]}; ++locked;
        }
        if (locked!=specials.lock_count) continue;
        if (specials.restricted_exits) {
            GameState replay(level);
            for (int id:order) {
                const auto motion=MovementEngine::extract(replay,id);
                if (!motion.success) break;
                for (const auto& trace:motion.member_trajectories)
                    for (std::size_t t=1;t<trace.frames.size();++t)
                        for (std::size_t j=0;j<trace.frames[t].size();++j) {
                            auto from=trace.frames[t-1][j],to=trace.frames[t][j];
                            if (!replay.grid().contains(from) || replay.grid().contains(to)) continue;
                            Exit exit{from,direction_between(to,from)};
                            if (std::none_of(level.exits.begin(),level.exits.end(),[&](const auto& e){
                                return e.cell==exit.cell && e.outward==exit.outward;
                            })) level.exits.push_back(exit);
                        }
            }
            level.rules.restricted_exits=true;
        }
        std::vector<std::size_t> indices(level.arrows.size());
        for (std::size_t i=0;i<indices.size();++i) indices[i]=i;
        for (std::size_t i=indices.size();i>1;--i) std::swap(indices[i-1],indices[rng()%i]);
        level.rules.reverse_budget=specials.reverse_budget;
        std::vector<SolverAction> witness;
        for (std::size_t i=0;i<specials.reverse_count;++i) {
            auto& a=level.arrows[indices[i]]; a.reversible=true; a.initially_reversed=true;
            witness.push_back({ActionKind::Reverse,a.id});
        }
        for (int id:order) witness.push_back({ActionKind::Extract,id});
        validate_level(level);
        const GameState state(level);
        if (!replay_solution(state,witness)) continue;
        const auto solved=Solver::solve(state,specials.search_limits);
        if (solved.status==SolveStatus::UNSOLVABLE) continue;
        // Keep the seed-derived witness stable even if timing affects optimality proof.
        result.reference_actions=witness;
        if (!replay_solution(state,result.reference_actions)) continue;
        result.optimality_proven=solved.status==SolveStatus::SOLVED;
        result.minimum_reversals=solved.minimum_reversals;
        result.difficulty=DifficultyEvaluator::evaluate(state);
        result.level=std::move(level); result.status=GenerationStatus::Success;
        result.message=result.optimality_proven?"Composite level solved optimally and replayed":"Composite level has replayed witness; optimality unknown";
        return finish();
    }
    result.status=GenerationStatus::AttemptLimit; result.message="Composite injection budget exhausted";
    return finish();
}
}
