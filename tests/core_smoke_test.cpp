#include "core/version.h"

#include <iostream>
#include <string_view>

int main() {
    // Calling an out-of-line symbol verifies that the core library is linked.
    // Use an explicit check so Release builds also execute the test.
    if (unweave::core_version() != std::string_view{"0.1.0"}) {
        std::cerr << "Unexpected core version\n";
        return 1;
    }
    std::cout << "Core link and C++17 string_view smoke test passed\n";
    return 0;
}
