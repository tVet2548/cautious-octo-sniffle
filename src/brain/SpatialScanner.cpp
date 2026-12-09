#include "SpatialScanner.hpp"

#include <Geode/binding/GameObject.hpp>
#include <Geode/Enums.hpp>

#include <algorithm>
#include <cmath>

namespace illsolver::brain {
    namespace {
        bool intersects(RectF const& a, RectF const& b) noexcept {
            return a.left <= b.right && a.right >= b.left
                && a.bottom <= b.top && a.top >= b.bottom;
        }

        RectF toRect(cocos2d::CCRect const& rect) noexcept {
            return {
                rect.origin.x,
                rect.origin.y,
                rect.origin.x + rect.size.width,
                rect.origin.y + rect.size.height,
            };
        }

        void updateNearest(ScanResult& out, std::int16_t& slot, std::uint16_t index, float dx) {
            if (slot < 0 || dx < out.objects[static_cast<std::size_t>(slot)].dx) {
                slot = static_cast<std::int16_t>(index);
            }
        }
    }

    ObjectKind SpatialScanner::classify(GameObjectType type) noexcept {
        switch (type) {
            case GameObjectType::Solid:
            case GameObjectType::Breakable:
            case GameObjectType::Slope:
                return ObjectKind::Solid;
            case GameObjectType::Hazard:
            case GameObjectType::AnimatedHazard:
                return ObjectKind::Hazard;
            case GameObjectType::YellowJumpRing:
            case GameObjectType::PinkJumpRing:
            case GameObjectType::GravityRing:
            case GameObjectType::GreenRing:
            case GameObjectType::DropRing:
            case GameObjectType::RedJumpRing:
            case GameObjectType::CustomRing:
            case GameObjectType::DashRing:
            case GameObjectType::GravityDashRing:
            case GameObjectType::SpiderOrb:
            case GameObjectType::TeleportOrb:
                return ObjectKind::Orb;
            case GameObjectType::YellowJumpPad:
            case GameObjectType::PinkJumpPad:
            case GameObjectType::GravityPad:
            case GameObjectType::RedJumpPad:
            case GameObjectType::SpiderPad:
                return ObjectKind::Pad;
            case GameObjectType::InverseGravityPortal:
            case GameObjectType::NormalGravityPortal:
            case GameObjectType::ShipPortal:
            case GameObjectType::CubePortal:
            case GameObjectType::InverseMirrorPortal:
            case GameObjectType::NormalMirrorPortal:
            case GameObjectType::BallPortal:
            case GameObjectType::RegularSizePortal:
            case GameObjectType::MiniSizePortal:
            case GameObjectType::UfoPortal:
            case GameObjectType::DualPortal:
            case GameObjectType::SoloPortal:
            case GameObjectType::WavePortal:
            case GameObjectType::RobotPortal:
            case GameObjectType::TeleportPortal:
            case GameObjectType::SpiderPortal:
            case GameObjectType::SwingPortal:
            case GameObjectType::GravityTogglePortal:
                return ObjectKind::Portal;
            default:
                return ObjectKind::Unknown;
        }
    }

    PlayerSnapshot SpatialScanner::snapshot(PlayerObject* player) {
        PlayerSnapshot out;
        if (!player) return out;

        const auto pos = player->getPosition();
        out.x = pos.x;
        out.y = pos.y;
        out.yVelocity = static_cast<float>(player->m_yVelocity);
        out.valid = true;
        out.grounded = player->m_isOnGround;
        out.dead = player->m_isDead;

        if (player->m_isShip) out.mode = GameMode::Ship;
        else if (player->m_isBird) out.mode = GameMode::Ufo;
        else if (player->m_isBall) out.mode = GameMode::Ball;
        else if (player->m_isDart) out.mode = GameMode::Wave;
        else if (player->m_isSwing) out.mode = GameMode::Swing;
        else if (player->m_isRobot) out.mode = GameMode::Robot;
        else if (player->m_isSpider) out.mode = GameMode::Spider;
        else out.mode = GameMode::Cube;
        return out;
    }

    ScanResult SpatialScanner::scan(PlayLayer* layer, PlayerObject* player) {
        ScanResult out;
        if (!layer || !player || !layer->m_objects) return out;

        const auto playerBounds = toRect(player->getObjectRect());
        const float playerX = player->getPositionX();
        const auto objectCount = layer->m_objects->count();
        for (unsigned int i = 0; i < objectCount; ++i) {
            auto* raw = layer->m_objects->objectAtIndex(i);
            if (!raw) continue;
            auto* object = static_cast<GameObject*>(raw);
            if (!object || object->m_isDisabled) continue;

            const auto pos = object->getPosition();
            const float dx = pos.x - playerX;
            if (dx < -32.f || dx > kLookaheadUnits) continue;

            const auto kind = classify(object->m_objectType);
            if (kind == ObjectKind::Unknown) continue;
            if (out.count >= out.objects.size()) {
                ++out.ignoredObjects;
                continue;
            }

            auto& item = out.objects[out.count];
            item.bounds = toRect(object->getObjectRect());
            item.kind = kind;
            item.objectId = object->m_objectID;
            item.dx = std::max(0.f, dx);

            const auto index = out.count;
            switch (kind) {
                case ObjectKind::Hazard:
                    updateNearest(out, out.nearestHazard, index, item.dx);
                    break;
                case ObjectKind::Solid:
                    updateNearest(out, out.nearestSolid, index, item.dx);
                    break;
                case ObjectKind::Orb:
                    updateNearest(out, out.nearestOrb, index, item.dx);
                    out.orbOverlap = out.orbOverlap || intersects(playerBounds, item.bounds);
                    break;
                default:
                    break;
            }
            ++out.count;
        }
        return out;
    }
}
