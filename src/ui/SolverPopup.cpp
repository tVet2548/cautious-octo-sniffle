#include "SolverPopup.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <cmath>
#include <utility>

using namespace geode::prelude;

namespace illsolver::ui {
    SolverPopup* SolverPopup::create() {
        auto* ret = new SolverPopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool SolverPopup::init() {
        auto* director = CCDirector::sharedDirector();
        if (!director) return false;
        const auto visible = director->getWinSize();
        const float width = std::max(320.f, std::min(440.f, visible.width - 24.f));
        const float height = std::max(300.f, std::min(360.f, visible.height - 18.f));
        if (!Popup::init(width, height)) return false;

        this->setTitle("ILL AUTO-SOLVER");

        const auto content = m_mainLayer->getContentSize();
        const float cx = content.width * .5f;
        const float top = content.height;
        const float compactScale = std::clamp(
            std::min(content.width / 400.f, content.height / 340.f), .76f, 1.f
        );

        addLabel("COGNITIVE EDITION  /  GD 2.2091", {cx, top - 38.f * compactScale}, .36f * compactScale);
        m_statusLabel = addLabel("STATUS: READY", {cx, top - 66.f * compactScale}, .39f * compactScale);

        const float modeY = top - 112.f * compactScale;
        const float modeGap = std::min(116.f, content.width * .29f);
        m_modeButtons[0] = addButton("OFF", {cx - modeGap, modeY}, 1.55f, [this](Button*) {
            selectMode(api::Mode::Off);
        });
        m_modeButtons[1] = addButton("SMART", {cx, modeY}, 1.55f, [this](Button*) {
            selectMode(api::Mode::SmartSolvePractice);
        });
        m_modeButtons[2] = addButton("AUTO", {cx + modeGap, modeY}, 1.55f, [this](Button*) {
            selectMode(api::Mode::AutoPlayNormal);
        });
        for (auto* button : m_modeButtons) {
            if (button) button->setScale(.78f * compactScale);
        }

        m_turboLabel = addLabel("TURBO SPEED: 1x", {cx, top - 157.f * compactScale}, .42f * compactScale);
        m_turboSlider = SliderNode::create([this](SliderNode*, float value) {
            UIState::get().setTurboSpeed(value);
            refreshLabels();
        });
        if (m_turboSlider) {
            m_turboSlider->setMin(1.f);
            m_turboSlider->setMax(20.f);
            m_turboSlider->setSnapStep(1.f);
            m_turboSlider->setValue(static_cast<float>(UIState::get().snapshot().turboSpeed));
            m_turboSlider->setContentSize({content.width * .70f, 34.f * compactScale});
            m_turboSlider->setPosition({cx, top - 184.f * compactScale});
            m_mainLayer->addChild(m_turboSlider);
        }

        m_tasButton = addButton("TOGGLE TAS", {cx - content.width * .22f, top - 229.f * compactScale}, 1.65f, [this](Button*) {
            toggleTas();
        });
        m_dualButton = addButton("TOGGLE DUAL", {cx + content.width * .22f, top - 229.f * compactScale}, 1.65f, [this](Button*) {
            toggleDual();
        });
        m_stateLabel = addLabel("TAS: OFF    DUAL: OFF", {cx, top - 251.f * compactScale}, .31f * compactScale);
        if (m_tasButton) m_tasButton->setScale(.78f * compactScale);
        if (m_dualButton) m_dualButton->setScale(.78f * compactScale);

        m_replayName = TextInput::create(content.width * .58f, "Replay file name", "bigFont.fnt");
        if (m_replayName) {
            m_replayName->setCommonFilter(CommonFilter::ID);
            m_replayName->setMaxCharCount(48);
            m_replayName->setString("ill-solver", false);
            m_replayName->setPosition({cx, top - 276.f * compactScale});
            m_mainLayer->addChild(m_replayName);
        }

        if (auto* importButton = addButton("IMPORT JSON", {cx - content.width * .20f, top - 319.f * compactScale}, 1.7f, [this](Button*) {
            queueFileAction(FileAction::ImportReplay);
        })) importButton->setScale(.76f * compactScale);
        if (auto* exportButton = addButton("EXPORT JSON", {cx + content.width * .20f, top - 319.f * compactScale}, 1.7f, [this](Button*) {
            queueFileAction(FileAction::ExportReplay);
        })) exportButton->setScale(.76f * compactScale);

        addLabel("TOUCH: TAP / DRAG   |   WINDOWS: I / O / S / N", {cx, 12.f * compactScale}, .28f * compactScale);
        refreshLabels();
        return true;
    }

    geode::Button* SolverPopup::addButton(
        std::string text,
        cocos2d::CCPoint const& position,
        float touchMultiplier,
        geode::Button::ButtonCallback callback
    ) {
        auto* button = geode::Button::createWithLabel(std::move(text), "bigFont.fnt", std::move(callback));
        if (!button) return nullptr;
        button->setTouchMultiplier(touchMultiplier);
        button->setScaleMultiplier(1.06f);
        button->setPosition(position);
        m_mainLayer->addChild(button, 2);
        return button;
    }

    geode::Label* SolverPopup::addLabel(
        std::string text,
        cocos2d::CCPoint const& position,
        float scale
    ) {
        auto* label = geode::Label::create(std::move(text), "bigFont.fnt");
        if (!label) return nullptr;
        label->setScale(scale);
        label->setPosition(position);
        m_mainLayer->addChild(label, 1);
        return label;
    }

    void SolverPopup::selectMode(api::Mode mode) {
        UIState::get().setMode(mode, mode == api::Mode::Off
            ? "SOLVER DISABLED"
            : mode == api::Mode::SmartSolvePractice
                ? "SMART SOLVE / PRACTICE"
                : "AUTO-PLAY / NORMAL");
        refreshLabels();
    }

    void SolverPopup::toggleTas() {
        const auto state = UIState::get().snapshot();
        UIState::get().setTasOptimizer(!state.tasOptimizer);
        refreshLabels();
    }

    void SolverPopup::toggleDual() {
        const auto state = UIState::get().snapshot();
        UIState::get().setDualMode(!state.dualMode);
        refreshLabels();
    }

    void SolverPopup::refreshLabels() {
        const auto state = UIState::get().snapshot();
        const auto mode = state.mode == api::Mode::Off ? "OFF"
            : state.mode == api::Mode::SmartSolvePractice ? "SMART / PRACTICE" : "AUTO / NORMAL";
        if (m_statusLabel) {
            m_statusLabel->setText("MODE: " + std::string(mode) + "   |   " + state.status);
            m_statusLabel->setMaxWidth(380.f);
        }
        if (m_turboLabel) {
            m_turboLabel->setText("TURBO SPEED: " + std::to_string(state.turboSpeed) + "x");
        }
        if (m_stateLabel) {
            m_stateLabel->setText(std::string("TAS: ") + (state.tasOptimizer ? "ON" : "OFF")
                + "    DUAL: " + (state.dualMode ? "ON" : "OFF"));
        }
    }

    void SolverPopup::queueFileAction(FileAction action) {
        if (!m_replayName) {
            UIState::get().setStatus("FILE INPUT UNAVAILABLE");
            refreshLabels();
            return;
        }
        const auto name = m_replayName->getString();
        if (name.empty()) {
            UIState::get().setStatus("ENTER A REPLAY NAME FIRST");
            refreshLabels();
            return;
        }
        UIState::get().setReplayName(name);
        UIState::get().requestFileAction(action, name);
        UIState::get().setStatus(action == FileAction::ImportReplay
            ? "IMPORT QUEUED FOR REPLAY MANAGER"
            : "EXPORT QUEUED FOR REPLAY MANAGER");
        refreshLabels();
    }

    void SolverPopup::showPopup() {
        this->show();
    }

    void openSolverPopup() {
        if (auto* popup = SolverPopup::create()) popup->showPopup();
    }
}
