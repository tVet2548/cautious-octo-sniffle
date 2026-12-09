#pragma once

#include "ILLSolverAPI.hpp"

#include <cstdint>
#include <mutex>
#include <string>
#include <utility>

namespace illsolver {
    enum class FileAction : std::uint8_t {
        None,
        ImportReplay,
        ExportReplay,
    };

    struct FileRequest {
        FileAction action = FileAction::None;
        std::string name;
    };

    struct TelemetrySnapshot {
        std::uint64_t physicsStep = 0;
        std::uint32_t attempts = 0;
        std::uint32_t deaths = 0;
        float survivalPercent = 0.f;
        float cps = 0.f;
        bool player1Down = false;
        bool player2Down = false;
        std::string phase = "IDLE";
    };

    struct UISnapshot {
        api::Mode mode = api::Mode::Off;
        std::uint8_t turboSpeed = 1;
        bool tasOptimizer = false;
        bool dualMode = false;
        std::string replayName = "ill-solver";
        std::string status = "READY";
        TelemetrySnapshot telemetry{};
    };

    // UI state is shared by the popup, HUD and the later cognitive core.
    // All access is mutex-protected because exported API calls may originate
    // outside the game thread. UI nodes themselves are only touched on main.
    class UIState final {
    public:
        static UIState& get() {
            static UIState instance;
            return instance;
        }

        UISnapshot snapshot() const {
            std::lock_guard<std::mutex> lock(m_mutex);
            return m_state;
        }

        void setMode(api::Mode mode, std::string status = {}) {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_state.mode = mode;
            if (!status.empty()) m_state.status = std::move(status);
        }

        void setTurboSpeed(float value) {
            std::lock_guard<std::mutex> lock(m_mutex);
            const auto clamped = value < 1.f ? 1.f : (value > 20.f ? 20.f : value);
            m_state.turboSpeed = static_cast<std::uint8_t>(clamped + .5f);
        }

        void setTasOptimizer(bool enabled) {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_state.tasOptimizer = enabled;
        }

        void setDualMode(bool enabled) {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_state.dualMode = enabled;
        }

        void setReplayName(std::string name) {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_state.replayName = std::move(name);
        }

        void setStatus(std::string status) {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_state.status = std::move(status);
        }

        void publishTelemetry(TelemetrySnapshot telemetry) {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_state.telemetry = std::move(telemetry);
        }

        void requestFileAction(FileAction action, std::string name) {
            std::lock_guard<std::mutex> lock(m_mutex);
            m_fileRequest.action = action;
            m_fileRequest.name = std::move(name);
        }

        bool consumeFileRequest(FileRequest& out) {
            std::lock_guard<std::mutex> lock(m_mutex);
            if (m_fileRequest.action == FileAction::None) return false;
            out = std::move(m_fileRequest);
            m_fileRequest = {};
            return true;
        }

    private:
        UIState() = default;
        mutable std::mutex m_mutex;
        UISnapshot m_state{};
        FileRequest m_fileRequest{};
    };
}
