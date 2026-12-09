#pragma once

#include <Geode/cocos/base_nodes/CCNode.h>
#include <Geode/ui/Label.hpp>

namespace illsolver::ui {
    class CognitiveHUD final : public cocos2d::CCNode {
    public:
        static CognitiveHUD* create();
        void update(float dt) override;

    protected:
        bool init();

    private:
        geode::Label* m_text = nullptr;
        float m_refreshAccumulator = 0.f;
    };
}
