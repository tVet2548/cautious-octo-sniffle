#include "SolverEngine.hpp"
#include "CheckpointBacktracker.hpp"

#include "ILLDiagnosticLog.hpp"
#include "ILLPlatformBudget.hpp"
#include "ILLUIState.hpp"
#include "brain/GamemodePolicy.hpp"
#include "brain/MctsPlanner.hpp"
#include "brain/SpatialScanner.hpp"
#include "brain/TASOptimizer.hpp"
#include "brain/TabooMemory.hpp"
#include "game/InputInjector.hpp"
#include "replay/JsonReplayManager.hpp"

#include <Geode/Geode.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/PlayerObject.hpp>

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

using namespace geode::prelude;

namespace illsolver::core {
    namespace {
        brain::TabooMemory& tabooMemory() {
            static brain::TabooMemory memory;
            return memory;
        }

        game::InputInjector& inputInjector() {
            static game::InputInjector injector;
            return injector;
        }

        bool isContinuousMode(GameMode mode) noexcept {
            return mode == GameMode::Ship || mode == GameMode::Wave || mode == GameMode::Swing;
        }

        std::uint32_t currentAttempts(PlayLayer* layer) noexcept {
            if (!layer || !layer->m_level) return 0;
            const auto attempts = layer->m_level->m_attempts.value();
            return static_cast<std::uint32_t>(std::max(0, static_cast<int>(attempts)));
        }

        std::int64_t currentLevelId(PlayLayer* layer) noexcept {
            if (!layer || !layer->m_level) return 0;
            return static_cast<std::int64_t>(layer->m_level->m_levelID.value());
        }
    }

    SolverEngine& SolverEngine::get() {
        static SolverEngine engine;
        return engine;
    }

    geode::Result<> SolverEngine::queueReplay(ReplayData replay) {
        if (replay.inputs.size() > platform::kReplayInputCap) return Err("Replay exceeds the active platform input cap");
        std::lock_guard lock(m_pendingMutex);
        m_pendingReplay = std::move(replay);
        return Ok();
    }

    void SolverEngine::requestStartSearch() noexcept {
        m_startRequested.store(true, std::memory_order_relaxed);
        m_stopRequested.store(false, std::memory_order_relaxed);
    }

    void SolverEngine::requestStopSearch() noexcept {
        m_stopRequested.store(true, std::memory_order_relaxed);
        m_startRequested.store(false, std::memory_order_relaxed);
    }

    void SolverEngine::resetForLayer(PlayLayer* layer) {
        m_layerIdentity = reinterpret_cast<std::uintptr_t>(layer);
        m_step = 0;
        m_deathCount = 0;
        m_observedSteps = 0;
        m_aliveSteps = 0;
        m_wasDead = {};
        m_backtrackCellX = {0x7fffffff, 0x7fffffff};
        m_backtrackCellY = {0x7fffffff, 0x7fffffff};
        m_backtrackBand = {};
        m_backtrackPending = false;
        m_autoPlayNeedsReset = false;
        m_backtrackPendingPlayer = 1;
        m_lastDecision = {SolverAction::Release, SolverAction::Release};
        m_nextReplanStep = 0;
        m_planner.reset();
        tabooMemory().clear();
        inputInjector().reset();
        m_searchActive.store(false, std::memory_order_relaxed);
        ILL_LOG_INFO("Attached Cognitive Core to PlayLayer {:p}", static_cast<void*>(layer));
    }

    void SolverEngine::installPendingReplay(PlayLayer* layer) {
        std::optional<ReplayData> pending;
        {
            std::lock_guard lock(m_pendingMutex);
            if (!m_pendingReplay) return;
            pending = std::move(m_pendingReplay);
            m_pendingReplay.reset();
        }
        startReplay(layer, std::move(*pending));
    }

    void SolverEngine::startReplay(PlayLayer* layer, ReplayData replay) {
        const auto levelId = currentLevelId(layer);
        if (replay.metadata.levelId != levelId) {
            UIState::get().setStatus("REPLAY LEVEL ID DOES NOT MATCH");
            ILL_LOG_ERROR("Replay level mismatch: replay={}, active={}", replay.metadata.levelId, levelId);
            return;
        }
        const bool activeDual = layer->m_player2 != nullptr;
        if (replay.metadata.dual != activeDual) {
            UIState::get().setStatus("REPLAY PLAYER TOPOLOGY DOES NOT MATCH");
            ILL_LOG_ERROR("Replay topology mismatch: replay dual={}, active dual={}",
                replay.metadata.dual, activeDual);
            return;
        }
        inputInjector().loadReplay(std::move(replay), m_step);
        m_autoPlayNeedsReset = true;
        UIState::get().setStatus("REPLAY LOADED / READY");
        ILL_LOG_INFO("Replay accepted for active level {} at step {}", levelId, m_step);
    }

    void SolverEngine::processFileRequest(PlayLayer* layer) {
        FileRequest request;
        if (!UIState::get().consumeFileRequest(request)) return;
        if (request.name.empty()) {
            UIState::get().setStatus("REPLAY NAME IS EMPTY");
            return;
        }

        if (request.action == FileAction::ImportReplay) {
            ILL_LOG_INFO("UI requested replay import: '{}'", request.name);
            auto replay = replay::JsonReplayManager::loadFile(request.name);
            if (replay.isErr()) {
                UIState::get().setStatus("IMPORT FAILED — CHECK GEODE LOG");
                ILL_LOG_ERROR("Replay import failed: {}", replay.unwrapErr());
                return;
            }
            startReplay(layer, std::move(replay).unwrap());
            return;
        }

        if (request.action == FileAction::ExportReplay) {
            exportCurrentReplay(layer, request.name);
        }
    }

    void SolverEngine::exportCurrentReplay(PlayLayer* layer, std::string_view name) {
        if (!layer || !layer->m_level) {
            UIState::get().setStatus("NO ACTIVE LEVEL TO EXPORT");
            return;
        }
        ReplayData replay;
        replay.metadata.levelId = currentLevelId(layer);
        replay.metadata.levelName = layer->m_level->m_levelName;
        replay.metadata.gdVersion = "2.2091";
        replay.metadata.physicsHz = 240;
        replay.metadata.dual = layer->m_player2 != nullptr;
        replay.metadata.attempts = currentAttempts(layer);
        replay.metadata.solver = "ill-auto-solver-cognitive";
        replay.inputs = inputInjector().recordedInputs();
        if (UIState::get().snapshot().tasOptimizer) {
            const auto report = brain::TASOptimizer::optimize(replay);
            ILL_LOG_INFO("TAS optimizer: {} -> {} transitions (removed {} duplicate state writes)",
                report.before, report.after, report.removedRedundantTransitions);
        }

        auto result = replay::JsonReplayManager::saveFile(name, replay);
        if (result.isErr()) {
            UIState::get().setStatus("EXPORT FAILED — CHECK GEODE LOG");
            ILL_LOG_ERROR("Replay export failed: {}", result.unwrapErr());
            return;
        }
        UIState::get().setStatus("REPLAY EXPORTED");
        ILL_LOG_INFO("Replay export completed: '{}' ({} transitions)", name, replay.inputs.size());
    }

    void SolverEngine::updateDeathMemory(PlayerSnapshot const& player, std::uint8_t playerIndex) {
        const auto index = static_cast<std::size_t>(playerIndex - 1);
        if (!player.valid) return;
        if (player.dead && !m_wasDead[index]) {
            ++m_deathCount;
            tabooMemory().recordDeath(player.x, player.y, player.mode, playerIndex, m_step);
            const auto observation = tabooMemory().observe(player.x, player.y, player.mode, playerIndex, m_step);
            ILL_LOG_WARN("Player {} died at ({:.1f}, {:.1f}), mode={}, local deaths={}",
                playerIndex, player.x, player.y, static_cast<int>(player.mode), observation.deaths);
            if (observation.taboo) {
                UIState::get().setStatus("TABOO ZONE — ALTERING POLICY");
                ILL_LOG_WARN("Taboo zone reached for player {} at grid ({}, {}); strategy variant={}",
                    playerIndex, static_cast<int>(player.x / 24.f), static_cast<int>(player.y / 24.f), observation.strategyVariant);
            }

            // Queue checkpoint work for a later live boundary. Do not mutate
            // PlayLayer's checkpoint array while its PlayerObject is dying.
            const auto cellX = static_cast<std::int32_t>(std::floor(player.x / 24.f));
            const auto cellY = static_cast<std::int32_t>(std::floor(player.y / 24.f));
            if (cellX != m_backtrackCellX[index] || cellY != m_backtrackCellY[index]) {
                m_backtrackCellX[index] = cellX;
                m_backtrackCellY[index] = cellY;
                m_backtrackBand[index] = 0;
            }
            const auto band = static_cast<std::uint8_t>(observation.deaths / 60u);
            if (playerIndex == 1 && band > m_backtrackBand[index] && band > 0) {
                m_backtrackBand[index] = band;
                m_backtrackPending = true;
                m_backtrackPendingPlayer = playerIndex;
                ILL_LOG_WARN("Checkpoint backtrack queued after {} deaths in one spatial cell", observation.deaths);
            }
            m_lastDecision[index] = SolverAction::Release;
        }
        m_wasDead[index] = player.dead;
    }

    void SolverEngine::processPendingBacktrack(PlayLayer* layer, PlayerSnapshot const& p1, PlayerSnapshot const& p2) {
        if (!m_backtrackPending || !layer || !layer->m_isPracticeMode) return;
        if (!p1.valid || p1.dead || (p2.valid && p2.dead)) return;

        m_backtrackPending = false;
        auto* mod = Mod::get();
        if (!mod || !mod->getSettingValue<bool>("checkpoint-backtracking")) {
            ILL_LOG_INFO("Checkpoint backtracking skipped because its setting is disabled");
            return;
        }

        const auto report = CheckpointBacktracker::removeRecent(layer, 2);
        if (report.removed > 0) {
            UIState::get().setStatus(fmt::format("BACKTRACKED {} CHECKPOINTS", report.removed));
            ILL_LOG_WARN("Solver backed up player {} by {} checkpoint(s); {} remain",
                m_backtrackPendingPlayer, report.removed, report.after);
        } else {
            ILL_LOG_WARN("Checkpoint backtrack request had no removable checkpoint");
        }
    }

    void SolverEngine::runPracticePolicy(
        PlayLayer* layer,
        PlayerSnapshot const& p1,
        ScanResult const& scan1,
        PlayerSnapshot const& p2,
        ScanResult const& scan2
    ) {
        if (!layer) return;
        auto const ui = UIState::get().snapshot();
        const bool runP2 = ui.dualMode && p2.valid;

        if (m_step >= m_nextReplanStep) {
            const auto turbo = std::clamp<std::uint32_t>(ui.turboSpeed, 1u, 20u);
            const auto iterationBudget = std::max<std::uint32_t>(1u,
                static_cast<std::uint32_t>((platform::kMctsIterationBudget * turbo + 19u) / 20u));
            const auto replanInterval = std::max<std::uint64_t>(1u,
                4u - static_cast<std::uint64_t>((turbo - 1u) / 5u));
            const auto obs1 = tabooMemory().observe(p1.x, p1.y, p1.mode, 1, m_step);
            auto result1 = m_planner.choose(p1, scan1, tabooMemory(), 1, m_step, iterationBudget);
            m_lastDecision[0] = result1.action;
            if (result1.nodes == 0 || result1.iterations == 0) {
                ILL_LOG_WARN("MCTS planner produced a bounded fallback for P1 at step {}", m_step);
            } else {
                ILL_LOG_DEBUG("MCTS P1: action={}, confidence={:.3f}, nodes={}, iterations={}, taboo={}",
                    static_cast<int>(result1.action), result1.confidence, result1.nodes, result1.iterations, obs1.taboo);
            }

            if (runP2) {
                const auto obs2 = tabooMemory().observe(p2.x, p2.y, p2.mode, 2, m_step);
                auto result2 = m_planner.choose(p2, scan2, tabooMemory(), 2, m_step, iterationBudget);
                m_lastDecision[1] = result2.action;
                ILL_LOG_DEBUG("MCTS P2: action={}, confidence={:.3f}, nodes={}, iterations={}, taboo={}",
                    static_cast<int>(result2.action), result2.confidence, result2.nodes, result2.iterations, obs2.taboo);
            } else {
                m_lastDecision[1] = SolverAction::Release;
            }
            m_nextReplanStep = m_step + replanInterval;
        }

        const bool p1OneShot = !isContinuousMode(p1.mode);
        inputInjector().applyPolicy(layer, 1, m_lastDecision[0], p1OneShot, m_step);
        if (runP2) {
            const bool p2OneShot = !isContinuousMode(p2.mode);
            inputInjector().applyPolicy(layer, 2, m_lastDecision[1], p2OneShot, m_step);
        } else {
            inputInjector().applyPolicy(layer, 2, SolverAction::Release, true, m_step);
        }
    }

    void SolverEngine::publishTelemetry(PlayLayer* layer, PlayerSnapshot const&, PlayerSnapshot const&) {
        TelemetrySnapshot telemetry;
        telemetry.physicsStep = m_step;
        telemetry.attempts = currentAttempts(layer);
        telemetry.deaths = m_deathCount;
        telemetry.survivalPercent = m_observedSteps
            ? (100.f * static_cast<float>(m_aliveSteps) / static_cast<float>(m_observedSteps))
            : 0.f;
        telemetry.cps = static_cast<float>(inputInjector().cps(m_step));
        telemetry.player1Down = inputInjector().isDown(1, ReplayButton::Jump);
        telemetry.player2Down = inputInjector().isDown(2, ReplayButton::Jump);
        telemetry.phase = m_searchActive.load(std::memory_order_relaxed)
            ? "COGNITIVE / PRACTICE"
            : inputInjector().replayLoaded() ? "REPLAY" : "OBSERVING";
        UIState::get().publishTelemetry(std::move(telemetry));
    }

    void SolverEngine::stopRuntime(PlayLayer* layer) {
        inputInjector().stopReplay(layer);
        inputInjector().releaseAll(layer);
        m_searchActive.store(false, std::memory_order_relaxed);
        m_lastDecision = {SolverAction::Release, SolverAction::Release};
        ILL_LOG_INFO("Solver runtime stopped at physics step {}", m_step);
    }

    void SolverEngine::onPhysicsBoundary(PlayLayer* layer) {
        if (!layer) return;
        const auto identity = reinterpret_cast<std::uintptr_t>(layer);
        if (identity != m_layerIdentity) resetForLayer(layer);

        ++m_step;
        installPendingReplay(layer);
        processFileRequest(layer);

        if (m_startRequested.exchange(false, std::memory_order_relaxed)) {
            UIState::get().setMode(api::Mode::SmartSolvePractice, "SEARCH REQUESTED");
            ILL_LOG_INFO("External API requested Smart Solve");
        }
        if (m_stopRequested.exchange(false, std::memory_order_relaxed)) {
            UIState::get().setMode(api::Mode::Off, "STOP REQUESTED");
        }

        const auto ui = UIState::get().snapshot();
        if (ui.mode == api::Mode::Off) {
            if (m_searchActive.load(std::memory_order_relaxed) || inputInjector().replayLoaded()) stopRuntime(layer);
            else inputInjector().releaseAll(layer);
            publishTelemetry(layer, {}, {});
            return;
        }

        auto* player1 = layer->m_player1;
        auto* player2 = layer->m_player2;
        auto p1 = brain::SpatialScanner::snapshot(player1);
        auto p2 = brain::SpatialScanner::snapshot(player2);
        if (p1.valid) {
            ++m_observedSteps;
            if (!p1.dead) ++m_aliveSteps;
        }
        updateDeathMemory(p1, 1);
        updateDeathMemory(p2, 2);

        if (ui.mode == api::Mode::AutoPlayNormal) {
            m_searchActive.store(false, std::memory_order_relaxed);
            if (layer->m_isPracticeMode) {
                inputInjector().releaseAll(layer);
                UIState::get().setStatus("AUTO-PLAY NORMAL REQUIRES NORMAL MODE");
                ILL_LOG_WARN("Normal replay refused while Practice Mode is active");
                publishTelemetry(layer, p1, p2);
                return;
            }
            if (!inputInjector().replayLoaded()) {
                UIState::get().setStatus("LOAD A REPLAY TO PLAY");
            } else if (m_autoPlayNeedsReset) {
                // The replay stores absolute level-relative physics steps.
                // Restart through the verified PlayLayer method so its timeline
                // and the recorded input steps share the same origin.
                m_autoPlayNeedsReset = false;
                inputInjector().releaseAll(layer);
                layer->resetLevelFromStart();
                m_step = 0;
                m_deathCount = 0;
                m_observedSteps = 0;
                m_aliveSteps = 0;
                m_wasDead = {};
                m_backtrackPending = false;
                inputInjector().rewindReplay(layer, 0);
                inputInjector().applyReplayStep(layer, 0);
                UIState::get().setStatus("LEVEL RESET — REPLAY ARMED");
                ILL_LOG_INFO("Normal replay restarted level from the beginning");
                const auto resetP1 = brain::SpatialScanner::snapshot(layer->m_player1);
                const auto resetP2 = brain::SpatialScanner::snapshot(layer->m_player2);
                publishTelemetry(layer, resetP1, resetP2);
                return;
            } else {
                inputInjector().applyReplayStep(layer, m_step);
                if (inputInjector().replayFinished()) UIState::get().setStatus("REPLAY FINISHED");
            }
            publishTelemetry(layer, p1, p2);
            return;
        }

        if (ui.mode == api::Mode::SmartSolvePractice) {
            if (!layer->m_isPracticeMode) {
                stopRuntime(layer);
                UIState::get().setStatus("SMART SOLVE REQUIRES PRACTICE MODE");
                ILL_LOG_WARN("Smart Solve refused: active PlayLayer is not in Practice Mode");
                publishTelemetry(layer, p1, p2);
                return;
            }
            if (!p1.valid || p1.dead) {
                inputInjector().applyPolicy(layer, 1, SolverAction::Release, true, m_step);
                if (p2.valid) inputInjector().applyPolicy(layer, 2, SolverAction::Release, true, m_step);
                publishTelemetry(layer, p1, p2);
                return;
            }

            processPendingBacktrack(layer, p1, p2);
            m_searchActive.store(true, std::memory_order_relaxed);
            const auto scan1 = brain::SpatialScanner::scan(layer, player1);
            const auto scan2 = p2.valid ? brain::SpatialScanner::scan(layer, player2) : ScanResult{};
            p1.orbOverlap = scan1.orbOverlap;
            p2.orbOverlap = scan2.orbOverlap;
            runPracticePolicy(layer, p1, scan1, p2, scan2);
            UIState::get().setStatus("SCANNING / MCTS POLICY ACTIVE");
            publishTelemetry(layer, p1, p2);
            return;
        }
        publishTelemetry(layer, p1, p2);
    }

    void SolverEngine::onLevelExit(PlayLayer* layer) {
        if (layer && reinterpret_cast<std::uintptr_t>(layer) == m_layerIdentity) {
            inputInjector().releaseAll(layer);
            inputInjector().reset();
            m_layerIdentity = 0;
            m_searchActive.store(false, std::memory_order_relaxed);
            m_wasDead = {};
            m_observedSteps = 0;
            m_aliveSteps = 0;
            m_backtrackCellX = {0x7fffffff, 0x7fffffff};
            m_backtrackCellY = {0x7fffffff, 0x7fffffff};
            m_backtrackBand = {};
            m_backtrackPending = false;
            m_autoPlayNeedsReset = false;
            m_lastDecision = {SolverAction::Release, SolverAction::Release};
            ILL_LOG_INFO("Detached Cognitive Core from PlayLayer");
        }
    }
}
