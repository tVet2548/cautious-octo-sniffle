#pragma once

#include <Geode/Geode.hpp>

namespace illsolver::diagnostics {
    inline bool enabled() noexcept {
        auto* mod = geode::Mod::get();
        return mod && mod->getSettingValue<bool>("diagnostic-logging");
    }
}

#define ILL_LOG_TRACE(...) do { if (::illsolver::diagnostics::enabled()) geode::log::trace(__VA_ARGS__); } while (false)
#define ILL_LOG_DEBUG(...) do { if (::illsolver::diagnostics::enabled()) geode::log::debug(__VA_ARGS__); } while (false)
#define ILL_LOG_INFO(...)  do { if (::illsolver::diagnostics::enabled()) geode::log::info(__VA_ARGS__); } while (false)
#define ILL_LOG_WARN(...)  do { if (::illsolver::diagnostics::enabled()) geode::log::warn(__VA_ARGS__); } while (false)
#define ILL_LOG_ERROR(...) do { if (::illsolver::diagnostics::enabled()) geode::log::error(__VA_ARGS__); } while (false)
