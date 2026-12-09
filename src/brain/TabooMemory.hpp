#pragma once

#include "ILLCoreTypes.hpp"
#include "ILLPlatformBudget.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace illsolver::brain {
    class TabooMemory final {
    public:
        struct Observation {
            bool taboo = false;
            std::uint8_t deaths = 0;
            std::uint8_t strategyVariant = 0;
        };

        void recordDeath(float x, float y, GameMode mode, std::uint8_t player, std::uint64_t step) noexcept;
        Observation observe(float x, float y, GameMode mode, std::uint8_t player, std::uint64_t step) const noexcept;
        float penalty(float x, float y, GameMode mode, std::uint8_t player, std::uint64_t step) const noexcept;
        void clear() noexcept;
        std::size_t size() const noexcept { return m_size; }

    private:
        struct Entry {
            std::int32_t cellX = 0;
            std::int32_t cellY = 0;
            std::uint64_t lastStep = 0;
            std::uint8_t deaths = 0;
            std::uint8_t mode = 0;
            std::uint8_t player = 1;
            std::uint8_t strategyVariant = 0;
            bool tombstone = false;
        };
        static_assert(sizeof(Entry) * platform::kTabooEntryCap <= platform::kTabooMemoryCapBytes,
            "TabooMemory entry layout exceeds the configured memory ceiling");

        static std::int32_t quantize(float value) noexcept;
        static std::size_t hash(std::int32_t x, std::int32_t y, GameMode mode, std::uint8_t player) noexcept;
        Entry* find(std::int32_t x, std::int32_t y, GameMode mode, std::uint8_t player) noexcept;
        Entry const* find(std::int32_t x, std::int32_t y, GameMode mode, std::uint8_t player) const noexcept;
        Entry& allocate(std::int32_t x, std::int32_t y, GameMode mode, std::uint8_t player) noexcept;

        std::array<Entry, platform::kTabooEntryCap> m_entries{};
        std::size_t m_size = 0;
        std::size_t m_replaceCursor = 0;
    };
}
