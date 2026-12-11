#pragma once

#include <string>

#include <nlohmann/json.hpp>

#include "htwos/intelligence/types.hpp"

namespace htwos::intelligence {

struct PlanningInput {
    std::string task_id;
    std::string robot_id;
    std::string goal_text;
    nlohmann::json context;
    nlohmann::json intent;
    nlohmann::json memory;
};

TaskGraph generateTaskGraph(const PlanningInput& input,
                            std::uint64_t graph_revision);

/** @brief Legacy `/v1/intelligence/plan` 兼容 */
nlohmann::json buildLegacyPlanResponse(const nlohmann::json& body);

}  // namespace htwos::intelligence