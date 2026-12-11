#include "htwos/intelligence/agent_runtime.hpp"

#include "htwos/intelligence/plan_builder.hpp"

#include <cstdlib>
#include <filesystem>
#include <sstream>

#include <httplib.h>

#include "htwos/common/trace_log.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::clipLogText;
using htwos::common::traceLog;

namespace htwos::intelligence {

namespace {

std::filesystem::path repoDataDir(const char* sub)
{
    if (const char* root = std::getenv("HTWOS_BRAIN_ROOT")) {
        return std::filesystem::path(root) / "data" / "intelligence" / sub;
    }
    return std::filesystem::current_path() / "data" / "intelligence" / sub;
}

std::string flattenInput(const nlohmann::json& input)
{
    if (input.contains("content") && input["content"].is_string()) {
        return input["content"].get<std::string>();
    }
    return input.dump();
}

void publishAgentEvent(const char* event_type, const AgentRecord& agent,
                       const nlohmann::json& payload = nlohmann::json::object())
{
    const char* base = std::getenv("HTWOS_EVENT_BUS_URL");
    if (!base || !*base) {
        return;
    }
    httplib::Client client(base);
    client.set_read_timeout(2, 0);
    nlohmann::json event = {{"event_type", event_type},
                            {"entity_type", "AGENT"},
                            {"entity_id", agent.agent_id},
                            {"task_id", agent.task_id},
                            {"robot_id", agent.robot_id},
                            {"trace_id", agent.trace_id},
                            {"source_module", "intelligence_service_cpp"},
                            {"payload", payload}};
    nlohmann::json body = {{"event", event}};
    client.Post("/v1/events/publish", body.dump(), "application/json");
    traceLog(LogLevel::Info, "P02-Agent", ChainPhase::Entry,
             "推送 EventBus",
             {{"event_type", event_type},
              {"task_id", agent.task_id},
              {"trace_id", agent.trace_id},
              {"agent_id", agent.agent_id}});
}

nlohmann::json agentStatusJson(const AgentRecord& agent)
{
    return {{"agent_id", agent.agent_id},
            {"task_id", agent.task_id},
            {"robot_id", agent.robot_id},
            {"trace_id", agent.trace_id},
            {"state", agentStateToString(agent.state)},
            {"task_graph_id", agent.graph.graph_id},
            {"task_graph_revision", agent.graph.graph_revision},
            {"replan_count", agent.replan_count}};
}

}  // namespace

AgentRuntime::AgentRuntime(ContextManager context, MemoryManager memory,
                           ModelClient model, SkillValidator skills)
    : m_context(std::move(context)),
      m_memory(std::move(memory)),
      m_model(std::move(model)),
      m_skills(std::move(skills))
{
}

std::string AgentRuntime::makeAgentId(const std::string& task_id)
{
    return "agent-" + task_id;
}

nlohmann::json AgentRuntime::startAgent(const StartAgentRequest& request,
                                        std::string& error)
{
    if (request.task_id.empty() || request.robot_id.empty()) {
        error = "task_id and robot_id required";
        return {};
    }
    const std::string goal = flattenInput(request.input);
    if (goal.empty()) {
        error = "input.content required";
        return {};
    }

    AgentRecord agent;
    agent.agent_id = makeAgentId(request.task_id);
    agent.task_id = request.task_id;
    agent.robot_id = request.robot_id;
    agent.trace_id = request.trace_id;
    agent.state = AgentState::kInitializing;

    traceLog(LogLevel::Info, "P02-Agent", ChainPhase::Plan, "StartAgent",
             {{"trace_id", agent.trace_id},
              {"task_id", agent.task_id},
              {"robot_id", agent.robot_id},
              {"goal", clipLogText(goal, 200)}});

    const bool enable_memory =
        !request.config.contains("enable_memory") ||
        request.config.value("enable_memory", true);
    nlohmann::json memory = nlohmann::json::object();
    if (enable_memory) {
        memory = m_memory.retrieveRelevant(agent.robot_id, goal);
        traceLog(LogLevel::Info, "P02-Memory", ChainPhase::Plan,
                 "RetrieveRelevantMemory",
                 {{"matched", std::to_string(memory.value("matched", 0))}});
    }

    agent.context =
        m_context.initializeContext(agent.task_id, request, memory);
    traceLog(LogLevel::Info, "P02-Context", ChainPhase::Plan,
             "InitializeContext", {{"task_id", agent.task_id}});

    const bool use_model =
        !request.config.contains("enable_reasoning") ||
        request.config.value("enable_reasoning", true);
    nlohmann::json intent = {{"fallback", true}, {"success", false}};
    if (use_model) {
        intent = m_model.intentUnderstanding(goal, agent.context);
        traceLog(LogLevel::Info, "P02-Model", ChainPhase::Plan,
                 "IntentUnderstanding",
                 {{"task_id", agent.task_id},
                  {"goal", clipLogText(goal, 120)},
                  {"fallback", intent.value("fallback", true) ? "true" : "false"},
                  {"semantic_goal",
                   clipLogText(intent.value("semantic_goal", std::string{}), 160)}});
    }

    PlanningInput plan_in;
    plan_in.task_id = agent.task_id;
    plan_in.robot_id = agent.robot_id;
    plan_in.goal_text = goal;
    plan_in.context = agent.context;
    plan_in.intent = intent;
    plan_in.memory = memory;
    agent.graph = generateTaskGraph(plan_in, 1);
    for (const auto& step : agent.graph.steps) {
        traceLog(LogLevel::Info, "P02-Planner", ChainPhase::Plan,
                 "TaskGraph 步骤",
                 {{"task_id", agent.task_id},
                  {"trace_id", agent.trace_id},
                  {"graph_id", agent.graph.graph_id},
                  {"step_id", step.step_id},
                  {"skill_id", step.skill_id}});
    }

    m_context.saveIntent(agent.task_id, intent);
    m_context.savePlan(agent.task_id, taskGraphToJson(agent.graph));

    std::string skill_err;
    if (!m_skills.validatePlanSkills(agent.robot_id, agent.graph.steps,
                                     skill_err)) {
        agent.state = AgentState::kFailed;
        error = skill_err;
        traceLog(LogLevel::Error, "P02-Skill", ChainPhase::Plan,
                 "ValidatePlanSkills failed", {{"detail", skill_err}});
        return {};
    }
    traceLog(LogLevel::Info, "P02-Skill", ChainPhase::Plan,
             "ValidatePlanSkills OK",
             {{"step_count", std::to_string(agent.graph.steps.size())}});

    const auto graph_json = taskGraphToJson(agent.graph);
    agent.state = AgentState::kReady;

    {
        std::lock_guard lock(m_mutex);
        m_by_agent[agent.agent_id] = agent;
        m_task_to_agent[agent.task_id] = agent.agent_id;
    }

    traceLog(LogLevel::Info, "P02-Agent", ChainPhase::Plan,
             "SubmitTaskGraph",
             {{"task_id", agent.task_id},
              {"goal", clipLogText(goal, 120)},
              {"graph_id", agent.graph.graph_id},
              {"graph_revision", std::to_string(agent.graph.graph_revision)},
              {"rationale", clipLogText(agent.graph.rationale, 160)}});
    publishAgentEvent("agent.plan.ready", agent,
                      {{"graph_id", agent.graph.graph_id},
                       {"step_count", agent.graph.steps.size()}});

    nlohmann::json out = {{"success", true},
                          {"agent_id", agent.agent_id},
                          {"status", agentStatusJson(agent)},
                          {"task_graph", graph_json},
                          {"plan_id", agent.graph.graph_id},
                          {"steps", graph_json["steps"]}};
    return out;
}

nlohmann::json AgentRuntime::requestReplan(const std::string& agent_id,
                                           const nlohmann::json& replan_body,
                                           std::string& error)
{
    std::lock_guard lock(m_mutex);
    const auto iter = m_by_agent.find(agent_id);
    if (m_by_agent.end() == iter) {
        error = "agent not found";
        return {};
    }
    AgentRecord& agent = iter->second;
    agent.state = AgentState::kReplanning;
    ++agent.replan_count;

    const std::string goal =
        flattenInput(agent.context.value("input", nlohmann::json::object()));
    nlohmann::json memory = m_memory.retrieveRelevant(agent.robot_id, goal);
    nlohmann::json intent = m_model.intentUnderstanding(goal, agent.context);
    const std::string replan_reason =
        replan_body.value("reason", std::string("retry"));
    intent["replan"] = true;
    intent["replan_reason"] = replan_reason;
    intent["replan_count"] = agent.replan_count;
    if (replan_body.contains("cause") && replan_body["cause"].is_object()) {
        intent["replan_cause"] = replan_body["cause"];
    }

    PlanningInput plan_in;
    plan_in.task_id = agent.task_id;
    plan_in.robot_id = agent.robot_id;
    plan_in.goal_text = goal;
    plan_in.context = agent.context;
    plan_in.intent = intent;
    plan_in.memory = memory;

    const auto revision = agent.graph.graph_revision + 1;
    agent.graph = generateTaskGraph(plan_in, revision);

    const auto graph_json = taskGraphToJson(agent.graph);
    m_context.saveIntent(agent.task_id, intent);
    m_context.savePlan(agent.task_id, graph_json);

    std::string skill_err;
    if (!m_skills.validatePlanSkills(agent.robot_id, agent.graph.steps,
                                     skill_err)) {
        agent.state = AgentState::kFailed;
        error = skill_err;
        return {};
    }
    agent.state = AgentState::kReady;

    return {{"success", true},
            {"status", agentStatusJson(agent)},
            {"task_graph", graph_json},
            {"plan_id", agent.graph.graph_id},
            {"steps", graph_json["steps"]}};
}

std::optional<nlohmann::json> AgentRuntime::getAgentStatus(
    const std::string& agent_id) const
{
    std::lock_guard lock(m_mutex);
    const auto iter = m_by_agent.find(agent_id);
    if (m_by_agent.end() == iter) {
        return std::nullopt;
    }
    return agentStatusJson(iter->second);
}

bool AgentRuntime::stopAgent(const std::string& agent_id,
                             const std::string& reason)
{
    std::lock_guard lock(m_mutex);
    const auto iter = m_by_agent.find(agent_id);
    if (m_by_agent.end() == iter) {
        return false;
    }
    iter->second.state = AgentState::kStopped;
    traceLog(LogLevel::Info, "P02-Agent", ChainPhase::Exit, "StopAgent",
             {{"agent_id", agent_id}, {"reason", reason}});
    return true;
}

std::optional<std::string> AgentRuntime::agentIdForTask(
    const std::string& task_id) const
{
    std::lock_guard lock(m_mutex);
    const auto iter = m_task_to_agent.find(task_id);
    if (m_task_to_agent.end() == iter) {
        return std::nullopt;
    }
    return iter->second;
}

AgentRuntime& defaultAgentRuntime()
{
    static AgentRuntime kRuntime(
        ContextManager(repoDataDir("context")),
        MemoryManager(repoDataDir("memory")),
        ModelClient({}),
        SkillValidator({}));
    return kRuntime;
}

}  // namespace htwos::intelligence