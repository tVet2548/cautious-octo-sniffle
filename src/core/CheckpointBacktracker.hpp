#pragma once

#include <cstdint>

class PlayLayer;

namespace illsolver::core {
    struct BacktrackReport {
        std::uint32_t before = 0;
        std::uint32_t removed = 0;
        std::uint32_t after = 0;
    };

    class CheckpointBacktracker final {
    public:
        // Removes at most two most-recent checkpoints, always preserving one.
        // Caller must invoke only from a live Practice Mode PlayLayer boundary.
        static BacktrackReport removeRecent(PlayLayer* layer, std::uint32_t maximum = 2) noexcept;
    };
}
