#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace htwos::intelligence {

enum class AgentState {
    kCreated,
    kInitializing,
    kReady,
    kRunning,
    kReplanning,
    kSucceeded,
    kFailed,
    kStopped,
};

std::string agentStateToString(AgentState state);

struct PlanStep {
    std::string step_id;
    std::string skill_id;
    std::vector<std::string> dependencies;
};

struct TaskGraph {
    std::string graph_id;
    std::string task_id;
    std::uint64_t graph_revision{1};
    std::vector<PlanStep> steps;
    std::string planner_version{"intelligence@1.0.0"};
    std::string rationale;
};

struct AgentRecord {
    std::string agent_id;
    std::string task_id;
    std::string robot_id;
    std::string trace_id;
    AgentState state{AgentState::kCreated};
    TaskGraph graph;
    nlohmann::json context;
    std::uint32_t replan_count{0};
};

struct StartAgentRequest {
    std::string task_id;
    std::string robot_id;
    std::string trace_id;
    nlohmann::json input;
    nlohmann::json constraints;
    nlohmann::json config;
};

nlohmann::json taskGraphToJson(const TaskGraph& graph);
std::vector<PlanStep> stepsFromGraphJson(const nlohmann::json& body);

}  // namespace htwos::intelligence