#include "application/quality.h"
#include <iostream>
#include <chrono>
namespace unweave {
GenerationResult generate_sandbox_space(const GenerationConfig& c,std::uint32_t seed,const CompositeConfig& special,const std::function<bool()>& cancelled){
    const auto start=std::chrono::steady_clock::now();
    GenerationResult result;result.config=c;result.seed=seed;
    // A bounded deterministic sequence. The published seed is always the seed of the
    // accepted candidate, so it can be reproduced directly with generate_quality.
    constexpr unsigned candidate_limit=16;
    constexpr double elapsed_limit_ms=8000;
    for(unsigned i=0;i<candidate_limit;++i){
        if(cancelled&&cancelled())break;
        result=generate_quality(c,seed+i,special);
        if(result.status==GenerationStatus::Success)break;
        // These checks describe invalid user parameters. An InvalidConfig reported
        // after base generation (too few arrows for mechanisms) may improve next seed.
        if(result.status==GenerationStatus::InvalidConfig&&
           (result.generator_version!="composite-v1"||result.message!="Invalid composite mechanism counts or budget"||
            special.reverse_budget<0||special.reverse_count>std::size_t(special.reverse_budget)||special.max_injection_attempts==0))break;
        auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        if(elapsed>=elapsed_limit_ms)break;
    }
    result.elapsed_ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    return result;
}
GenerationResult generate_quality(const GenerationConfig& c,std::uint32_t seed,const CompositeConfig& special){
    const bool complex=special.reverse_count||special.lock_count||special.symbiosis_pairs||special.restricted_exits;
    auto r=complex?LevelGenerator::generate_composite(c,seed,special):LevelGenerator::generate(c,seed);
    if(r.status!=GenerationStatus::Success||c.min_length<5)return r;
    const auto& m=r.difficulty;
    std::size_t spatial=0;
    for(const auto& a:r.level->arrows){bool axes[3]={};for(std::size_t i=1;i<a.path.size();++i){auto x=a.path[i],y=a.path[i-1];axes[0]|=x.x!=y.x;axes[1]|=x.y!=y.y;axes[2]|=x.z!=y.z;}if(axes[0]&&axes[1]&&axes[2])++spatial;}
    if(m.average_length<5.5||m.average_turns<2.5||m.dependency_edges<m.arrow_count/2||m.initially_removable_ratio>0.65||spatial*2<r.level->arrows.size()){
        r.status=GenerationStatus::VerificationFailure;r.level.reset();r.message="Quality filter rejected candidate; choose another seed or parameters.";
    }
    return r;
}
void export_showcases(const std::filesystem::path& directory){
    GenerationConfig c;c.dimensions={5,5,5};c.target_fill=0.48;c.min_length=6;c.max_length=14;c.turn_probability=0.75;c.max_attempts=5000;
    CompositeConfig s;s.reverse_count=s.lock_count=s.symbiosis_pairs=0;s.restricted_exits=false;
    int found=0;
    for(std::uint32_t seed=100;seed<3000&&found<3;++seed){auto r=generate_quality(c,seed,s);if(r.status!=GenerationStatus::Success)continue;
        LevelRecord record;record.seed=seed;record.generator_version=r.generator_version;record.config=c;record.level=*r.level;record.level.rules.hint_budget=3;record.level.rules.undo_budget=5;record.reference=r.reference_actions;record.target_optimal=true;
        SaveStore::write_level(directory/(std::to_string(++found)+".json"),record);
        auto m=r.difficulty;std::cout<<"showcase="<<found<<" seed="<<seed<<" arrows="<<m.arrow_count<<" fill="<<m.fill_ratio<<" length="<<m.average_length<<" turns="<<m.average_turns<<" edges="<<m.dependency_edges<<" removable="<<m.initially_removable_ratio<<'\n';
    }
    if(found!=3)throw std::runtime_error("Insufficient quality candidates");
}
}
