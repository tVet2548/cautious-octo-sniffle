#include "CognitiveHUD.hpp"
#include "SolverPopup.hpp"

#include "ILLUIState.hpp"
#include "ILLDiagnosticLog.hpp"
#include "../core/SolverEngine.hpp"

#include <Geode/Geode.hpp>
#include <Geode/loader/Priority.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/ui/Button.hpp>

using namespace geode::prelude;

class $modify(ILLAutoSolverPauseLayer, PauseLayer) {
    static void onModify(auto& self) {
        if (!self.setHookPriority("PauseLayer::customSetup", Priority::VeryLate)) {
            ILL_LOG_WARN("Unable to set PauseLayer::customSetup hook priority");
        }
    }

    void customSetup() {
        PauseLayer::customSetup();
        if (this->getChildByID("ill-auto-solver.pause-button")) return;

        auto* director = CCDirector::sharedDirector();
        if (!director) return;
        const auto size = director->getWinSize();
        auto* button = Button::createWithLabel("ILL", "bigFont.fnt", [](Button*) {
            illsolver::ui::openSolverPopup();
        });
        if (!button) return;
        button->setTouchMultiplier(1.85f);
        button->setScale(.78f);
        button->setPosition({44.f, size.height - 42.f});
        button->setID("ill-auto-solver.pause-button");
        this->addChild(button, 1000);
    }

    void keyDown(cocos2d::enumKeyCodes key, double timestamp) {
        using cocos2d::enumKeyCodes;
        auto& state = illsolver::UIState::get();
        switch (key) {
            case enumKeyCodes::KEY_I:
                illsolver::ui::openSolverPopup();
                return;
            case enumKeyCodes::KEY_O:
                state.setMode(illsolver::api::Mode::Off, "HOTKEY: DISABLED");
                return;
            case enumKeyCodes::KEY_S:
                state.setMode(illsolver::api::Mode::SmartSolvePractice, "HOTKEY: SMART / PRACTICE");
                return;
            case enumKeyCodes::KEY_N:
                state.setMode(illsolver::api::Mode::AutoPlayNormal, "HOTKEY: AUTO / NORMAL");
                return;
            default:
                break;
        }
        PauseLayer::keyDown(key, timestamp);
    }
};

class $modify(ILLAutoSolverPlayLayer, PlayLayer) {
    struct Fields {
        illsolver::ui::CognitiveHUD* hud = nullptr;
    };

    void onEnterTransitionDidFinish() {
        PlayLayer::onEnterTransitionDidFinish();
        if (m_fields->hud) return;

        auto* hud = illsolver::ui::CognitiveHUD::create();
        if (!hud) return;
        auto* director = CCDirector::sharedDirector();
        if (!director) return;
        const auto size = director->getWinSize();
        hud->setPosition({12.f, size.height - 12.f});
        hud->setID("ill-auto-solver.cognitive-hud");
        this->addChild(hud, 10000);
        m_fields->hud = hud;
    }

    void onExit() {
        illsolver::core::SolverEngine::get().onLevelExit(this);
        m_fields->hud = nullptr;
        PlayLayer::onExit();
    }
};


// This is the game-layer command-processing boundary. The 2.2091 binding
// verifies the exact three-argument signature. Inject before the original
// command pass so PlayerObject::pushButton/releaseButton follows GD's path.
class $modify(ILLAutoSolverCommandLayer, GJBaseGameLayer) {
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        if (isLastTick) {
            auto* playLayer = PlayLayer::get();
            if (playLayer && static_cast<GJBaseGameLayer*>(playLayer) == this) {
                illsolver::core::SolverEngine::get().onPhysicsBoundary(playLayer);
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }
};
