#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace illsolver {
    enum class GameMode : std::uint8_t {
        Cube,
        Ship,
        Ball,
        Ufo,
        Wave,
        Robot,
        Spider,
        Swing,
        Unknown,
    };

    enum class ObjectKind : std::uint8_t {
        Unknown,
        Solid,
        Hazard,
        Orb,
        Pad,
        Portal,
    };

    enum class SolverAction : std::uint8_t {
        Release = 0,
        Press = 1,
    };

    enum class ReplayButton : std::uint8_t {
        Jump = 1,
        Left = 2,
        Right = 3,
    };

    struct RectF {
        float left = 0.f;
        float bottom = 0.f;
        float right = 0.f;
        float top = 0.f;

        float centerX() const noexcept { return (left + right) * .5f; }
        float centerY() const noexcept { return (bottom + top) * .5f; }
    };

    struct PlayerSnapshot {
        float x = 0.f;
        float y = 0.f;
        float yVelocity = 0.f;
        GameMode mode = GameMode::Unknown;
        bool valid = false;
        bool grounded = false;
        bool dead = false;
        bool orbOverlap = false;
    };

    struct ScannedObject {
        RectF bounds{};
        ObjectKind kind = ObjectKind::Unknown;
        std::int32_t objectId = 0;
        float dx = 0.f;
    };

    inline constexpr std::size_t kMaxScannedObjects = 256;

    struct ScanResult {
        std::array<ScannedObject, kMaxScannedObjects> objects{};
        std::uint16_t count = 0;
        std::int16_t nearestHazard = -1;
        std::int16_t nearestSolid = -1;
        std::int16_t nearestOrb = -1;
        bool orbOverlap = false;
        std::uint32_t ignoredObjects = 0;

        ScannedObject const* getNearestHazard() const noexcept {
            return nearestHazard >= 0 ? &objects[static_cast<std::size_t>(nearestHazard)] : nullptr;
        }
        ScannedObject const* getNearestSolid() const noexcept {
            return nearestSolid >= 0 ? &objects[static_cast<std::size_t>(nearestSolid)] : nullptr;
        }
        ScannedObject const* getNearestOrb() const noexcept {
            return nearestOrb >= 0 ? &objects[static_cast<std::size_t>(nearestOrb)] : nullptr;
        }
    };

    struct InputEvent {
        std::uint64_t step = 0;
        ReplayButton button = ReplayButton::Jump;
        bool pressed = false;
        std::uint8_t player = 1;
    };

    struct ReplayMetadata {
        std::int64_t levelId = 0;
        std::string levelName;
        std::string gdVersion = "2.2091";
        std::uint16_t physicsHz = 240;
        bool dual = false;
        std::uint32_t attempts = 0;
        std::string createdUtc;
        std::string solver = "ill-auto-solver-cognitive";
    };

    struct ReplayData {
        ReplayMetadata metadata{};
        std::vector<InputEvent> inputs;
    };

    struct PolicyCandidates {
        bool allowPress = true;
        bool allowRelease = true;
        float pressPrior = 0.f;
        float releasePrior = 0.f;
        bool oneShotPress = false;
    };
}
