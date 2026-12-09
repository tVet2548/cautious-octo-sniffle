#pragma once

#include "ILLCoreTypes.hpp"

#include <cstddef>

namespace illsolver::brain {
    struct OptimizationReport {
        std::size_t before = 0;
        std::size_t after = 0;
        std::size_t removedRedundantTransitions = 0;
    };

    class TASOptimizer final {
    public:
        // Conservative normalization only: removes repeated assignments of an
        // already-held/released button. Press/release edges and event order stay intact.
        static OptimizationReport optimize(ReplayData& replay);
    };
}
