#pragma once

#include <string_view>

namespace unweave {
// Build bootstrap metadata; no game rules are implemented in phase 00.
[[nodiscard]] std::string_view core_version() noexcept;
}
