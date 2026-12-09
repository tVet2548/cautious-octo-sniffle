#include "brain/GamemodePolicy.hpp"
#include "brain/MctsPlanner.hpp"
#include "brain/TabooMemory.hpp"
#include "brain/TASOptimizer.hpp"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <utility>

int main() {
    using namespace illsolver;
    using namespace illsolver::brain;

    // A location becomes taboo on the third death and expires after 90 seconds
    // of nominal 240 Hz physics-step time.
    TabooMemory taboo;
    taboo.recordDeath(120.f, 240.f, GameMode::Wave, 1, 100);
    assert(!taboo.observe(120.f, 240.f, GameMode::Wave, 1, 100).taboo);
    taboo.recordDeath(120.f, 240.f, GameMode::Wave, 1, 200);
    assert(!taboo.observe(120.f, 240.f, GameMode::Wave, 1, 200).taboo);
    taboo.recordDeath(120.f, 240.f, GameMode::Wave, 1, 300);
    assert(taboo.observe(120.f, 240.f, GameMode::Wave, 1, 300).taboo);
    assert(!taboo.observe(120.f, 240.f, GameMode::Wave, 1, 300 + 240u * 90u + 1u).taboo);

    // Record after expiry must start a fresh counter, not inherit a taboo count.
    taboo.recordDeath(120.f, 240.f, GameMode::Wave, 1, 300 + 240u * 90u + 2u);
    assert(taboo.observe(120.f, 240.f, GameMode::Wave, 1, 300 + 240u * 90u + 2u).deaths == 1);

    // Exercise the fixed hash table across many keys (including collision
    // chains) without growing its storage.
    TabooMemory hashed;
    for (std::int32_t i = 0; i < 512; ++i) {
        const float x = static_cast<float>(i * 24);
        const float y = static_cast<float>((i % 19) * 24);
        hashed.recordDeath(x, y, GameMode::Cube, 1, static_cast<std::uint64_t>(i + 1));
    }
    assert(hashed.size() == 512);
    for (std::int32_t i = 0; i < 512; ++i) {
        const float x = static_cast<float>(i * 24);
        const float y = static_cast<float>((i % 19) * 24);
        assert(hashed.observe(x, y, GameMode::Cube, 1, 1000).deaths == 1);
    }

    // Expiring an entry must leave an open-addressing tombstone. Find two
    // distinct cells with the same initial bucket so the second cell sits
    // behind the first in the probe chain.
    auto tabooHash = [](std::int32_t x, std::int32_t y) {
        std::uint32_t value = static_cast<std::uint32_t>(x) * 0x9E3779B1u;
        const auto uy = static_cast<std::uint32_t>(y);
        value ^= (uy << 16u) | (uy >> 16u);
        value ^= static_cast<std::uint32_t>(GameMode::Cube) * 0x85EBCA6Bu;
        value ^= 0xC2B2AE35u;
        value ^= value >> 16u;
        value *= 0x7FEB352Du;
        value ^= value >> 15u;
        return static_cast<std::size_t>(value) % platform::kTabooEntryCap;
    };
    std::unordered_map<std::size_t, std::pair<std::int32_t, std::int32_t>> firstByBucket;
    std::pair<std::int32_t, std::int32_t> collisionA{};
    std::pair<std::int32_t, std::int32_t> collisionB{};
    bool collisionFound = false;
    for (std::int32_t x = 1; x < static_cast<std::int32_t>(platform::kTabooEntryCap * 4u) && !collisionFound; ++x) {
        const std::pair<std::int32_t, std::int32_t> cell{x, (x * 37) % 4093};
        const auto bucket = tabooHash(cell.first, cell.second);
        const auto [it, inserted] = firstByBucket.emplace(bucket, cell);
        if (!inserted && it->second != cell) {
            collisionA = it->second;
            collisionB = cell;
            collisionFound = true;
        }
    }
    assert(collisionFound);
    TabooMemory tombstoneChain;
    const auto worldX = [](std::int32_t cell) { return static_cast<float>(cell * 24); };
    tombstoneChain.recordDeath(worldX(collisionA.first), worldX(collisionA.second), GameMode::Cube, 1, 100);
    tombstoneChain.recordDeath(worldX(collisionB.first), worldX(collisionB.second), GameMode::Cube, 1, 200);
    constexpr std::uint64_t expiryStep = 100u + 240u * 90u + 1u;
    tombstoneChain.recordDeath(worldX(collisionA.first), worldX(collisionA.second), GameMode::Cube, 1, expiryStep);
    assert(tombstoneChain.size() == 2);
    assert(tombstoneChain.observe(worldX(collisionA.first), worldX(collisionA.second), GameMode::Cube, 1, expiryStep).deaths == 1);
    assert(tombstoneChain.observe(worldX(collisionB.first), worldX(collisionB.second), GameMode::Cube, 1, expiryStep).deaths == 1);

    PlayerSnapshot player;
    player.valid = true;
    player.x = 100.f;
    player.y = 100.f;
    player.grounded = false;
    player.mode = GameMode::Cube;

    ScanResult scan;
    scan.count = 2;
    scan.nearestHazard = 0;
    scan.nearestOrb = 1;
    scan.objects[0].kind = ObjectKind::Hazard;
    scan.objects[0].dx = 80.f;
    scan.objects[0].bounds = {160.f, 50.f, 180.f, 140.f};
    scan.objects[1].kind = ObjectKind::Orb;
    scan.objects[1].bounds = {98.f, 94.f, 116.f, 116.f};

    auto candidates = GamemodePolicy::candidates(player, scan, 0.f, 0);
    assert(!candidates.allowPress); // airborne cube cannot generate blind jumps
    player.orbOverlap = true;
    candidates = GamemodePolicy::candidates(player, scan, 0.f, 0);
    assert(candidates.allowPress); // an active orb interaction is a valid branch

    player.grounded = true;
    player.orbOverlap = false;
    MctsPlanner planner;
    const auto decision = planner.choose(player, scan, taboo, 1, 300, 24);
    assert(decision.iterations > 0);
    assert(decision.nodes >= 3);
    assert(decision.nodes <= platform::kMctsNodeCap);
    assert(decision.confidence >= 0.f && decision.confidence <= 1.f);

    ReplayData replay;
    replay.metadata.levelId = 1;
    replay.metadata.levelName = "smoke";
    replay.inputs = {
        {1, ReplayButton::Jump, true, 1},
        {1, ReplayButton::Jump, true, 1},
        {2, ReplayButton::Jump, false, 1},
        {3, ReplayButton::Left, true, 2},
        {4, ReplayButton::Left, false, 2},
    };
    replay.metadata.dual = true;
    const auto optimized = TASOptimizer::optimize(replay);
    assert(optimized.before == 5);
    assert(optimized.after == 4);
    assert(optimized.removedRedundantTransitions == 1);
    assert(replay.inputs[0].pressed && replay.inputs[1].step == 2 && !replay.inputs[1].pressed);
    assert(replay.inputs[2].player == 2 && replay.inputs[3].player == 2);
    return 0;
}
