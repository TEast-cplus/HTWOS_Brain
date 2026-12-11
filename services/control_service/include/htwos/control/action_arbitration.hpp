/**
 * @file action_arbitration.hpp
 * @brief M7 动作仲裁（设计思路 时序图 03 / Action Arbitration）
 *
 * 多路 Action 候选时：急停/STOP 优先于低优先级旧序列。
 */
#ifndef HTWOS_CONTROL_ACTION_ARBITRATION_HPP
#define HTWOS_CONTROL_ACTION_ARBITRATION_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace htwos::control {

struct ActionCandidate {
    std::string session_id;
    std::string source;
    std::int32_t priority{0};
    std::uint64_t source_sequence{0};
    bool stop_request{false};
    nlohmann::json chunk = nlohmann::json::object();
};

/** @return 选中候选；无有效候选时 nullopt */
std::optional<ActionCandidate> arbitrateWinningCandidate(
    const std::vector<ActionCandidate>& candidates);

nlohmann::json candidateToJson(const ActionCandidate& candidate);

}  // namespace htwos::control

#endif  // HTWOS_CONTROL_ACTION_ARBITRATION_HPP