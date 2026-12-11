/**
 * @file json_codec.cpp
 * @brief JSON 编解码实现
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include "htwos/task_service/json_codec.hpp"

namespace htwos::task_service {

namespace {

const char* clockQualityToString(ClockQuality quality)
{
    switch (quality) {
        case ClockQuality::Synced:
            return "Synced";
        case ClockQuality::PtpLocked:
            return "PtpLocked";
        case ClockQuality::Unknown:
            return "Unknown";
        default:
            return "FreeRun";
    }
}

}  // namespace

nlohmann::json stampToJson(const Stamp& stamp)
{
    return {{"monotonic_ns", stamp.monotonic_ns},
            {"utc_ns", stamp.utc_ns},
            {"quality", clockQualityToString(stamp.quality)}};
}

namespace {

ClockQuality clockQualityFromString(const std::string& name)
{
    if (name == "Synced") {
        return ClockQuality::Synced;
    }
    if (name == "PtpLocked") {
        return ClockQuality::PtpLocked;
    }
    if (name == "Unknown") {
        return ClockQuality::Unknown;
    }
    return ClockQuality::FreeRun;
}

Stamp stampFromJson(const nlohmann::json& stamp_json)
{
    Stamp stamp;
    stamp.monotonic_ns = stamp_json.value("monotonic_ns", 0LL);
    stamp.utc_ns = stamp_json.value("utc_ns", 0LL);
    stamp.quality =
        clockQualityFromString(stamp_json.value("quality", "FreeRun"));
    return stamp;
}

}  // namespace

std::vector<TaskStep> parseSteps(const nlohmann::json& step_array)
{
    std::vector<TaskStep> steps;
    if (!step_array.is_array()) {
        return steps;
    }
    for (const auto& item : step_array) {
        TaskStep step;
        step.step_id = item.value("step_id", "");
        step.skill_id = item.value("skill_id", "");
        if (item.contains("dependencies") && item["dependencies"].is_array()) {
            for (const auto& dep : item["dependencies"]) {
                step.dependencies.push_back(dep.get<std::string>());
            }
        }
        if (!step.step_id.empty() && !step.skill_id.empty()) {
            steps.push_back(std::move(step));
        }
    }
    return steps;
}

ParsedRequest parseCreateRequest(const nlohmann::json& body)
{
    ParsedRequest parsed;
    parsed.body.robot_id = body.value("robot_id", "");

    if (body.contains("goal")) {
        parsed.legacy_mode = true;
        if (body["goal"].is_string()) {
            parsed.body.legacy_goal = body["goal"].get<std::string>();
        } else {
            parsed.body.legacy_goal = body["goal"].dump();
        }
        parsed.body.legacy_steps =
            parseSteps(body.value("steps", nlohmann::json::array()));
        parsed.body.legacy_metadata_hold =
            body.contains("metadata") &&
            body["metadata"].value("hold_after_running", false);
        parsed.body.priority = 100;
        if (body.contains("priority") && body["priority"].is_string()) {
            const std::string priority_label =
                body["priority"].get<std::string>();
            if ("P0" == priority_label) {
                parsed.body.priority = 0;
            } else if ("P1" == priority_label) {
                parsed.body.priority = 25;
            } else if ("P3" == priority_label) {
                parsed.body.priority = 175;
            } else if ("P4" == priority_label) {
                parsed.body.priority = 220;
            }
        }
        if (body.contains("deadline_ms")) {
            parsed.body.constraints.deadline_ms =
                body.value("deadline_ms", 60'000);
        }
        if (body.contains("idempotency_key")) {
            const auto key = body.value("idempotency_key", std::string{});
            if (!key.empty()) {
                parsed.body.idempotency_key = key;
            }
        }
        parsed.body.dry_run = body.value("dry_run", false);
        parsed.body.source = {"app", "legacy_client", "user-legacy",
                              {"app.task.create"}};
        return parsed;
    }

    if (body.contains("source") && body["source"].is_object()) {
        const auto& source = body["source"];
        parsed.body.source.channel = source.value("channel", "app");
        parsed.body.source.application = source.value("application", "");
        parsed.body.source.user_id = source.value("user_id", "");
        if (source.contains("auth_scope") && source["auth_scope"].is_array()) {
            for (const auto& scope : source["auth_scope"]) {
                parsed.body.source.auth_scope.push_back(
                    scope.get<std::string>());
            }
        }
    } else {
        parsed.body.source = {"app", "http_client", "user-anonymous",
                              {"app.task.create"}};
    }

    if (!body.contains("input") || !body["input"].is_object()) {
        parsed.legacy_mode = false;
        return parsed;
    }
    const auto& input = body["input"];
    parsed.body.input.type = input.value("type", "text");
    if (input.contains("content") && input["content"].is_string()) {
        parsed.body.input.content = input["content"].get<std::string>();
    } else if (input.contains("content") && input["content"].is_object()) {
        parsed.body.input.content = input["content"].dump();
    }
    parsed.body.input.locale = input.value("locale", "zh-CN");

    if (body.contains("constraints")) {
        const auto& constraints = body["constraints"];
        parsed.body.constraints.deadline_ms =
            constraints.value("deadline_ms", 60'000);
        parsed.body.constraints.max_retry = constraints.value("max_retry", 2);
        parsed.body.constraints.safety_profile =
            constraints.value("safety_profile", "normal");
        parsed.body.constraints.allow_cloud =
            constraints.value("allow_cloud", true);
    }

    parsed.body.priority = body.value("priority", 100);
    if (body.contains("idempotency_key")) {
        const auto key = body.value("idempotency_key", std::string{});
        if (!key.empty()) {
            parsed.body.idempotency_key = key;
        }
    }
    if (body.contains("context")) {
        const auto session =
            body["context"].value("session_id", std::string{});
        if (!session.empty()) {
            parsed.body.session_id = session;
        }
    }
    parsed.body.legacy_steps =
        parseSteps(body.value("steps", nlohmann::json::array()));
    return parsed;
}

namespace {

nlohmann::json taskSourceJson(const TaskRecord& task)
{
    nlohmann::json scopes = nlohmann::json::array();
    for (const auto& scope : task.source.auth_scope) {
        scopes.push_back(scope);
    }
    return {{"channel", task.source.channel},
            {"application", task.source.application},
            {"user_id", task.source.user_id},
            {"auth_scope", std::move(scopes)}};
}

nlohmann::json taskConstraintsJson(const TaskRecord& task)
{
    return {{"deadline_ms", task.constraints.deadline_ms},
            {"max_retry", task.constraints.max_retry},
            {"safety_profile", task.constraints.safety_profile},
            {"allow_cloud", task.constraints.allow_cloud}};
}

void appendTaskRequestSummary(nlohmann::json& json_body,
                              const TaskRecord& task)
{
  // 契约层始终暴露可读目标，避免 202/status 只有 task_id 看不出用户说了什么。
    json_body["goal"] = task.input.content;
    json_body["source"] = taskSourceJson(task);
    json_body["constraints"] = taskConstraintsJson(task);
    json_body["input"] = {{"type", task.input.type},
                          {"content", task.input.content},
                          {"locale", task.input.locale}};
}

}  // namespace

nlohmann::json taskToContractJson(const TaskRecord& task, bool include_detail)
{
    nlohmann::json json_body = {
        {"task_id", task.task_id},
        {"state", taskStateToString(task.state)},
        {"robot_id", task.robot_id},
        {"trace_id", task.trace_id},
        {"plan_version", task.plan_version},
        {"recovering", task.recovering},
        {"created_at", stampToJson(task.created_at)},
        {"updated_at", stampToJson(task.updated_at)},
        {"links",
         {{"status", task.links.status},
          {"events", task.links.events},
          {"cancel", task.links.cancel},
          {"pause", task.links.pause}}}};
    if (task.failure) {
        json_body["failure"] = {{"domain", task.failure->domain},
                                {"code", task.failure->code},
                                {"detail", task.failure->detail}};
    } else {
        json_body["failure"] = nullptr;
    }
    if (task.failed_step_id) {
        json_body["failed_step_id"] = *task.failed_step_id;
    }
    if (task.failed_skill_id) {
        json_body["failed_skill_id"] = *task.failed_skill_id;
    }
    appendTaskRequestSummary(json_body, task);
    if (include_detail) {
        json_body["steps"] = nlohmann::json::array();
        for (const auto& step : task.steps) {
            nlohmann::json row = {{"step_id", step.step_id},
                                  {"skill_id", step.skill_id},
                                  {"dependencies", step.dependencies},
                                  {"state", "PENDING"}};
            for (const auto& outcome : task.step_outcomes) {
                if (outcome.step_id != step.step_id) {
                    continue;
                }
                row["state"] = outcome.state;
                if (outcome.failure) {
                    row["failure"] = {{"domain", outcome.failure->domain},
                                      {"code", outcome.failure->code},
                                      {"detail", outcome.failure->detail}};
                }
                break;
            }
            json_body["steps"].push_back(std::move(row));
        }
        nlohmann::json outcomes = nlohmann::json::array();
        for (const auto& outcome : task.step_outcomes) {
            nlohmann::json item = {{"step_id", outcome.step_id},
                                   {"skill_id", outcome.skill_id},
                                   {"state", outcome.state}};
            if (outcome.failure) {
                item["failure"] = {{"domain", outcome.failure->domain},
                                   {"code", outcome.failure->code},
                                   {"detail", outcome.failure->detail}};
            }
            outcomes.push_back(std::move(item));
        }
        json_body["step_outcomes"] = std::move(outcomes);
    }
    return json_body;
}

std::optional<TaskRecord> taskFromContractJson(const nlohmann::json& body)
{
    const std::string task_id = body.value("task_id", std::string{});
    if (task_id.empty()) {
        return std::nullopt;
    }
    TaskRecord task;
    task.task_id = task_id;
    task.robot_id = body.value("robot_id", std::string{});
    task.trace_id = body.value("trace_id", std::string{});
    task.plan_version = body.value("plan_version", 0);
    task.recovering = body.value("recovering", false);
    if (body.contains("created_at")) {
        task.created_at = stampFromJson(body["created_at"]);
    }
    if (body.contains("updated_at")) {
        task.updated_at = stampFromJson(body["updated_at"]);
    }
    if (auto state = taskStateFromString(body.value("state", "CREATED"))) {
        task.state = *state;
    }
    if (body.contains("input") && body["input"].is_object()) {
        const auto& input = body["input"];
        task.input.type = input.value("type", "text");
        task.input.content = input.value("content", std::string{});
        task.input.locale = input.value("locale", "zh-CN");
    } else if (body.contains("goal")) {
        task.input.content = body.value("goal", std::string{});
    }
    if (body.contains("constraints") && body["constraints"].is_object()) {
        const auto& constraints = body["constraints"];
        task.constraints.deadline_ms = constraints.value("deadline_ms", 60'000);
        task.constraints.max_retry = constraints.value("max_retry", 2);
        task.constraints.safety_profile =
            constraints.value("safety_profile", "normal");
        task.constraints.allow_cloud = constraints.value("allow_cloud", true);
    }
    if (body.contains("failure") && !body["failure"].is_null()) {
        const auto& failure = body["failure"];
        task.failure = FailureInfo{failure.value("domain", "TASK"),
                                   failure.value("code", ""),
                                   failure.value("detail", "")};
    }
    if (body.contains("failed_step_id") && body["failed_step_id"].is_string()) {
        task.failed_step_id = body["failed_step_id"].get<std::string>();
    }
    if (body.contains("failed_skill_id") && body["failed_skill_id"].is_string()) {
        task.failed_skill_id = body["failed_skill_id"].get<std::string>();
    }
    task.steps = parseSteps(body.value("steps", nlohmann::json::array()));
    if (body.contains("step_outcomes") && body["step_outcomes"].is_array()) {
        for (const auto& row : body["step_outcomes"]) {
            StepOutcome outcome;
            outcome.step_id = row.value("step_id", "");
            outcome.skill_id = row.value("skill_id", "");
            outcome.state = row.value("state", "PENDING");
            if (row.contains("failure") && !row["failure"].is_null()) {
                const auto& failure = row["failure"];
                outcome.failure =
                    FailureInfo{failure.value("domain", "TASK"),
                                failure.value("code", ""),
                                failure.value("detail", "")};
            }
            task.step_outcomes.push_back(std::move(outcome));
        }
    }
    return task;
}

nlohmann::json taskToLegacyJson(const TaskRecord& task)
{
    return {
        {"success", true},
        {"task",
         {{"task_id", task.task_id},
          {"goal", task.input.content},
          {"robot_id", task.robot_id},
          {"status", legacyStatusAlias(task.state)},
          {"state", taskStateToString(task.state)},
          {"trace_id", task.trace_id},
          {"request_id", task.request_id},
          {"priority", task.priority},
          {"steps", taskToContractJson(task, true)["steps"]}}}};
}

nlohmann::json errorJson(const std::string& code, const std::string& message,
                         const std::optional<std::string>& trace_id,
                         const std::optional<std::string>& request_id)
{
    nlohmann::json json_body = {
        {"success", false},
        {"error", {{"code", code}, {"message", message}}}};
    if (trace_id) {
        json_body["trace_id"] = *trace_id;
    }
    if (request_id) {
        json_body["request_id"] = *request_id;
    }
    return json_body;
}

}  // namespace htwos::task_service