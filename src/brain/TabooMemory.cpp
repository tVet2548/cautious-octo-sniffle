#include "TabooMemory.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace illsolver::brain {
    std::int32_t TabooMemory::quantize(float value) noexcept {
        if (!std::isfinite(value)) return 0;
        const double cell = std::floor(static_cast<double>(value) / 24.0);
        return static_cast<std::int32_t>(std::clamp(
            cell,
            static_cast<double>(std::numeric_limits<std::int32_t>::min()),
            static_cast<double>(std::numeric_limits<std::int32_t>::max())
        ));
    }

    std::size_t TabooMemory::hash(
        std::int32_t x, std::int32_t y, GameMode mode, std::uint8_t player
    ) noexcept {
        std::uint32_t value = static_cast<std::uint32_t>(x) * 0x9E3779B1u;
        const auto uy = static_cast<std::uint32_t>(y);
        value ^= (uy << 16u) | (uy >> 16u);
        value ^= static_cast<std::uint32_t>(mode) * 0x85EBCA6Bu;
        value ^= static_cast<std::uint32_t>(player) * 0xC2B2AE35u;
        value ^= value >> 16u;
        value *= 0x7FEB352Du;
        value ^= value >> 15u;
        return static_cast<std::size_t>(value) % platform::kTabooEntryCap;
    }

    TabooMemory::Entry* TabooMemory::find(
        std::int32_t x, std::int32_t y, GameMode mode, std::uint8_t player
    ) noexcept {
        const auto start = hash(x, y, mode, player);
        for (std::size_t probe = 0; probe < m_entries.size(); ++probe) {
            auto& entry = m_entries[(start + probe) % m_entries.size()];
            if (entry.deaths == 0 && !entry.tombstone) return nullptr;
            if (entry.deaths != 0 && !entry.tombstone
                && entry.cellX == x && entry.cellY == y
                && entry.mode == static_cast<std::uint8_t>(mode) && entry.player == player) {
                return &entry;
            }
        }
        return nullptr;
    }

    TabooMemory::Entry const* TabooMemory::find(
        std::int32_t x, std::int32_t y, GameMode mode, std::uint8_t player
    ) const noexcept {
        const auto start = hash(x, y, mode, player);
        for (std::size_t probe = 0; probe < m_entries.size(); ++probe) {
            auto const& entry = m_entries[(start + probe) % m_entries.size()];
            if (entry.deaths == 0 && !entry.tombstone) return nullptr;
            if (entry.deaths != 0 && !entry.tombstone
                && entry.cellX == x && entry.cellY == y
                && entry.mode == static_cast<std::uint8_t>(mode) && entry.player == player) {
                return &entry;
            }
        }
        return nullptr;
    }

    TabooMemory::Entry& TabooMemory::allocate(
        std::int32_t x, std::int32_t y, GameMode mode, std::uint8_t player
    ) noexcept {
        // Keep the open-addressed table below a 75% load factor. This gives
        // bounded lookup probes while still retaining a small fixed arena.
        if (m_size >= platform::kTabooActiveEntryCap) {
            Entry* oldest = nullptr;
            for (std::size_t n = 0; n < m_entries.size(); ++n) {
                const auto index = (m_replaceCursor + n) % m_entries.size();
                auto& candidate = m_entries[index];
                if (candidate.deaths && !candidate.tombstone
                    && (!oldest || candidate.lastStep < oldest->lastStep)) {
                    oldest = &candidate;
                }
            }
            if (oldest) {
                m_replaceCursor = (static_cast<std::size_t>(oldest - m_entries.data()) + 1u) % m_entries.size();
                *oldest = Entry{};
                oldest->tombstone = true;
                --m_size;
            }
        }

        const auto start = hash(x, y, mode, player);
        Entry* firstTombstone = nullptr;
        for (std::size_t probe = 0; probe < m_entries.size(); ++probe) {
            auto& candidate = m_entries[(start + probe) % m_entries.size()];
            if (candidate.tombstone && !firstTombstone) firstTombstone = &candidate;
            if (candidate.deaths == 0 && !candidate.tombstone) {
                auto* slot = firstTombstone ? firstTombstone : &candidate;
                slot->tombstone = false;
                ++m_size;
                return *slot;
            }
        }
        if (firstTombstone) {
            firstTombstone->tombstone = false;
            ++m_size;
            return *firstTombstone;
        }

        // With the configured 75% ceiling this is unreachable unless the
        // table invariants are corrupted. Keep a bounded deterministic fallback.
        auto& fallback = m_entries[start];
        fallback = Entry{};
        ++m_size;
        return fallback;
    }

    void TabooMemory::recordDeath(
        float x, float y, GameMode mode, std::uint8_t player, std::uint64_t step
    ) noexcept {
        const auto cellX = quantize(x);
        const auto cellY = quantize(y);
        auto* entry = find(cellX, cellY, mode, player);
        if (entry && step >= entry->lastStep && step - entry->lastStep > 240u * 90u) {
            // Preserve the probe chain: an expired entry becomes a tombstone,
            // not an empty slot. Reinsert through allocate() so an earlier
            // tombstone or a later key in the same chain remains discoverable.
            *entry = Entry{};
            entry->tombstone = true;
            if (m_size > 0) --m_size;
            entry = nullptr;
        }
        if (!entry) {
            entry = &allocate(cellX, cellY, mode, player);
            *entry = Entry{};
            entry->cellX = cellX;
            entry->cellY = cellY;
            entry->mode = static_cast<std::uint8_t>(mode);
            entry->player = player;
        }
        if (entry->deaths < 255) ++entry->deaths;
        entry->lastStep = step;
        entry->strategyVariant = static_cast<std::uint8_t>(entry->deaths & 1u);
    }

    TabooMemory::Observation TabooMemory::observe(
        float x, float y, GameMode mode, std::uint8_t player, std::uint64_t step
    ) const noexcept {
        const auto* entry = find(quantize(x), quantize(y), mode, player);
        if (!entry) return {};
        const auto age = step >= entry->lastStep ? step - entry->lastStep : 0;
        const bool fresh = age <= 240u * 90u;
        if (!fresh) return {};
        return {entry->deaths >= 3, entry->deaths, entry->strategyVariant};
    }

    float TabooMemory::penalty(
        float x, float y, GameMode mode, std::uint8_t player, std::uint64_t step
    ) const noexcept {
        const auto observation = observe(x, y, mode, player, step);
        if (!observation.deaths) return 0.f;
        const float countPenalty = std::min(0.65f, static_cast<float>(observation.deaths) * 0.12f);
        return observation.taboo ? std::max(0.8f, countPenalty) : countPenalty;
    }

    void TabooMemory::clear() noexcept {
        for (auto& entry : m_entries) entry = {};
        m_size = 0;
        m_replaceCursor = 0;
    }
}
