#include "htwos/control/action_arbitration.hpp"

namespace htwos::control {

std::optional<ActionCandidate> arbitrateWinningCandidate(
    const std::vector<ActionCandidate>& candidates)
{
    if (candidates.empty()) {
        return std::nullopt;
    }
    const ActionCandidate* best = nullptr;
    for (const auto& c : candidates) {
        if (c.stop_request) {
            return c;
        }
        if (!best) {
            best = &c;
            continue;
        }
        if (c.priority > best->priority) {
            best = &c;
        } else if (c.priority == best->priority &&
                   c.source_sequence > best->source_sequence) {
            best = &c;
        }
    }
    return best ? std::optional<ActionCandidate>(*best) : std::nullopt;
}

nlohmann::json candidateToJson(const ActionCandidate& candidate)
{
    return {{"session_id", candidate.session_id},
            {"source", candidate.source},
            {"priority", candidate.priority},
            {"source_sequence", candidate.source_sequence},
            {"stop_request", candidate.stop_request},
            {"chunk", candidate.chunk}};
}

}  // namespace htwos::control