#pragma once

#include "ILLCoreTypes.hpp"

#include <Geode/Enums.hpp>
#include <Geode/binding/PlayLayer.hpp>
#include <Geode/binding/PlayerObject.hpp>

namespace illsolver::brain {
    class SpatialScanner final {
    public:
        static constexpr float kLookaheadUnits = 500.f;
        static ScanResult scan(PlayLayer* layer, PlayerObject* player);
        static PlayerSnapshot snapshot(PlayerObject* player);

    private:
        static ObjectKind classify(GameObjectType type) noexcept;
    };
}
