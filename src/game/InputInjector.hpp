#pragma once

#include "ILLCoreTypes.hpp"
#include "ILLPlatformBudget.hpp"

#include <Geode/Result.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

class PlayLayer;
class PlayerObject;

namespace illsolver::game {
    class InputInjector final {
    public:
        void loadReplay(ReplayData replay, std::uint64_t startStep);
        void stopReplay(PlayLayer* layer);
        void rewindReplay(PlayLayer* layer, std::uint64_t startStep);
        void applyReplayStep(PlayLayer* layer, std::uint64_t step);
        void applyPolicy(PlayLayer* layer, std::uint8_t player, SolverAction action, bool oneShot, std::uint64_t step);
        void releaseAll(PlayLayer* layer);
        void reset() noexcept;

        bool replayLoaded() const noexcept { return m_replayLoaded; }
        bool replayFinished() const noexcept { return m_replayLoaded && m_replayCursor >= m_playbackInputs.size(); }
        bool isDown(std::uint8_t player, ReplayButton button) const noexcept;
        std::uint32_t cps(std::uint64_t currentStep) const noexcept;
        std::vector<InputEvent> const& recordedInputs() const noexcept { return m_recorded; }
        bool recordingOverflowed() const noexcept { return m_recordingOverflow; }

    private:
        using ButtonStates = std::array<bool, 4>;
        bool setButton(PlayLayer* layer, std::uint8_t player, ReplayButton button, bool pressed, std::uint64_t step, bool record);
        static PlayerObject* getPlayer(PlayLayer* layer, std::uint8_t player) noexcept;
        static bool dispatch(PlayerObject* player, ReplayButton button, bool pressed);
        void record(InputEvent const& event);

        std::array<ButtonStates, 2> m_down{};
        std::array<bool, 2> m_releasePulseNextStep{};
        std::array<bool, 2> m_oneShotLatched{};
        std::vector<InputEvent> m_playbackInputs;
        std::vector<InputEvent> m_recorded;
        std::size_t m_replayCursor = 0;
        std::uint64_t m_replayStartStep = 0;
        bool m_replayLoaded = false;
        bool m_replayFinishedLogged = false;
        bool m_recordingOverflow = false;
    };
}
