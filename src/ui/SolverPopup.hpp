#pragma once

#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/SliderNode.hpp>
#include <Geode/ui/TextInput.hpp>

#include "ILLUIState.hpp"

#include <array>

namespace illsolver::ui {
    class SolverPopup final : public geode::Popup {
    protected:
        bool init();

    private:
        std::array<geode::Button*, 3> m_modeButtons{};
        geode::Button* m_tasButton = nullptr;
        geode::Button* m_dualButton = nullptr;
        geode::Label* m_stateLabel = nullptr;
        geode::Label* m_turboLabel = nullptr;
        geode::Label* m_statusLabel = nullptr;
        geode::SliderNode* m_turboSlider = nullptr;
        geode::TextInput* m_replayName = nullptr;

        geode::Button* addButton(
            std::string text,
            cocos2d::CCPoint const& position,
            float touchMultiplier,
            geode::Button::ButtonCallback callback
        );
        geode::Label* addLabel(
            std::string text,
            cocos2d::CCPoint const& position,
            float scale
        );
        void selectMode(api::Mode mode);
        void toggleTas();
        void toggleDual();
        void refreshLabels();
        void queueFileAction(FileAction action);

    public:
        static SolverPopup* create();
        void showPopup();
    };

    void openSolverPopup();
}
