#pragma once

#include "GamemodePolicy.hpp"
#include "ILLPlatformBudget.hpp"
#include "TabooMemory.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace illsolver::brain {
    struct PlannerDecision {
        SolverAction action = SolverAction::Release;
        float confidence = 0.f;
        std::uint32_t iterations = 0;
        std::uint32_t nodes = 0;
    };

    class MctsPlanner final {
    public:
        MctsPlanner();
        PlannerDecision choose(
            PlayerSnapshot const& player,
            ScanResult const& scan,
            TabooMemory const& taboo,
            std::uint8_t playerIndex,
            std::uint64_t step,
            std::uint32_t iterationBudget = static_cast<std::uint32_t>(platform::kMctsIterationBudget)
        );
        void reset() noexcept;

    private:
        struct Node {
            std::int32_t parent = -1;
            std::int32_t firstChild = -1;
            std::int32_t nextSibling = -1;
            std::uint32_t visits = 0;
            float valueSum = 0.f;
            std::uint16_t depth = 0;
            std::uint8_t action = 0;
            std::uint8_t unexpandedMask = 0;
            float heuristic = 0.f;
            float cursorX = -1.f;
        };
        static_assert(sizeof(Node) * platform::kMctsNodeCap <= platform::kMctsArenaCapBytes,
            "MCTS node array exceeds the configured arena cap");

        std::int32_t selectChild(std::int32_t parent) const noexcept;
        std::int32_t expand(std::int32_t parent, std::uint8_t action, float heuristic, float cursorX);
        float evaluate(
            PlayerSnapshot const& player,
            ScanResult const& scan,
            float tabooPenalty,
            std::uint8_t strategyVariant,
            SolverAction action,
            float& nextCursorX,
            std::uint16_t depth,
            std::int32_t parent
        ) const noexcept;
        void backpropagate(std::int32_t node, float reward) noexcept;

        // Fixed-size backing allocation: std::vector::reserve only promises
        // capacity >= requested, while this allocation is exactly the budget.
        std::unique_ptr<Node[]> m_nodes;
        std::size_t m_nodeCount = 0;
    };
}
