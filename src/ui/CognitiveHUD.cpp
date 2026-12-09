#include "CognitiveHUD.hpp"
#include "ILLUIState.hpp"

#include <Geode/Geode.hpp>

#include <string>

using namespace geode::prelude;

namespace illsolver::ui {
    CognitiveHUD* CognitiveHUD::create() {
        auto* ret = new CognitiveHUD();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    bool CognitiveHUD::init() {
        if (!CCNode::init()) return false;
        setAnchorPoint({0.f, 1.f});
        m_text = Label::create("ILL SOLVER  |  OFF", "bigFont.fnt");
        if (!m_text) return false;
        m_text->setAnchorPoint({0.f, 1.f});
        m_text->setScale(.34f);
        m_text->setMaxWidth(340.f);
        m_text->setPosition({0.f, 0.f});
        addChild(m_text);
        scheduleUpdate();
        return true;
    }

    void CognitiveHUD::update(float dt) {
        m_refreshAccumulator += dt;
        if (m_refreshAccumulator < .10f) return;
        m_refreshAccumulator = 0.f;

        const auto state = UIState::get().snapshot();
        const auto& telemetry = state.telemetry;
        const char* mode = state.mode == api::Mode::Off ? "OFF"
            : state.mode == api::Mode::SmartSolvePractice ? "SMART"
            : "AUTO";
        const std::string p1 = telemetry.player1Down ? "DOWN" : "UP";
        const std::string p2 = telemetry.player2Down ? "DOWN" : "UP";
        const std::string text = "ILL  " + std::string(mode) + "  /  " + telemetry.phase
            + "\nSTEP " + std::to_string(telemetry.physicsStep)
            + "   CPS " + std::to_string(static_cast<int>(telemetry.cps + .5f))
            + "   P1 " + p1 + "   P2 " + p2
            + "\nSURVIVAL " + std::to_string(static_cast<int>(telemetry.survivalPercent + .5f))
            + "%   ATTEMPTS " + std::to_string(telemetry.attempts)
            + "   DEATHS " + std::to_string(telemetry.deaths);
        m_text->setText(text);
    }
}
