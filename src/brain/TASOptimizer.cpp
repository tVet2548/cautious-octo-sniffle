#include "TASOptimizer.hpp"

#include <array>
#include <utility>
#include <vector>

namespace illsolver::brain {
    OptimizationReport TASOptimizer::optimize(ReplayData& replay) {
        OptimizationReport report;
        report.before = replay.inputs.size();
        if (replay.inputs.empty()) {
            report.after = 0;
            return report;
        }

        std::array<std::array<bool, 4>, 2> down{};
        std::vector<InputEvent> compact;
        compact.reserve(replay.inputs.size());

        for (auto const& event : replay.inputs) {
            if (event.player < 1 || event.player > 2) {
                compact.push_back(event);
                continue;
            }
            const auto player = static_cast<std::size_t>(event.player - 1);
            const auto button = static_cast<std::size_t>(event.button);
            if (button >= down[player].size()) {
                compact.push_back(event);
                continue;
            }
            if (down[player][button] == event.pressed) {
                ++report.removedRedundantTransitions;
                continue;
            }
            down[player][button] = event.pressed;
            compact.push_back(event);
        }

        replay.inputs = std::move(compact);
        report.after = replay.inputs.size();
        return report;
    }
}
