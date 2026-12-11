/**
 * @file http_api.cpp
 * @brief Task HTTP 路由（§1.5 + Legacy /plan 扩展）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include "htwos/common/http_access_log.hpp"
#include "htwos/task_service/http_api.hpp"

using htwos::common::attachHttpAccessLogger;

#include "htwos/common/trace_log.hpp"
#include "htwos/task_service/json_codec.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::clipLogText;
using htwos::common::traceLog;

namespace htwos::task_service {

namespace {

bool wantsLegacy(const httplib::Request& request, bool body_legacy)
{
    if (body_legacy) {
        return true;
    }
    const auto header = request.get_header_value("X-HTWOS-Legacy-Envelope");
    return "1" == header || "true" == header;
}

std::string headerOr(const httplib::Request& request, const char* name,
                     const std::string& fallback)
{
    const auto value = request.get_header_value(name);
    return value.empty() ? fallback : value;
}

std::string previewGoalFromCreateBody(const nlohmann::json& body)
{
    if (body.contains("input") && body["input"].is_object() &&
        body["input"].contains("content")) {
        if (body["input"]["content"].is_string()) {
            return body["input"]["content"].get<std::string>();
        }
        return body["input"]["content"].dump();
    }
    if (body.contains("goal")) {
        if (body["goal"].is_string()) {
            return body["goal"].get<std::string>();
        }
        return body["goal"].dump();
    }
    return {};
}

}  // namespace

void registerRoutes(httplib::Server& server, HttpContext context)
{
    server.Get("/v1/health",
               [](const httplib::Request&, httplib::Response& response) {
                   response.set_content(
                       nlohmann::json{{"service", "task_service_cpp"},
                                      {"version", "0.1.0"},
                                      {"status", "ok"}}
                           .dump(),
                       "application/json");
               });

    server.Post("/v1/tasks", [context](const httplib::Request& request,
                                       httplib::Response& response) {
        const auto request_id =
            headerOr(request, "X-Request-Id", makeRequestId());
        std::string trace_id = headerOr(request, "X-Trace-Id", "");
        try {
            nlohmann::json body;
            try {
                body = nlohmann::json::parse(request.body);
            } catch (...) {
                const auto trace_id = headerOr(request, "X-Trace-Id", makeTraceId());
                response.status = 400;
                response.set_content(
                    errorJson("E-TASK-0001", "invalid json", trace_id,
                              request_id)
                        .dump(),
                    "application/json");
                return;
            }
            if (trace_id.empty() && body.contains("trace_id") &&
                body["trace_id"].is_string()) {
                trace_id = body["trace_id"].get<std::string>();
            }
            if (trace_id.empty()) {
                trace_id = makeTraceId();
            }
            traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Entry,
                     "HTTP 收到创建任务请求",
                     {{"trace_id", trace_id},
                      {"request_id", request_id},
                      {"robot_id", body.value("robot_id", std::string{})},
                      {"goal", clipLogText(previewGoalFromCreateBody(body), 200)},
                      {"body_len", std::to_string(request.body.size())}});
            const auto parsed = parseCreateRequest(body);
            const auto task = context.scheduler->submit(
                parsed.body, trace_id, request_id);
            traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Entry,
                     "HTTP 已受理创建任务",
                     {{"trace_id", task.trace_id},
                      {"task_id", task.task_id},
                      {"robot_id", task.robot_id},
                      {"goal", clipLogText(task.input.content, 200)},
                      {"state", taskStateToString(task.state)},
                      {"request_id", request_id}});
            if (wantsLegacy(request, parsed.legacy_mode)) {
                response.status = 201;
                nlohmann::json out = {
                    {"success", true},
                    {"task_id", task.task_id},
                    {"status", legacyStatusAlias(task.state)},
                    {"trace_id", task.trace_id},
                    {"request_id", task.request_id}};
                response.set_content(out.dump(), "application/json");
            } else {
                response.status = 202;
                response.set_content(taskToContractJson(task, false).dump(),
                                     "application/json");
            }
        } catch (const std::exception& ex) {
            response.status = 500;
            response.set_content(
                errorJson("E-TASK-0598", ex.what(), trace_id, request_id)
                    .dump(),
                "application/json");
        }
    });

    server.Get("/v1/tasks", [context](const httplib::Request& request,
                                      httplib::Response& response) {
        std::optional<std::string> robot_id;
        if (request.has_param("robot_id")) {
            robot_id = request.get_param_value("robot_id");
        }
        std::optional<TaskState> state;
        if (request.has_param("state")) {
            state = taskStateFromString(
                request.get_param_value("state"));
        } else if (request.has_param("status")) {
            state = taskStateFromString(
                request.get_param_value("status"));
        }
        const std::size_t limit =
            request.has_param("limit")
                ? static_cast<std::size_t>(
                      std::stoul(request.get_param_value("limit")))
                : 50;
        const std::size_t offset =
            request.has_param("offset")
                ? static_cast<std::size_t>(
                      std::stoul(request.get_param_value("offset")))
                : 0;
        const auto list_result =
            context.store->list(robot_id, state, limit, offset);
        nlohmann::json items = nlohmann::json::array();
        for (const auto& task : list_result.first) {
            items.push_back(taskToContractJson(task, false));
        }
        response.set_content(
            nlohmann::json{{"success", true},
                           {"items", items},
                           {"total", list_result.second}}
                .dump(),
            "application/json");
    });

    server.Get(R"(/v1/tasks/([^/]+)/status)",
               [context](const httplib::Request& request,
                         httplib::Response& response) {
                   const std::string task_id = request.matches[1];
                   const auto task = context.store->get(task_id);
                   if (!task) {
                       response.status = 404;
                       response.set_content(
                           errorJson("TASK_NOT_FOUND", "task not found",
                                     std::nullopt, std::nullopt)
                               .dump(),
                           "application/json");
                       return;
                   }
                   nlohmann::json out = {{"task_id", task->task_id},
                                         {"status", legacyStatusAlias(task->state)},
                                         {"state", taskStateToString(task->state)},
                                         {"goal", task->input.content},
                                         {"robot_id", task->robot_id},
                                         {"trace_id", task->trace_id},
                                         {"input",
                                          {{"type", task->input.type},
                                           {"locale", task->input.locale}}},
                                         {"source",
                                          {{"channel", task->source.channel},
                                           {"application", task->source.application},
                                           {"user_id", task->source.user_id}}},
                                         {"constraints",
                                          {{"deadline_ms",
                                            task->constraints.deadline_ms},
                                           {"safety_profile",
                                            task->constraints.safety_profile}}},
                                         {"updated_at", stampToJson(task->updated_at)}};
                   if (task->failure) {
                       out["message"] = task->failure->detail;
                   } else {
                       out["message"] = nullptr;
                   }
                   response.set_content(out.dump(), "application/json");
               });

    server.Post(R"(/v1/tasks/([^/]+)/cancel)",
                [context](const httplib::Request& request,
                          httplib::Response& response) {
                    const std::string task_id = request.matches[1];
                    const auto trace_id =
                        headerOr(request, "X-Trace-Id", makeTraceId());
                    const auto request_id =
                        headerOr(request, "X-Request-Id", makeRequestId());
                    if (!context.store->get(task_id)) {
                        response.status = 404;
                        response.set_content(
                            errorJson("TASK_NOT_FOUND", "task not found",
                                      trace_id, request_id)
                                .dump(),
                            "application/json");
                        return;
                    }
                    std::optional<std::string> reason;
                    if (!request.body.empty()) {
                        try {
                            const auto body =
                                nlohmann::json::parse(request.body);
                            reason = body.value("reason", std::string{});
                        } catch (...) {
                        }
                    }
                    const auto before = *context.store->get(task_id);
                    if (!isCancelable(before.state)) {
                        response.status = 409;
                        response.set_content(
                            errorJson("TASK_NOT_CANCELABLE",
                                      "task cannot be cancelled", trace_id,
                                      request_id)
                                .dump(),
                            "application/json");
                        return;
                    }
                    const auto after =
                        context.scheduler->cancel(task_id, reason);
                    response.set_content(
                        nlohmann::json{{"success", true},
                                       {"task_id", task_id},
                                       {"status",
                                        legacyStatusAlias(after->state)},
                                       {"state",
                                        taskStateToString(after->state)},
                                       {"trace_id", trace_id}}
                            .dump(),
                        "application/json");
                });

    server.Post(R"(/v1/tasks/([^/]+)/plan)",
                [context](const httplib::Request& request,
                          httplib::Response& response) {
                    const std::string task_id = request.matches[1];
                    const auto trace_id =
                        headerOr(request, "X-Trace-Id", makeTraceId());
                    const auto request_id =
                        headerOr(request, "X-Request-Id", makeRequestId());
                    if (!context.store->get(task_id)) {
                        response.status = 404;
                        response.set_content(
                            errorJson("TASK_NOT_FOUND", "task not found",
                                      trace_id, request_id)
                                .dump(),
                            "application/json");
                        return;
                    }
                    nlohmann::json body;
                    try {
                        body = nlohmann::json::parse(request.body);
                    } catch (...) {
                        response.status = 400;
                        response.set_content(
                            errorJson("E-TASK-0001", "invalid json",
                                      trace_id, request_id)
                                .dump(),
                            "application/json");
                        return;
                    }
                    const std::string plan_id = body.value("plan_id", "plan-1");
                    const auto steps = parseSteps(
                        body.value("steps", nlohmann::json::array()));
                    const auto task = context.scheduler->attachPlan(
                        task_id, plan_id, steps);
                    response.set_content(taskToLegacyJson(*task).dump(),
                                         "application/json");
                });

    server.Post(R"(/v1/tasks/([^/]+)/pause)",
                [context](const httplib::Request& request,
                          httplib::Response& response) {
                    const std::string task_id = request.matches[1];
                    const auto trace_id =
                        headerOr(request, "X-Trace-Id", makeTraceId());
                    if (!context.store->get(task_id)) {
                        response.status = 404;
                        response.set_content(
                            errorJson("TASK_NOT_FOUND", "task not found",
                                      trace_id, std::nullopt)
                                .dump(),
                            "application/json");
                        return;
                    }
                    const auto task =
                        context.scheduler->pause(task_id);
                    if (TaskState::PAUSED != task->state) {
                        response.status = 409;
                        response.set_content(
                            errorJson("TASK_NOT_PAUSABLE",
                                      "task cannot be paused", trace_id,
                                      std::nullopt)
                                .dump(),
                            "application/json");
                        return;
                    }
                    response.set_content(
                        nlohmann::json{{"success", true},
                                       {"task_id", task_id},
                                       {"status",
                                        legacyStatusAlias(task->state)},
                                       {"trace_id", trace_id}}
                            .dump(),
                        "application/json");
                });

    server.Post(R"(/v1/tasks/([^/]+)/safety_incident)",
                [context](const httplib::Request& request,
                          httplib::Response& response) {
                    const std::string task_id = request.matches[1];
                    const auto trace_id =
                        headerOr(request, "X-Trace-Id", makeTraceId());
                    if (!context.store->get(task_id)) {
                        response.status = 404;
                        response.set_content(
                            errorJson("TASK_NOT_FOUND", "task not found",
                                      trace_id, std::nullopt)
                                .dump(),
                            "application/json");
                        return;
                    }
                    std::string incident_ref;
                    std::string reason;
                    if (!request.body.empty()) {
                        nlohmann::json body =
                            nlohmann::json::parse(request.body, nullptr, false);
                        if (!body.is_discarded()) {
                            incident_ref = body.value("incident_ref", "");
                            reason = body.value("reason", "");
                        }
                    }
                    const auto task = context.scheduler->reportSafetyIncident(
                        task_id, incident_ref, reason);
                    if (!task) {
                        response.status = 404;
                        return;
                    }
                    response.set_content(
                        nlohmann::json{{"success", true},
                                       {"task_id", task_id},
                                       {"state", taskStateToString(task->state)},
                                       {"incident_ref", incident_ref},
                                       {"trace_id", trace_id}}
                            .dump(),
                        "application/json");
                });

    server.Post(R"(/v1/tasks/([^/]+)/resume)",
                [context](const httplib::Request& request,
                          httplib::Response& response) {
                    const std::string task_id = request.matches[1];
                    const auto trace_id =
                        headerOr(request, "X-Trace-Id", makeTraceId());
                    if (!context.store->get(task_id)) {
                        response.status = 404;
                        response.set_content(
                            errorJson("TASK_NOT_FOUND", "task not found",
                                      trace_id, std::nullopt)
                                .dump(),
                            "application/json");
                        return;
                    }
                    const auto task =
                        context.scheduler->resume(task_id);
                    if (TaskState::RUNNING != task->state) {
                        response.status = 409;
                        response.set_content(
                            errorJson("TASK_NOT_RESUMABLE",
                                      "task cannot be resumed", trace_id,
                                      std::nullopt)
                                .dump(),
                            "application/json");
                        return;
                    }
                    response.set_content(
                        nlohmann::json{{"success", true},
                                       {"task_id", task_id},
                                       {"status",
                                        legacyStatusAlias(task->state)},
                                       {"trace_id", trace_id}}
                            .dump(),
                        "application/json");
                });

    server.Get(R"(/v1/tasks/([^/]+)/events)",
               [context](const httplib::Request& request,
                         httplib::Response& response) {
                   const std::string task_id = request.matches[1];
                   if (!context.store->get(task_id)) {
                       response.status = 404;
                       response.set_content(
                           errorJson("TASK_NOT_FOUND", "task not found",
                                     std::nullopt, std::nullopt)
                               .dump(),
                           "application/json");
                       return;
                   }
                   nlohmann::json items = nlohmann::json::array();
                   for (const auto& event :
                        context.events->listForTask(task_id)) {
                       items.push_back(event);
                   }
                   response.set_content(
                       nlohmann::json{{"success", true}, {"items", items}}
                           .dump(),
                       "application/json");
               });

    server.Get(R"(/v1/tasks/([^/]+))",
               [context](const httplib::Request& request,
                         httplib::Response& response) {
                   const std::string task_id = request.matches[1];
                   const auto trace_id = headerOr(request, "X-Trace-Id", "");
                   const auto request_id =
                       headerOr(request, "X-Request-Id", "");
                   const auto task = context.store->get(task_id);
                   if (!task) {
                       response.status = 404;
                       response.set_content(
                           errorJson("TASK_NOT_FOUND", "task not found",
                                     trace_id, request_id)
                               .dump(),
                           "application/json");
                       return;
                   }
                   if (wantsLegacy(request, false)) {
                       response.set_content(taskToLegacyJson(*task).dump(),
                                            "application/json");
                   } else {
                       response.set_content(
                           taskToContractJson(*task, true).dump(),
                           "application/json");
                   }
               });

    attachHttpAccessLogger(server, "SVC-任务");
}

}  // namespace htwos::task_service