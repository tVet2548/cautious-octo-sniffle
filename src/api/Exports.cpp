#define GEODE_DEFINE_EVENT_EXPORTS
#include "ILLSolverAPI.hpp"

#include "ILLDiagnosticLog.hpp"
#include "ILLUIState.hpp"
#include "core/SolverEngine.hpp"
#include "replay/JsonReplayManager.hpp"

#include <utility>

namespace illsolver::api {
    geode::Result<void> setMode(Mode mode) {
        UIState::get().setMode(mode, mode == Mode::Off
            ? "API: OFF"
            : mode == Mode::SmartSolvePractice
                ? "API: SMART / PRACTICE"
                : "API: AUTO / NORMAL");
        if (mode == Mode::SmartSolvePractice) core::SolverEngine::get().requestStartSearch();
        if (mode == Mode::Off) core::SolverEngine::get().requestStopSearch();
        ILL_LOG_INFO("External API set solver mode to {}", static_cast<int>(mode));
        return geode::Ok();
    }

    geode::Result<void> loadReplayJson(std::string const& json) {
        auto replay = replay::JsonReplayManager::parse(json);
        if (replay.isErr()) {
            ILL_LOG_ERROR("External API replay payload rejected: {}", replay.unwrapErr());
            return geode::Err(replay.unwrapErr());
        }
        auto queued = core::SolverEngine::get().queueReplay(std::move(replay).unwrap());
        if (queued.isErr()) return geode::Err(queued.unwrapErr());
        UIState::get().setStatus("API REPLAY QUEUED");
        ILL_LOG_INFO("External API queued an in-memory replay payload");
        return geode::Ok();
    }

    geode::Result<void> startSearch() {
        UIState::get().setMode(Mode::SmartSolvePractice, "API: SEARCH REQUESTED");
        core::SolverEngine::get().requestStartSearch();
        ILL_LOG_INFO("External API requested Smart Solve");
        return geode::Ok();
    }

    geode::Result<void> stopSearch() {
        UIState::get().setMode(Mode::Off, "API: STOP REQUESTED");
        core::SolverEngine::get().requestStopSearch();
        ILL_LOG_INFO("External API requested solver stop");
        return geode::Ok();
    }

    bool isSearchActive() {
        return core::SolverEngine::get().isSearchActive();
    }
}
