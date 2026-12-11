/**
 * @file orchestrator.cpp
 * @brief HTTP 编排：Intelligence / Skill / Control 客户端
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.3
 */
#include "htwos/common/event_publish.hpp"
#include "htwos/common/trace_log.hpp"
#include "htwos/task_service/orchestrator.hpp"

using htwos::common::publishBusEvent;

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::clipLogText;
using htwos::common::traceLog;

#include <chrono>
#include <cstdlib>
#include <sstream>
#include <thread>
#include <unordered_map>

#include <httplib.h>
#include <nlohmann/json.hpp>

namespace htwos::task_service {

namespace {

std::string envOr(const char* name, const char* fallback)
{
    const char* value = std::getenv(name);
    return (value && *value) ? std::string(value) : std::string(fallback);
}

bool executorModeIsHttp()
{
    const std::string mode = envOr("HTWOS_TASK_EXECUTOR", "stub");
    return mode == "http" || mode == "HTTP";
}

std::vector<TaskStep> topologicalSteps(const std::vector<TaskStep>& steps)
{
    std::unordered_map<std::string, const TaskStep*> by_id;
    for (const auto& step : steps) {
        by_id[step.step_id] = &step;
    }
    std::unordered_map<std::string, int> indegree;
    std::unordered_map<std::string, std::vector<std::string>> outgoing;
    for (const auto& step : steps) {
        if (!indegree.contains(step.step_id)) {
            indegree[step.step_id] = 0;
        }
        for (const auto& dependency : step.dependencies) {
            ++indegree[step.step_id];
            outgoing[dependency].push_back(step.step_id);
        }
    }
    std::vector<std::string> queue;
    for (const auto& [step_id, degree] : indegree) {
        if (0 == degree) {
            queue.push_back(step_id);
        }
    }
    std::vector<TaskStep> ordered;
    while (!queue.empty()) {
        const std::string current = queue.back();
        queue.pop_back();
        ordered.push_back(*by_id.at(current));
        for (const auto& next : outgoing[current]) {
            if (0 == --indegree[next]) {
                queue.push_back(next);
            }
        }
    }
    if (ordered.size() != steps.size()) {
        return steps;
    }
    return ordered;
}

nlohmann::json intentFromContext(const nlohmann::json& ctx)
{
    if (ctx.contains("intent") && ctx["intent"].is_object()) {
        return ctx["intent"];
    }
    return nlohmann::json::object();
}

std::string targetLabel(const TaskRecord& task, const nlohmann::json& intent)
{
    if (intent.contains("target") && intent["target"].is_string()) {
        const auto t = intent["target"].get<std::string>();
        if (!t.empty()) {
            return t;
        }
    }
    const auto& content = task.input.content;
    if (content.find("杯") != std::string::npos) {
        return "杯子";
    }
    if (content.find("桌") != std::string::npos) {
        return "桌上物体";
    }
    return "obj-001";
}

bool isReturnNavigateStep(const TaskStep& step)
{
    const auto& id = step.step_id;
    return id.find("return") != std::string::npos ||
           id.find("user") != std::string::npos ||
           id == "s_nav_return";
}

std::string placeSurfaceHint(const TaskRecord& task, const nlohmann::json& intent,
                             const std::string& location)
{
    const auto& content = task.input.content;
    if (content.find("柜台") != std::string::npos ||
        content.find("台面") != std::string::npos) {
        if (content.find("厨房") != std::string::npos || location == "厨房") {
            return "厨房柜台";
        }
    }
    if (content.find("厨房") != std::string::npos || location == "厨房") {
        return "厨房柜台";
    }
    if (!location.empty()) {
        return location + "放置区";
    }
    return {};
}

std::string locationLabel(const TaskRecord& task, const nlohmann::json& intent)
{
    if (intent.contains("location") && intent["location"].is_string()) {
        const auto loc = intent["location"].get<std::string>();
        if (!loc.empty()) {
            return loc;
        }
    }
    const auto& content = task.input.content;
    const auto k = content.find("厨房");
    if (k != std::string::npos) {
        return "厨房";
    }
    return {};
}

nlohmann::json defaultSkillInput(const std::string& skill_name,
                                 const TaskRecord& task,
                                 const nlohmann::json& ctx,
                                 const std::string& chained_object_ref,
                                 const TaskStep& step)
{
    const nlohmann::json intent = intentFromContext(ctx);
    if ("observe_scene" == skill_name) {
        return {{"camera_id", "front"},
                {"include_depth", false},
                {"_postconditions", {{"scene_captured", true}}}};
    }
    if ("recognize_target" == skill_name) {
        const std::string label = targetLabel(task, intent);
        return {{"camera_id", "front"},
                {"target_label", label},
                {"use_vlm", true},
                {"use_vla_hint", task.input.content.find("抓取") != std::string::npos ||
                                     task.input.content.find("拿") != std::string::npos},
                {"_postconditions", {{"target_identified", true}}}};
    }
    if ("navigate_to" == skill_name) {
        std::string loc;
        if (isReturnNavigateStep(step)) {
            loc = "用户位置";
        } else {
            loc = locationLabel(task, intent);
        }
        nlohmann::json goal = {{"x", 0.0}, {"y", 0.0}, {"theta", 0.0}};
        if (!loc.empty()) {
            goal["semantic_location"] = loc;
        }
        return {{"map_id", "default"},
                {"goal_pose", std::move(goal)},
                {"location_name", loc},
                {"tolerance_m", 0.15},
                {"_postconditions", {{"arrived", true}}}};
    }
    if ("grasp_object" == skill_name) {
        const std::string ref = chained_object_ref.empty()
                                    ? targetLabel(task, intent)
                                    : chained_object_ref;
        return {{"object_ref", ref},
                {"approach_frame", "gripper_frame"},
                {"allow_vla", true},
                {"_postconditions", {{"object_in_gripper", true}}}};
    }
    if ("place_object" == skill_name) {
        const std::string ref = chained_object_ref.empty()
                                    ? targetLabel(task, intent)
                                    : chained_object_ref;
        const std::string loc = locationLabel(task, intent);
        const std::string surface = placeSurfaceHint(task, intent, loc);
        nlohmann::json place_in = {{"object_ref", ref},
                                   {"place_frame", "map"},
                                   {"_postconditions", {{"object_released", true}}}};
        if (!surface.empty()) {
            place_in["location_hint"] = surface;
        } else if (!loc.empty()) {
            place_in["location_hint"] = loc;
        }
        return place_in;
    }
    return {{"task_hint", task.input.content}, {"test_mode", true}};
}

nlohmann::json fetchTaskContext(const TaskRecord& task)
{
    const std::string base = envOr("HTWOS_CONTEXT_SERVICE_URL", "");
    if (base.empty()) {
        return nlohmann::json::object();
    }
    httplib::Client client(base);
    client.set_read_timeout(5, 0);
    const auto resp = client.Get(("/v1/context/" + task.task_id).c_str());
    if (!resp || resp->status < 200 || resp->status >= 300) {
        return nlohmann::json::object();
    }
    nlohmann::json parsed = nlohmann::json::parse(resp->body, nullptr, false);
    if (parsed.is_discarded()) {
        return nlohmann::json::object();
    }
    if (parsed.contains("context") && parsed["context"].is_object()) {
        return parsed["context"];
    }
    return parsed.is_object() ? parsed : nlohmann::json::object();
}

void ensureStepOutcomes(TaskRecord& task)
{
    if (!task.step_outcomes.empty()) {
        return;
    }
    for (const auto& step : task.steps) {
        task.step_outcomes.push_back(
            {step.step_id, step.skill_id, "PENDING", std::nullopt});
    }
}

StepOutcome* outcomeFor(TaskRecord& task, const std::string& step_id)
{
    for (auto& row : task.step_outcomes) {
        if (row.step_id == step_id) {
            return &row;
        }
    }
    return nullptr;
}

void assignError(OrchestratorError& err, const std::string& code,
                 const std::string& detail, const TaskStep& step,
                 const char* phase)
{
    err.code = code;
    err.detail = detail;
    err.step_id = step.step_id;
    err.skill_id = step.skill_id;
    err.phase = phase;
}

std::string skillInstantiateDetail(int http_status, const std::string& body)
{
    std::string detail = "Skill 实例化失败 HTTP " + std::to_string(http_status);
    const nlohmann::json parsed =
        nlohmann::json::parse(body, nullptr, false);
    if (parsed.is_discarded() || !parsed.contains("error") ||
        !parsed["error"].is_object()) {
        return detail;
    }
    const auto& err = parsed["error"];
    if (err.contains("detail") && err["detail"].is_string()) {
        detail += "; " + err["detail"].get<std::string>();
    }
    if (err.contains("code") && err["code"].is_string()) {
        detail += " (" + err["code"].get<std::string>() + ")";
    }
    return detail;
}

void publishStepFailed(const TaskRecord& task, const TaskStep& step,
                       const std::string& skill_name,
                       const OrchestratorError& err,
                       const nlohmann::json& extra = nlohmann::json::object())
{
    nlohmann::json payload = {{"step_id", step.step_id},
                            {"skill_id", step.skill_id},
                            {"skill_name", skill_name},
                            {"error_code", err.code},
                            {"error_detail", err.detail},
                            {"phase", err.phase}};
    for (auto it = extra.begin(); it != extra.end(); ++it) {
        payload[it.key()] = it.value();
    }
    publishBusEvent("task.step.failed", "TASK", task.task_id, task.trace_id,
                    "task_service_cpp", payload, task.robot_id, task.task_id);
}

nlohmann::json defaultActionChunk(const std::string& robot_id)
{
    const auto mono_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                             std::chrono::steady_clock::now().time_since_epoch())
                             .count();
    const auto utc_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
    return {{"robot_id", robot_id},
            {"coordinate_frame", "base_link"},
            {"validity_duration_ms", 800},
            {"issued_at",
             {{"monotonic_ns", mono_ns},
              {"utc_ns", utc_ns},
              {"quality", "Synced"}}},
            {"target_state", {{"linear_velocity_mps", 0.0}}}};
}

}  // namespace

std::string resolveSkillManifestName(const std::string& skill_id)
{
    static const std::unordered_map<std::string, std::string> kAlias = {
        {"scene.capture", "observe_scene"},
        {"scene.detect", "observe_scene"},
        {"voice.reply", "observe_scene"},
        {"navigation.move_to", "navigate_to"},
        {"nav.move", "navigate_to"},
        {"manipulation.grasp", "grasp_object"},
    };
    if (const auto iter = kAlias.find(skill_id); kAlias.end() != iter) {
        return iter->second;
    }
    return skill_id;
}

bool StubTaskOrchestrator::fetchPlan(const TaskRecord&, std::vector<TaskStep>&,
                                     OrchestratorError&)
{
    return false;
}

bool StubTaskOrchestrator::executeSteps(TaskRecord&, OrchestratorError&)
{
    return true;
}

bool StubTaskOrchestrator::requestReplan(const TaskRecord&,
                                         const OrchestratorError&,
                                         std::vector<TaskStep>&,
                                         OrchestratorError&)
{
    return false;
}

HttpTaskOrchestrator::HttpTaskOrchestrator(HttpOrchestratorConfig config)
    : m_config(std::move(config))
{
}

namespace {

bool parsePlanSteps(const nlohmann::json& parsed, std::vector<TaskStep>& out_steps,
                    OrchestratorError& err)
{
    if (parsed.is_discarded() || !parsed.value("success", false)) {
        err = {"E-TASK-0503", parsed.value("error", "agent start 响应无效")};
        return false;
    }
    const nlohmann::json& steps_json =
        parsed.contains("steps")
            ? parsed["steps"]
            : parsed.value("task_graph", nlohmann::json::object())["steps"];
    if (!steps_json.is_array()) {
        err = {"E-TASK-0504", "plan 缺少 steps"};
        return false;
    }
    out_steps.clear();
    for (const auto& item : steps_json) {
        TaskStep step;
        step.step_id = item.value("step_id", item.value("node_id", ""));
        step.skill_id = item.value("skill_id", "");
        if (item.contains("dependencies") && item["dependencies"].is_array()) {
            for (const auto& dependency : item["dependencies"]) {
                step.dependencies.push_back(dependency.get<std::string>());
            }
        }
        if (!step.step_id.empty() && !step.skill_id.empty()) {
            out_steps.push_back(std::move(step));
        }
    }
    if (out_steps.empty()) {
        err = {"E-TASK-0505", "plan steps 为空"};
        return false;
    }
    return true;
}

}  // namespace

bool HttpTaskOrchestrator::fetchPlan(const TaskRecord& task,
                                     std::vector<TaskStep>& out_steps,
                                     OrchestratorError& err)
{
    httplib::Client client(m_config.intelligence_base);
    client.set_connection_timeout(m_config.plan_timeout_sec, 0);
    client.set_read_timeout(m_config.plan_timeout_sec, 0);

    nlohmann::json body = {{"task_id", task.task_id},
                           {"robot_id", task.robot_id},
                           {"trace_id", task.trace_id},
                           {"input", {{"type", task.input.type},
                                      {"content", task.input.content}}},
                           {"constraints",
                            {{"safety_profile", task.constraints.safety_profile},
                             {"deadline_ms", task.constraints.deadline_ms}}},
                           {"config", {{"enable_memory", true},
                                       {"enable_reasoning", true}}}};
    traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Plan,
             "请求 P02 StartAgent（携带任务目标）",
             {{"trace_id", task.trace_id},
              {"task_id", task.task_id},
              {"robot_id", task.robot_id},
              {"goal", clipLogText(task.input.content, 200)},
              {"safety_profile", task.constraints.safety_profile},
              {"deadline_ms", std::to_string(task.constraints.deadline_ms)}});
    const auto response =
        client.Post("/v1/agent/start", body.dump(), "application/json");
    if (!response) {
        err = {"E-TASK-0501", "无法连接 intelligence Agent 服务"};
        return false;
    }
    if (response->status < 200 || response->status >= 300) {
        std::string detail =
            "agent start HTTP " + std::to_string(response->status);
        nlohmann::json error_body =
            nlohmann::json::parse(response->body, nullptr, false);
        if (!error_body.is_discarded() && error_body.contains("error")) {
            if (error_body["error"].is_string()) {
                detail += "; " + error_body["error"].get<std::string>();
            } else {
                detail += "; " + error_body["error"].dump();
            }
        }
        err = {"E-TASK-0502", detail};
        return false;
    }
    nlohmann::json parsed =
        nlohmann::json::parse(response->body, nullptr, false);
    if (!parsePlanSteps(parsed, out_steps, err)) {
        return false;
    }
    if (parsed.contains("agent_id")) {
        m_task_to_agent[task.task_id] = parsed["agent_id"].get<std::string>();
    }
    traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Plan,
             "StartAgent 完成，已获取 Task Graph",
             {{"trace_id", task.trace_id},
              {"robot_id", task.robot_id},
              {"task_id", task.task_id},
              {"goal", clipLogText(task.input.content, 200)},
              {"step_count", std::to_string(out_steps.size())},
              {"plan_id", parsed.value("plan_id", "")},
              {"agent_id", parsed.value("agent_id", "")}});
    return true;
}

bool HttpTaskOrchestrator::requestReplan(const TaskRecord& task,
                                         const OrchestratorError& cause,
                                         std::vector<TaskStep>& out_steps,
                                         OrchestratorError& err)
{
    const auto agent_iter = m_task_to_agent.find(task.task_id);
    if (m_task_to_agent.end() == agent_iter) {
        return false;
    }
    httplib::Client client(m_config.intelligence_base);
    client.set_read_timeout(m_config.plan_timeout_sec, 0);
    nlohmann::json body = {{"trigger", "SKILL_FAILURE"},
                           {"reason", cause.detail.empty() ? cause.code
                                                            : cause.detail},
                           {"preserve_completed_nodes", true}};
    const auto response = client.Post(
        ("/v1/agent/" + agent_iter->second + "/replan").c_str(), body.dump(),
        "application/json");
    if (!response || response->status < 200 || response->status >= 300) {
        err = {"E-TASK-0520", "RequestReplan 失败"};
        return false;
    }
    nlohmann::json parsed =
        nlohmann::json::parse(response->body, nullptr, false);
    if (!parsePlanSteps(parsed, out_steps, err)) {
        return false;
    }
    traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Plan,
             "RequestReplan 完成",
             {{"trace_id", task.trace_id},
              {"task_id", task.task_id},
              {"agent_id", agent_iter->second},
              {"step_count", std::to_string(out_steps.size())}});
    return true;
}

bool HttpTaskOrchestrator::executeSteps(TaskRecord& task, OrchestratorError& err)
{
    const auto ordered = topologicalSteps(task.steps);
    httplib::Client skill_client(m_config.skill_base);
    skill_client.set_read_timeout(m_config.skill_poll_timeout_sec, 0);
    httplib::Client control_client(m_config.control_base);
    control_client.set_read_timeout(10, 0);

    const std::string skill_scope = "dev.skill.invoke,app.skill.read";
    const nlohmann::json ctx = fetchTaskContext(task);
    std::string chained_object_ref;
    ensureStepOutcomes(task);

    traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Schedule,
             "开始按步骤执行技能链",
             {{"trace_id", task.trace_id},
              {"task_id", task.task_id},
              {"step_count", std::to_string(ordered.size())}});

    for (const auto& step : ordered) {
        const std::string skill_name = resolveSkillManifestName(step.skill_id);
        if (auto* row = outcomeFor(task, step.step_id)) {
            row->state = "RUNNING";
        }
        task.failed_step_id.reset();
        task.failed_skill_id.reset();

        traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Skill,
                 "正在实例化技能步骤",
                 {{"trace_id", task.trace_id},
                  {"task_id", task.task_id},
                  {"goal", clipLogText(task.input.content, 120)},
                  {"step_id", step.step_id},
                  {"skill_id", step.skill_id},
                  {"skill_name", skill_name}});
        nlohmann::json skill_input =
            defaultSkillInput(skill_name, task, ctx, chained_object_ref, step);
        if (!task.input.content.empty()) {
            skill_input["_task_goal"] = task.input.content;
        }
        nlohmann::json create_body = {
            {"robot_id", task.robot_id},
            {"task_id", task.task_id},
            {"trace_id", task.trace_id},
            {"input", std::move(skill_input)},
            {"test_mode", true}};

        publishBusEvent(
            "task.step.started", "TASK", task.task_id, task.trace_id,
            "task_service_cpp",
            {{"step_id", step.step_id},
             {"skill_id", step.skill_id},
             {"skill_name", skill_name}},
            task.robot_id, task.task_id);

        httplib::Headers headers = {{"X-Auth-Scope", skill_scope}};
        const auto create_resp = skill_client.Post(
            "/v1/skills/" + skill_name + "/instances", headers, create_body.dump(),
            "application/json");
        if (!create_resp) {
            assignError(err, "E-TASK-0510", "Skill 服务不可达: " + step.skill_id,
                        step, "instantiate");
            if (auto* row = outcomeFor(task, step.step_id)) {
                row->state = "FAILED";
                row->failure = FailureInfo{"SKILL", err.code, err.detail};
            }
            task.failed_step_id = step.step_id;
            task.failed_skill_id = step.skill_id;
            publishStepFailed(task, step, skill_name, err);
            return false;
        }
        if (create_resp->status < 200 || create_resp->status >= 300) {
            assignError(err, "E-TASK-0511",
                        skillInstantiateDetail(create_resp->status,
                                               create_resp->body),
                        step, "instantiate");
            if (auto* row = outcomeFor(task, step.step_id)) {
                row->state = "FAILED";
                row->failure = FailureInfo{"SKILL", err.code, err.detail};
            }
            task.failed_step_id = step.step_id;
            task.failed_skill_id = step.skill_id;
            nlohmann::json skill_err_body =
                nlohmann::json::parse(create_resp->body, nullptr, false);
            nlohmann::json extra = {{"http_status", create_resp->status}};
            if (!skill_err_body.is_discarded()) {
                extra["skill_error"] = skill_err_body;
            }
            publishStepFailed(task, step, skill_name, err, extra);
            return false;
        }
        nlohmann::json inst =
            nlohmann::json::parse(create_resp->body, nullptr, false);
        if (inst.is_discarded() || !inst.contains("instance_id")) {
            assignError(err, "E-TASK-0512", "Skill 响应无 instance_id", step,
                        "instantiate");
            if (auto* row = outcomeFor(task, step.step_id)) {
                row->state = "FAILED";
                row->failure = FailureInfo{"SKILL", err.code, err.detail};
            }
            task.failed_step_id = step.step_id;
            task.failed_skill_id = step.skill_id;
            publishStepFailed(task, step, skill_name, err);
            return false;
        }
        const std::string instance_id = inst["instance_id"].get<std::string>();

        const auto deadline = std::chrono::steady_clock::now() +
                              std::chrono::seconds(m_config.skill_poll_timeout_sec);
        std::string terminal_state;
        nlohmann::json last_status = nlohmann::json::object();
        while (std::chrono::steady_clock::now() < deadline) {
            const auto poll =
                skill_client.Get("/v1/skills/instances/" + instance_id, headers);
            if (!poll) {
                assignError(err, "E-TASK-0513", "Skill 轮询失败", step, "poll");
                if (auto* row = outcomeFor(task, step.step_id)) {
                    row->state = "FAILED";
                    row->failure = FailureInfo{"SKILL", err.code, err.detail};
                }
                task.failed_step_id = step.step_id;
                task.failed_skill_id = step.skill_id;
                publishStepFailed(task, step, skill_name, err,
                                  {{"instance_id", instance_id}});
                return false;
            }
            nlohmann::json status =
                nlohmann::json::parse(poll->body, nullptr, false);
            if (status.is_discarded() || !status.contains("state")) {
                assignError(err, "E-TASK-0514", "Skill 状态响应无效", step,
                            "poll");
                if (auto* row = outcomeFor(task, step.step_id)) {
                    row->state = "FAILED";
                    row->failure = FailureInfo{"SKILL", err.code, err.detail};
                }
                task.failed_step_id = step.step_id;
                task.failed_skill_id = step.skill_id;
                publishStepFailed(task, step, skill_name, err);
                return false;
            }
            last_status = status;
            terminal_state = status["state"].get<std::string>();
            if ("SUCCEEDED" == terminal_state || "FAILED" == terminal_state ||
                "CANCELED" == terminal_state) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        if ("SUCCEEDED" != terminal_state) {
            std::string skill_msg = terminal_state;
            if (last_status.contains("error") &&
                last_status["error"].is_string()) {
                skill_msg = last_status["error"].get<std::string>();
            } else if (last_status.contains("message") &&
                       last_status["message"].is_string()) {
                skill_msg = last_status["message"].get<std::string>();
            }
            assignError(err, "E-TASK-0515",
                        "技能终态 " + terminal_state + ": " + skill_msg, step,
                        "poll");
            traceLog(LogLevel::Error, "SVC-任务", ChainPhase::Fail,
                     "技能步骤未成功结束",
                     {{"trace_id", task.trace_id},
                      {"task_id", task.task_id},
                      {"step_id", step.step_id},
                      {"skill_id", step.skill_id},
                      {"skill_name", skill_name},
                      {"instance_id", instance_id},
                      {"terminal_state", terminal_state}});
            if (auto* row = outcomeFor(task, step.step_id)) {
                row->state = "FAILED";
                row->failure = FailureInfo{"SKILL", err.code, err.detail};
            }
            task.failed_step_id = step.step_id;
            task.failed_skill_id = step.skill_id;
            publishStepFailed(task, step, skill_name, err,
                              {{"instance_id", instance_id},
                               {"terminal_state", terminal_state},
                               {"skill_status", last_status}});
            return false;
        }

        if (last_status.contains("output") &&
            last_status["output"].is_object()) {
            const auto& out = last_status["output"];
            if (out.contains("object_ref") && out["object_ref"].is_string()) {
                chained_object_ref = out["object_ref"].get<std::string>();
            }
        }

        if (auto* row = outcomeFor(task, step.step_id)) {
            row->state = "SUCCEEDED";
        }

        traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Skill,
                 "技能步骤执行成功",
                 {{"trace_id", task.trace_id},
                  {"task_id", task.task_id},
                  {"step_id", step.step_id},
                  {"skill_name", skill_name},
                  {"instance_id", instance_id}});
        publishBusEvent(
            "task.step.succeeded", "TASK", task.task_id, task.trace_id,
            "task_service_cpp",
            {{"step_id", step.step_id},
             {"skill_name", skill_name},
             {"instance_id", instance_id}},
            task.robot_id, task.task_id);

        nlohmann::json chunk = defaultActionChunk(task.robot_id);
        const auto validate = control_client.Post(
            "/v1/actions/chunks/validate", chunk.dump(), "application/json");
        if (!validate) {
            assignError(err, "E-TASK-0516", "Control 服务不可达", step,
                        "safety");
            if (auto* row = outcomeFor(task, step.step_id)) {
                row->state = "FAILED";
                row->failure = FailureInfo{"SAFETY", err.code, err.detail};
            }
            task.failed_step_id = step.step_id;
            task.failed_skill_id = step.skill_id;
            publishStepFailed(task, step, skill_name, err);
            return false;
        }
        nlohmann::json verdict =
            nlohmann::json::parse(validate->body, nullptr, false);
        const bool allowed = verdict.value("allowed", false);
        traceLog(allowed ? LogLevel::Info : LogLevel::Warn, "SVC-任务",
                 ChainPhase::Safety,
                 allowed ? "动作块安全校验通过" : "动作块安全校验拒绝",
                 {{"trace_id", task.trace_id},
                  {"step_id", step.step_id},
                  {"allowed", allowed ? "true" : "false"}});
        if (validate->status < 200 || validate->status >= 300 || !allowed) {
            assignError(err, "E-TASK-0517", "Action Chunk 安全校验未通过", step,
                        "safety");
            if (auto* row = outcomeFor(task, step.step_id)) {
                row->state = "FAILED";
                row->failure = FailureInfo{"SAFETY", err.code, err.detail};
            }
            task.failed_step_id = step.step_id;
            task.failed_skill_id = step.skill_id;
            publishStepFailed(task, step, skill_name, err,
                              {{"allowed", allowed}});
            return false;
        }
    }
    traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Exit, "全部步骤执行完成",
             {{"trace_id", task.trace_id}, {"task_id", task.task_id}});
    return true;
}

ITaskOrchestrator& defaultOrchestratorForProcess()
{
    static StubTaskOrchestrator kStub;
    static HttpTaskOrchestrator kHttp([] {
        HttpOrchestratorConfig config;
        config.intelligence_base =
            envOr("HTWOS_INTELLIGENCE_URL", "http://127.0.0.1:8091");
        config.skill_base = envOr("HTWOS_SKILL_URL", "http://127.0.0.1:8301");
        config.control_base = envOr("HTWOS_CONTROL_URL", "http://127.0.0.1:8095");
        return config;
    }());
    return executorModeIsHttp() ? static_cast<ITaskOrchestrator&>(kHttp)
                                : static_cast<ITaskOrchestrator&>(kStub);
}

}  // namespace htwos::task_service