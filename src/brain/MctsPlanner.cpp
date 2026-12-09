#include "MctsPlanner.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <new>

namespace illsolver::brain {
    namespace {
        constexpr float kUcbExploration = 1.41421356237f;
    }

    MctsPlanner::MctsPlanner()
        : m_nodes(new (std::nothrow) Node[platform::kMctsNodeCap]) {}

    void MctsPlanner::reset() noexcept {
        m_nodeCount = 0;
    }

    std::int32_t MctsPlanner::selectChild(std::int32_t parentIndex) const noexcept {
        if (parentIndex < 0 || static_cast<std::size_t>(parentIndex) >= m_nodeCount) return -1;
        const auto& parent = m_nodes[static_cast<std::size_t>(parentIndex)];
        std::int32_t best = -1;
        float bestScore = -std::numeric_limits<float>::infinity();
        for (auto child = parent.firstChild; child >= 0; child = m_nodes[static_cast<std::size_t>(child)].nextSibling) {
            const auto& node = m_nodes[static_cast<std::size_t>(child)];
            const float mean = node.visits ? node.valueSum / static_cast<float>(node.visits) : 0.f;
            const float explore = node.visits
                ? kUcbExploration * std::sqrt(std::log(static_cast<float>(parent.visits + 1u)) / static_cast<float>(node.visits))
                : std::numeric_limits<float>::infinity();
            const float score = mean + explore;
            if (score > bestScore) {
                bestScore = score;
                best = child;
            }
        }
        return best;
    }

    std::int32_t MctsPlanner::expand(std::int32_t parentIndex, std::uint8_t action, float heuristic, float cursorX) {
        if (m_nodeCount >= platform::kMctsNodeCap || parentIndex < 0) return -1;
        Node node;
        node.parent = parentIndex;
        node.depth = static_cast<std::uint16_t>(std::min<unsigned>(
            static_cast<unsigned>(m_nodes[static_cast<std::size_t>(parentIndex)].depth) + 1u,
            std::numeric_limits<std::uint16_t>::max()
        ));
        node.action = action;
        node.unexpandedMask = 0x3u;
        node.heuristic = heuristic;
        node.cursorX = cursorX;

        const auto index = static_cast<std::int32_t>(m_nodeCount);
        m_nodes[m_nodeCount++] = node;
        auto& parent = m_nodes[static_cast<std::size_t>(parentIndex)];
        m_nodes[static_cast<std::size_t>(index)].nextSibling = parent.firstChild;
        parent.firstChild = index;
        return index;
    }

    float MctsPlanner::evaluate(
        PlayerSnapshot const& player,
        ScanResult const& scan,
        float tabooPenalty,
        std::uint8_t strategyVariant,
        SolverAction action,
        float& nextCursorX,
        std::uint16_t depth,
        std::int32_t parent
    ) const noexcept {
        const float cursor = (parent >= 0 && static_cast<std::size_t>(parent) < m_nodeCount)
            ? m_nodes[static_cast<std::size_t>(parent)].cursorX
            : -1.f;
        ScannedObject const* nextHazard = nullptr;
        for (std::uint16_t i = 0; i < scan.count; ++i) {
            const auto& candidate = scan.objects[i];
            if (candidate.kind != ObjectKind::Hazard || candidate.dx <= cursor + 0.01f) continue;
            if (!nextHazard || candidate.dx < nextHazard->dx) nextHazard = &candidate;
        }

        if (nextHazard) nextCursorX = nextHazard->dx;
        else nextCursorX = 500.f;
        float score = GamemodePolicy::scoreForHazard(player, nextHazard, action, tabooPenalty, strategyVariant);
        score *= 1.f / (1.f + static_cast<float>(depth) * 0.035f);
        if (parent >= 0 && static_cast<std::size_t>(parent) < m_nodeCount) {
            const auto previous = static_cast<SolverAction>(m_nodes[static_cast<std::size_t>(parent)].action);
            if (previous == action) score += 0.0125f;
        }
        return std::clamp(score, -4.f, 4.f);
    }

    void MctsPlanner::backpropagate(std::int32_t nodeIndex, float reward) noexcept {
        for (auto index = nodeIndex; index >= 0;) {
            auto& node = m_nodes[static_cast<std::size_t>(index)];
            ++node.visits;
            node.valueSum += reward;
            index = node.parent;
        }
    }

    PlannerDecision MctsPlanner::choose(
        PlayerSnapshot const& player,
        ScanResult const& scan,
        TabooMemory const& taboo,
        std::uint8_t playerIndex,
        std::uint64_t step,
        std::uint32_t iterationBudget
    ) {
        PlannerDecision result;
        if (!player.valid || !m_nodes) return result;

        const auto observation = taboo.observe(player.x, player.y, player.mode, playerIndex, step);
        const float tabooPenalty = taboo.penalty(player.x, player.y, player.mode, playerIndex, step);
        const auto candidates = GamemodePolicy::candidates(player, scan, tabooPenalty, observation.strategyVariant);

        if (!candidates.allowPress) {
            result.action = SolverAction::Release;
            result.confidence = 1.f;
            return result;
        }
        if (!candidates.allowRelease) {
            result.action = SolverAction::Press;
            result.confidence = 1.f;
            return result;
        }

        reset();
        Node root;
        root.unexpandedMask = 0x3u;
        m_nodes[m_nodeCount++] = root;

        const auto budget = std::min<std::uint32_t>(
            iterationBudget,
            static_cast<std::uint32_t>(platform::kMctsIterationBudget)
        );
        for (std::uint32_t iteration = 0; iteration < budget && m_nodeCount < platform::kMctsNodeCap; ++iteration) {
            std::int32_t current = 0;
            while (current >= 0) {
                auto& node = m_nodes[static_cast<std::size_t>(current)];
                if (node.unexpandedMask != 0) {
                    std::uint8_t chosen = (node.unexpandedMask & 0x1u) ? 0u : 1u;
                    node.unexpandedMask = static_cast<std::uint8_t>(node.unexpandedMask & ~(1u << chosen));
                    const auto action = static_cast<SolverAction>(chosen);
                    const auto depth = static_cast<std::uint16_t>(node.depth + 1u);
                    float nextCursorX = m_nodes[static_cast<std::size_t>(current)].cursorX;
                    const float stepScore = evaluate(player, scan, tabooPenalty, observation.strategyVariant,
                        action, nextCursorX, depth, current);
                    const float pathScore = node.heuristic + stepScore;
                    const auto child = expand(current, chosen, pathScore, nextCursorX);
                    if (child < 0) break;
                    backpropagate(child, pathScore);
                    ++result.iterations;
                    break;
                }

                if (node.firstChild < 0) break;
                current = selectChild(current);
                if (current < 0) break;
            }
        }

        const auto& rootNode = m_nodes[0];
        std::int32_t best = rootNode.firstChild;
        float bestValue = -std::numeric_limits<float>::infinity();
        std::uint32_t totalVisits = 0;
        for (auto child = rootNode.firstChild; child >= 0; child = m_nodes[static_cast<std::size_t>(child)].nextSibling) {
            const auto& node = m_nodes[static_cast<std::size_t>(child)];
            totalVisits += node.visits;
            const float mean = node.visits ? node.valueSum / static_cast<float>(node.visits) : node.heuristic;
            const float value = mean + static_cast<float>(node.visits) * 0.0005f;
            if (value > bestValue) {
                bestValue = value;
                best = child;
            }
        }

        if (best >= 0) {
            result.action = static_cast<SolverAction>(m_nodes[static_cast<std::size_t>(best)].action);
            result.confidence = totalVisits
                ? static_cast<float>(m_nodes[static_cast<std::size_t>(best)].visits) / static_cast<float>(totalVisits)
                : 0.f;
        }
        result.nodes = static_cast<std::uint32_t>(m_nodeCount);
        return result;
    }
}
