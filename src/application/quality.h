#pragma once
#include "application/storage.h"
namespace unweave {
GenerationResult generate_quality(const GenerationConfig&,std::uint32_t,const CompositeConfig&);
void export_showcases(const std::filesystem::path&);
}
