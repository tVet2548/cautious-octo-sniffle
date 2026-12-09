#include <Geode/Geode.hpp>
#include "ILLDiagnosticLog.hpp"

using namespace geode::prelude;

$on_mod(Loaded) {
    ILL_LOG_INFO("ILL Auto-Solver Cognitive Core loaded for GD 2.2091");
    if (illsolver::diagnostics::enabled()) {
        ILL_LOG_INFO("Diagnostic logging enabled; Geode log file: {}", geode::log::getCurrentLogPath().string());
    }
}
