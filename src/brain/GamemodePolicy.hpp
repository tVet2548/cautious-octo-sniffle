#pragma once

#include "ILLCoreTypes.hpp"

namespace illsolver::brain {
    class GamemodePolicy final {
    public:
        static PolicyCandidates candidates(
            PlayerSnapshot const& player,
            ScanResult const& scan,
            float tabooPenalty,
            std::uint8_t strategyVariant
        ) noexcept;

        static float scoreForHazard(
            PlayerSnapshot const& player,
            ScannedObject const* hazard,
            SolverAction action,
            float tabooPenalty,
            std::uint8_t strategyVariant
        ) noexcept;

        static float scoreAction(
            PlayerSnapshot const& player,
            ScanResult const& scan,
            SolverAction action,
            float tabooPenalty,
            std::uint8_t strategyVariant
        ) noexcept;

    private:
        static float hazardAlignment(PlayerSnapshot const& player, ScannedObject const& hazard) noexcept;
    };
}
