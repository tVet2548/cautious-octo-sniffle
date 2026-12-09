#pragma once

#include "ILLCoreTypes.hpp"
#include "brain/MctsPlanner.hpp"

#include <array>
#include <memory>

#include <Geode/Result.hpp>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string_view>

class PlayLayer;

namespace illsolver::core {
    class SolverEngine final {
    public:
        static SolverEngine& get();

        void onPhysicsBoundary(PlayLayer* layer);
        void onLevelExit(PlayLayer* layer);

        geode::Result<> queueReplay(ReplayData replay);
        void requestStartSearch() noexcept;
        void requestStopSearch() noexcept;
        bool isSearchActive() const noexcept { return m_searchActive.load(std::memory_order_relaxed); }

    private:
        SolverEngine() = default;
        void resetForLayer(PlayLayer* layer);
        void processFileRequest(PlayLayer* layer);
        void installPendingReplay(PlayLayer* layer);
        void startReplay(PlayLayer* layer, ReplayData replay);
        void exportCurrentReplay(PlayLayer* layer, std::string_view name);
        void publishTelemetry(PlayLayer* layer, PlayerSnapshot const& p1, PlayerSnapshot const& p2);
        void updateDeathMemory(PlayerSnapshot const& player, std::uint8_t playerIndex);
        void processPendingBacktrack(PlayLayer* layer, PlayerSnapshot const& p1, PlayerSnapshot const& p2);
        void runPracticePolicy(PlayLayer* layer, PlayerSnapshot const& p1, ScanResult const& scan1,
                               PlayerSnapshot const& p2, ScanResult const& scan2);
        void stopRuntime(PlayLayer* layer);

        std::mutex m_pendingMutex;
        std::optional<ReplayData> m_pendingReplay;
        std::uint64_t m_step = 0;
        std::uintptr_t m_layerIdentity = 0;
        std::uint32_t m_deathCount = 0;
        std::uint64_t m_observedSteps = 0;
        std::uint64_t m_aliveSteps = 0;
        std::array<bool, 2> m_wasDead{};
        std::array<std::int32_t, 2> m_backtrackCellX{0x7fffffff, 0x7fffffff};
        std::array<std::int32_t, 2> m_backtrackCellY{0x7fffffff, 0x7fffffff};
        std::array<std::uint8_t, 2> m_backtrackBand{};
        bool m_backtrackPending = false;
        bool m_autoPlayNeedsReset = false;
        std::uint8_t m_backtrackPendingPlayer = 1;
        std::array<SolverAction, 2> m_lastDecision{SolverAction::Release, SolverAction::Release};
        brain::MctsPlanner m_planner;
        std::uint64_t m_nextReplanStep = 0;
        std::atomic<bool> m_startRequested{false};
        std::atomic<bool> m_stopRequested{false};
        std::atomic<bool> m_searchActive{false};
    };
}
