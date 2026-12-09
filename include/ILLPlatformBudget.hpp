#pragma once

#include <cstddef>
#include <cstdint>

namespace illsolver::platform {
    // ABI is selected by the Geode CLI. Pointer width supplies the conservative
    // allocation profile shared by Windows x64, Android arm64 and Android armv7.
    inline constexpr bool kIs32Bit = sizeof(void*) == 4;
    inline constexpr std::size_t kTabooEntryCap = kIs32Bit ? 2'048 : 16'384;
    inline constexpr std::size_t kTabooActiveEntryCap = (kTabooEntryCap * 3u) / 4u;
    inline constexpr std::size_t kMctsNodeCap = kIs32Bit ? 8'192 : 65'536;
    inline constexpr std::size_t kMctsArenaCapBytes = kIs32Bit
        ? 2u * 1024u * 1024u
        : 16u * 1024u * 1024u;
    inline constexpr std::size_t kReplayInputCap = kIs32Bit ? 65'536 : 1'000'000;
    inline constexpr std::size_t kReplayFileCapBytes = kIs32Bit
        ? 4u * 1024u * 1024u
        : 48u * 1024u * 1024u;
    inline constexpr std::size_t kTabooMemoryCapBytes = kIs32Bit
        ? 256u * 1024u
        : 2u * 1024u * 1024u;
    inline constexpr std::size_t kMctsIterationBudget = kIs32Bit ? 24 : 64;

    static_assert(kMctsNodeCap > 0);
    static_assert(kMctsArenaCapBytes <= (kIs32Bit ? 2u : 16u) * 1024u * 1024u);
}
