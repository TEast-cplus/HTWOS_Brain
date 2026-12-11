/**
 * @file action_pipeline.hpp
 * @brief Action Adapter + Safety 校验（M4 / §15.6 Action）
 */
#ifndef HTWOS_CONTROL_ACTION_PIPELINE_HPP
#define HTWOS_CONTROL_ACTION_PIPELINE_HPP

#include <cstdint>

#include <nlohmann/json.hpp>

#include "htwos/control/safety_guard.hpp"

namespace htwos::control {

/** @brief 校验时刻单调时钟（steady_clock），测试可注入 */
struct ValidateOptions {
    std::int64_t now_monotonic_ns{0};
    bool use_now_monotonic_ns{false};
};

/** @brief AI/Skill 提案 → 规范 Action Chunk（Adapter MVP） */
nlohmann::json adaptActionProposal(const nlohmann::json& proposal,
                                   std::int64_t now_monotonic_ns);

nlohmann::json validateActionChunk(const nlohmann::json& chunk,
                                   SafetyState state,
                                   const ValidateOptions& options = {});

std::int64_t steadyMonotonicNs();

}  // namespace htwos::control

#endif  // HTWOS_CONTROL_ACTION_PIPELINE_HPP