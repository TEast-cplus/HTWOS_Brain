#include "htwos/intelligence/types.hpp"

namespace htwos::intelligence {

std::string agentStateToString(AgentState state)
{
    switch (state) {
        case AgentState::kCreated:
            return "CREATED";
        case AgentState::kInitializing:
            return "INITIALIZING";
        case AgentState::kReady:
            return "READY";
        case AgentState::kRunning:
            return "RUNNING";
        case AgentState::kReplanning:
            return "REPLANNING";
        case AgentState::kSucceeded:
            return "SUCCEEDED";
        case AgentState::kFailed:
            return "FAILED";
        case AgentState::kStopped:
            return "STOPPED";
    }
    return "UNSPECIFIED";
}

nlohmann::json taskGraphToJson(const TaskGraph& graph)
{
    nlohmann::json nodes = nlohmann::json::array();
    for (const auto& step : graph.steps) {
        nodes.push_back({{"node_id", step.step_id},
                         {"type", "SKILL"},
                         {"skill_id", step.skill_id},
                         {"depends_on_node_ids", step.dependencies}});
    }
    nlohmann::json steps = nlohmann::json::array();
    for (const auto& step : graph.steps) {
        steps.push_back({{"step_id", step.step_id},
                         {"skill_id", step.skill_id},
                         {"dependencies", step.dependencies}});
    }
    return {{"graph_id", graph.graph_id},
            {"task_id", graph.task_id},
            {"graph_revision", graph.graph_revision},
            {"planner_version", graph.planner_version},
            {"rationale", graph.rationale},
            {"nodes", nodes},
            {"steps", steps}};
}

std::vector<PlanStep> stepsFromGraphJson(const nlohmann::json& body)
{
    std::vector<PlanStep> out;
    const auto& arr =
        body.contains("steps") ? body["steps"]
                               : body.value("task_graph", nlohmann::json{})["steps"];
    if (!arr.is_array()) {
        return out;
    }
    for (const auto& item : arr) {
        PlanStep step;
        step.step_id = item.value("step_id", item.value("node_id", ""));
        step.skill_id = item.value("skill_id", "");
        if (item.contains("dependencies") && item["dependencies"].is_array()) {
            for (const auto& d : item["dependencies"]) {
                step.dependencies.push_back(d.get<std::string>());
            }
        } else if (item.contains("depends_on_node_ids") &&
                   item["depends_on_node_ids"].is_array()) {
            for (const auto& d : item["depends_on_node_ids"]) {
                step.dependencies.push_back(d.get<std::string>());
            }
        }
        if (!step.step_id.empty() && !step.skill_id.empty()) {
            out.push_back(std::move(step));
        }
    }
    return out;
}

}  // namespace htwos::intelligence