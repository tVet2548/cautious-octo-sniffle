#include "CheckpointBacktracker.hpp"

#include "ILLDiagnosticLog.hpp"

#include <Geode/binding/PlayLayer.hpp>

#include <algorithm>

namespace illsolver::core {
    BacktrackReport CheckpointBacktracker::removeRecent(PlayLayer* layer, std::uint32_t maximum) noexcept {
        BacktrackReport report;
        if (!layer || !layer->m_isPracticeMode || !layer->m_checkpointArray || maximum == 0) {
            return report;
        }

        report.before = layer->m_checkpointArray->count();
        if (report.before <= 1) {
            report.after = report.before;
            ILL_LOG_WARN("Checkpoint backtrack skipped: only {} checkpoint(s) remain", report.before);
            return report;
        }

        // removeCheckpoint(false) is the same path used by GD's normal
        // remove-checkpoint action. Keep at least one checkpoint in the stack.
        const auto limit = std::min(maximum, report.before - 1u);
        for (std::uint32_t i = 0; i < limit; ++i) {
            if (!layer->m_checkpointArray || layer->m_checkpointArray->count() <= 1) break;
            layer->removeCheckpoint(false);
            ++report.removed;
        }

        report.after = layer->m_checkpointArray ? layer->m_checkpointArray->count() : 0u;
        ILL_LOG_WARN("Practice checkpoint backtrack: removed {}, stack {} -> {}",
            report.removed, report.before, report.after);
        return report;
    }
}
