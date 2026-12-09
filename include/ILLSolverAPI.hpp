#pragma once

#include <Geode/loader/EventExport.hpp>
#include <Geode/Result.hpp>
#include <string>

// Geode v6 event exports derive their event channel from MY_MOD_ID.
// Keep this definition local to the declarations in this header.
#ifdef MY_MOD_ID
#undef MY_MOD_ID
#endif
#define MY_MOD_ID "sheldon.ill-auto-solver"

namespace illsolver::api {
    enum class Mode : unsigned char {
        Off = 0,
        SmartSolvePractice = 1,
        AutoPlayNormal = 2,
    };

    // These functions return Result so callers can detect an unavailable provider
    // or a rejected request without depending on this mod at link time.
    GEODE_EVENT_EXPORT(geode::Result<void>, setMode, (Mode mode), (mode));
    GEODE_EVENT_EXPORT(geode::Result<void>, loadReplayJson, (std::string const& json), (json));
    GEODE_EVENT_EXPORT(geode::Result<void>, startSearch, (), ());
    GEODE_EVENT_EXPORT(geode::Result<void>, stopSearch, (), ());
    GEODE_EVENT_EXPORT(bool, isSearchActive, (), ());
}

#undef MY_MOD_ID
