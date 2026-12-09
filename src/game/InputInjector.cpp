#include "InputInjector.hpp"

#include "ILLDiagnosticLog.hpp"

#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/PlayerObject.hpp>
#include <Geode/Enums.hpp>

#include <algorithm>

namespace illsolver::game {
    namespace {
        constexpr std::size_t buttonIndex(ReplayButton button) noexcept {
            return static_cast<std::size_t>(button);
        }
    }

    PlayerObject* InputInjector::getPlayer(PlayLayer* layer, std::uint8_t player) noexcept {
        if (!layer) return nullptr;
        if (player == 1) return layer->m_player1;
        if (player == 2) return layer->m_player2;
        return nullptr;
    }

    bool InputInjector::dispatch(PlayerObject* player, ReplayButton button, bool pressed) {
        if (!player || player->m_isDead) return false;
        switch (button) {
            case ReplayButton::Jump:
                return pressed ? player->pushButton(PlayerButton::Jump) : player->releaseButton(PlayerButton::Jump);
            case ReplayButton::Left:
                return pressed ? player->pushButton(PlayerButton::Left) : player->releaseButton(PlayerButton::Left);
            case ReplayButton::Right:
                return pressed ? player->pushButton(PlayerButton::Right) : player->releaseButton(PlayerButton::Right);
        }
        return false;
    }

    void InputInjector::record(InputEvent const& event) {
        if (m_recorded.size() >= platform::kReplayInputCap) {
            if (!m_recordingOverflow) {
                m_recordingOverflow = true;
                ILL_LOG_WARN("Replay recorder reached input cap ({})", platform::kReplayInputCap);
            }
            return;
        }
        m_recorded.push_back(event);
    }

    bool InputInjector::setButton(
        PlayLayer* layer,
        std::uint8_t player,
        ReplayButton button,
        bool pressed,
        std::uint64_t step,
        bool shouldRecord
    ) {
        if (player < 1 || player > 2) return false;
        const auto pIndex = static_cast<std::size_t>(player - 1);
        const auto bIndex = buttonIndex(button);
        if (bIndex >= m_down[pIndex].size()) return false;
        if (m_down[pIndex][bIndex] == pressed) return true;

        auto* target = getPlayer(layer, player);
        if (!target) {
            if (pressed) return false;
            m_down[pIndex][bIndex] = false;
            return true;
        }

        // Calling PlayerObject's verified button methods keeps the input on the
        // game's normal path, allowing recorder hooks to observe transitions.
        (void)dispatch(target, button, pressed);
        m_down[pIndex][bIndex] = pressed;
        if (shouldRecord) record({step, button, pressed, player});
        return true;
    }

    void InputInjector::loadReplay(ReplayData replay, std::uint64_t startStep) {
        m_playbackInputs = std::move(replay.inputs);
        m_replayCursor = 0;
        m_replayStartStep = startStep;
        m_replayLoaded = true;
        m_replayFinishedLogged = false;
        ILL_LOG_INFO("Replay armed at physics step {} with {} transitions", startStep, m_playbackInputs.size());
    }

    void InputInjector::rewindReplay(PlayLayer* layer, std::uint64_t startStep) {
        releaseAll(layer);
        m_replayCursor = 0;
        m_replayStartStep = startStep;
        m_replayFinishedLogged = false;
        if (m_replayLoaded) {
            ILL_LOG_INFO("Replay timeline rewound to physics step {}", startStep);
        }
    }

    void InputInjector::stopReplay(PlayLayer* layer) {
        releaseAll(layer);
        m_playbackInputs.clear();
        m_replayCursor = 0;
        m_replayStartStep = 0;
        m_replayLoaded = false;
        m_replayFinishedLogged = false;
    }

    void InputInjector::applyReplayStep(PlayLayer* layer, std::uint64_t step) {
        if (!m_replayLoaded || m_replayFinishedLogged || step < m_replayStartStep) return;
        const auto relativeStep = step - m_replayStartStep;
        while (m_replayCursor < m_playbackInputs.size()) {
            const auto& event = m_playbackInputs[m_replayCursor];
            if (event.step > relativeStep) break;
            if (event.step < relativeStep) {
                ILL_LOG_WARN("Replay input late by {} physics steps", relativeStep - event.step);
            }
            setButton(layer, event.player, event.button, event.pressed, step, false);
            ++m_replayCursor;
        }
        if (m_replayCursor >= m_playbackInputs.size()) {
            // A malformed or hand-authored replay may omit its final release.
            // Never leave a synthetic button held after the last transition.
            releaseAll(layer);
            m_replayFinishedLogged = true;
            ILL_LOG_INFO("Replay playback reached its final transition and released all buttons at step {}", step);
        }
    }

    void InputInjector::applyPolicy(
        PlayLayer* layer,
        std::uint8_t player,
        SolverAction action,
        bool oneShot,
        std::uint64_t step
    ) {
        if (player < 1 || player > 2) return;
        const auto index = static_cast<std::size_t>(player - 1);
        const bool pressed = action == SolverAction::Press;
        if (!pressed) {
            m_oneShotLatched[index] = false;
            m_releasePulseNextStep[index] = false;
            setButton(layer, player, ReplayButton::Jump, false, step, true);
            return;
        }

        if (oneShot) {
            // A cached policy decision can survive several physics boundaries.
            // Latch a one-shot request so the same decision cannot turn into an
            // unintended repeated jump/spam pulse. A new press is armed only
            // after the planner has explicitly returned Release.
            if (m_releasePulseNextStep[index]) {
                setButton(layer, player, ReplayButton::Jump, false, step, true);
                m_releasePulseNextStep[index] = false;
                return;
            }
            if (m_oneShotLatched[index]) return;
            m_oneShotLatched[index] = true;
            setButton(layer, player, ReplayButton::Jump, true, step, true);
            m_releasePulseNextStep[index] = true;
            return;
        }

        m_oneShotLatched[index] = false;
        m_releasePulseNextStep[index] = false;
        setButton(layer, player, ReplayButton::Jump, true, step, true);
    }

    void InputInjector::releaseAll(PlayLayer* layer) {
        for (std::uint8_t player = 1; player <= 2; ++player) {
            for (std::uint8_t button = 1; button <= 3; ++button) {
                setButton(layer, player, static_cast<ReplayButton>(button), false, 0, false);
            }
            m_releasePulseNextStep[static_cast<std::size_t>(player - 1)] = false;
            m_oneShotLatched[static_cast<std::size_t>(player - 1)] = false;
        }
    }

    bool InputInjector::isDown(std::uint8_t player, ReplayButton button) const noexcept {
        if (player < 1 || player > 2) return false;
        const auto index = buttonIndex(button);
        return index < m_down[player - 1].size() && m_down[player - 1][index];
    }

    std::uint32_t InputInjector::cps(std::uint64_t currentStep) const noexcept {
        std::uint32_t count = 0;
        for (auto it = m_recorded.rbegin(); it != m_recorded.rend(); ++it) {
            if (currentStep >= it->step && currentStep - it->step > 240u) break;
            if (it->pressed) ++count;
        }
        return count;
    }

    void InputInjector::reset() noexcept {
        m_down = {};
        m_releasePulseNextStep = {};
        m_oneShotLatched = {};
        m_playbackInputs.clear();
        m_recorded.clear();
        m_replayCursor = 0;
        m_replayStartStep = 0;
        m_replayLoaded = false;
        m_replayFinishedLogged = false;
        m_recordingOverflow = false;
    }
}
