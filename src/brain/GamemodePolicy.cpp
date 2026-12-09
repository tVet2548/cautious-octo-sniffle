#include "GamemodePolicy.hpp"

#include <algorithm>
#include <cmath>

namespace illsolver::brain {
    float GamemodePolicy::hazardAlignment(PlayerSnapshot const& player, ScannedObject const& hazard) noexcept {
        const float verticalGap = hazard.bounds.centerY() - player.y;
        const float horizontal = std::max(1.f, hazard.dx);
        return verticalGap / (horizontal + 48.f);
    }

    PolicyCandidates GamemodePolicy::candidates(
        PlayerSnapshot const& player,
        ScanResult const& scan,
        float tabooPenalty,
        std::uint8_t strategyVariant
    ) noexcept {
        PolicyCandidates out;
        out.allowPress = true;
        out.allowRelease = true;

        const auto* hazard = scan.getNearestHazard();
        const float alignment = hazard ? hazardAlignment(player, *hazard) : 0.f;

        switch (player.mode) {
            case GameMode::Cube:
            case GameMode::Robot:
            case GameMode::Ball:
            case GameMode::Spider:
                // Ground/orb gating removes pointless mid-air branches while
                // preserving orb activations and valid buffered interactions.
                out.allowPress = player.grounded || player.orbOverlap || scan.orbOverlap;
                out.oneShotPress = true;
                break;

            case GameMode::Ufo: {
                // Estimate the ballistic apex without assuming the exact game
                // gravity constant. This only vetoes an obviously unsafe tap.
                const float gravityMagnitude = 0.85f;
                const float apexRise = (player.yVelocity > 0.f)
                    ? (player.yVelocity * player.yVelocity) / (2.f * gravityMagnitude)
                    : 0.f;
                const bool ceilingRisk = hazard && hazard->bounds.centerY() > player.y
                    && apexRise > std::max(0.f, hazard->bounds.bottom - player.y - 8.f);
                out.allowPress = !ceilingRisk;
                out.oneShotPress = true;
                break;
            }

            case GameMode::Wave:
            case GameMode::Ship:
            case GameMode::Swing:
                // Positive vertical gap means the next hazard is above the
                // player: prefer release; a lower hazard favors ascent/hold.
                if (hazard) {
                    out.pressPrior = std::clamp(-alignment * 0.20f, -0.45f, 0.45f);
                    out.releasePrior = std::clamp(alignment * 0.20f, -0.45f, 0.45f);
                }
                break;

            case GameMode::Unknown:
                out.allowPress = false;
                out.allowRelease = true;
                break;
        }

        if (tabooPenalty >= 0.8f) {
            // Alternate the policy after repeated deaths in a quantized cell.
            // Keep both branches available when physically meaningful; change
            // only their priors to avoid a permanent, brittle exclusion zone.
            if (strategyVariant == 0) out.releasePrior += 0.35f;
            else out.pressPrior += 0.35f;
        }

        if (!out.allowPress && !out.allowRelease) out.allowRelease = true;
        return out;
    }

    float GamemodePolicy::scoreForHazard(
        PlayerSnapshot const& player,
        ScannedObject const* hazard,
        SolverAction action,
        float tabooPenalty,
        std::uint8_t strategyVariant
    ) noexcept {
        if (!hazard) return action == SolverAction::Release ? 0.04f : -0.06f;
        const float alignment = hazardAlignment(player, *hazard);
        const float closeFactor = 1.f / (1.f + std::max(0.f, hazard->dx) / 180.f);
        float score = 0.f;
        if (player.mode == GameMode::Wave || player.mode == GameMode::Ship || player.mode == GameMode::Swing) {
            score = action == SolverAction::Press ? -alignment * closeFactor : alignment * closeFactor;
        } else {
            // A future discrete-mode decision is only a geometric prior. The
            // live grounded/orb gate remains authoritative at the root.
            if (action == SolverAction::Press && hazard->dx < 120.f && alignment > 0.f) score -= 0.12f;
            if (action == SolverAction::Release && hazard->dx < 120.f && alignment < 0.f) score += 0.05f;
        }
        if (tabooPenalty >= 0.8f) {
            score += (strategyVariant == 0)
                ? (action == SolverAction::Release ? 0.25f : -0.10f)
                : (action == SolverAction::Press ? 0.25f : -0.10f);
        }
        return std::clamp(score - tabooPenalty, -4.f, 4.f);
    }

    float GamemodePolicy::scoreAction(
        PlayerSnapshot const& player,
        ScanResult const& scan,
        SolverAction action,
        float tabooPenalty,
        std::uint8_t strategyVariant
    ) noexcept {
        const auto allowed = GamemodePolicy::candidates(player, scan, tabooPenalty, strategyVariant);
        if (action == SolverAction::Press && !allowed.allowPress) return -4.f;
        if (action == SolverAction::Release && !allowed.allowRelease) return -4.f;

        float score = scoreForHazard(player, scan.getNearestHazard(), action, tabooPenalty, strategyVariant);
        score += action == SolverAction::Press ? allowed.pressPrior : allowed.releasePrior;
        const auto* solid = scan.getNearestSolid();
        if (solid && solid->dx < 90.f && action == SolverAction::Press && !player.grounded && !scan.orbOverlap) {
            score -= 0.2f;
        }
        return std::clamp(score, -4.f, 4.f);
    }
}