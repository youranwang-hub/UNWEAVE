#pragma once
#include "application/storage.h"
#include <functional>
namespace unweave {
GenerationResult generate_quality(const GenerationConfig&,std::uint32_t,const CompositeConfig&);
// Sandbox orchestration only: each candidate uses the unchanged generator and quality filter.
GenerationResult generate_sandbox_space(const GenerationConfig&,std::uint32_t,const CompositeConfig&,
    const std::function<bool()>& cancelled={});
void export_showcases(const std::filesystem::path&);
}
