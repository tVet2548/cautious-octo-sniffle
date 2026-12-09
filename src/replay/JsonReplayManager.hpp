#pragma once

#include "ILLCoreTypes.hpp"

#include <Geode/Result.hpp>
#include <string>
#include <string_view>

namespace illsolver::replay {
    class JsonReplayManager final {
    public:
        static geode::Result<ReplayData> parse(std::string_view json);
        static geode::Result<std::string> serialize(ReplayData const& replay);
        static geode::Result<ReplayData> loadFile(std::string_view name);
        static geode::Result<> saveFile(std::string_view name, ReplayData const& replay);
        static geode::Result<std::string> readFile(std::string_view name);
        static geode::Result<> writeFile(std::string_view name, std::string_view json);
        static geode::Result<std::string> normalizeName(std::string_view name);
    };
}
