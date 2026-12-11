/**
 * @file http_server.cpp
 * @brief Task API 反向代理与健康检查（HTW-ROS-STD-001 P01）
 */
#include "htwos/gateway/http_server.hpp"

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <new>
#include <utility>

#include <unistd.h>

#include <httplib.h>

#include <nlohmann/json.hpp>

#include "htwos/common/http_access_log.hpp"
#include "htwos/common/trace_log.hpp"
#include "htwos/gateway/task_proxy_client.hpp"
#include "htwos/gateway/types.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::attachHttpAccessLogger;
using htwos::common::clipLogText;
using htwos::common::traceLog;

namespace htwos::gateway {

namespace {

std::string headerOr(const httplib::Request& request, const char* name,
                     const std::string& fallback)
{
    const auto value = request.get_header_value(name);
    return value.empty() ? fallback : value;
}

int taskProxyReadTimeoutSec()
{
    const char* env = std::getenv("GATEWAY_TASK_PROXY_READ_TIMEOUT_SEC");
    if (env && *env) {
        return std::max(5, std::atoi(env));
    }
    return 120;
}

nlohmann::json gatewayErrorJson(const char* code, const std::string& message)
{
    return {{"success", false},
            {"error", {{"code", code}, {"message", message}}}};
}

}  // namespace

void registerRoutes(httplib::Server& server, const std::string& task_base_url)
{
    const TaskServiceEndpoint task_upstream =
        parseTaskServiceEndpoint(task_base_url);

    server.set_exception_handler(
        [](const httplib::Request& request, httplib::Response& response,
           std::exception_ptr ep) {
            std::string message = "internal error";
            try {
                if (ep) {
                    std::rethrow_exception(ep);
                }
            } catch (const std::exception& ex) {
                message = ex.what();
            } catch (...) {
                message = "unknown exception";
            }
            traceLog(LogLevel::Error, "P01网关", ChainPhase::Fail,
                     "HTTP 处理未捕获异常",
                     {{"path", request.path}, {"detail", message}});
            response.status = 500;
            response.set_content(gatewayErrorJson("E-GW-1098", message).dump(),
                                 "application/json");
        });

    server.Get("/v1/health", [](const httplib::Request&,
                                httplib::Response& response) {
        nlohmann::json body = {
            {"status", "ok"},
            {"service", kServiceName},
            {"version", kServiceVersion},
            {"contract", kContractId},
            {"process_id", "P01"}};
        response.set_content(body.dump(), "application/json");
    });

    server.Get("/v1/runtime/health",
               [](const httplib::Request& request, httplib::Response& response) {
                   httplib::Request unused = request;
                   nlohmann::json body = {{"status", "ok"},
                                          {"service", kServiceName},
                                          {"contract", kContractId}};
                   response.set_content(body.dump(), "application/json");
               });

    auto proxyTask = [task_upstream](const httplib::Request& request,
                                     httplib::Response& response,
                                     const std::string& method,
                                     const std::string& path,
                                     const std::string& body) {
        try {
            const int read_timeout =
                ("POST" == method) ? taskProxyReadTimeoutSec() : 30;
            const std::string trace_id =
                headerOr(request, "X-Trace-Id", "");
            TaskProxyResponse upstream = forwardToTask(
                task_upstream, method, path, trace_id, body, read_timeout);
            response.status = upstream.status;
            response.set_content(std::move(upstream.body), upstream.content_type);
        } catch (const std::bad_alloc&) {
            response.status = 503;
            response.set_content(
                gatewayErrorJson(
                    "E-GW-1097",
                    "P01 task proxy memory error (upstream likely not reached)")
                    .dump(),
                "application/json");
        } catch (const std::exception& ex) {
            response.status = 503;
            response.set_content(
                gatewayErrorJson("E-GW-1099", ex.what()).dump(),
                "application/json");
        }
    };

    server.Post(
        "/v1/tasks",
        [task_upstream](const httplib::Request& request,
                        httplib::Response& response,
                        const httplib::ContentReader& content_reader) {
            constexpr std::size_t kMaxBody = 2 * 1024 * 1024;
            char body_path[] = "/tmp/htwos_gw_body_XXXXXX";
            const int body_fd = mkstemp(body_path);
            if (body_fd < 0) {
                response.status = 503;
                response.set_content(
                    gatewayErrorJson("E-GW-1099", "mkstemp failed").dump(),
                    "application/json");
                return;
            }

            std::size_t body_size = 0;
            const bool ok = content_reader([&](const char* data,
                                                 std::size_t data_length) {
                if (data_length > kMaxBody ||
                    body_size > kMaxBody - data_length) {
                    return false;
                }
                std::size_t written = 0;
                while (written < data_length) {
                    const ssize_t n = write(body_fd, data + written,
                                            data_length - written);
                    if (n <= 0) {
                        return false;
                    }
                    written += static_cast<std::size_t>(n);
                }
                body_size += data_length;
                return true;
            });
            close(body_fd);

            if (!ok) {
                unlink(body_path);
                response.status = 413;
                response.set_content(
                    gatewayErrorJson("E-GW-0002", "request body too large")
                        .dump(),
                    "application/json");
                return;
            }
            if (0 == body_size) {
                unlink(body_path);
                response.status = 400;
                response.set_content(
                    gatewayErrorJson("E-GW-0003", "request body required")
                        .dump(),
                    "application/json");
                return;
            }

            try {
                const int read_timeout = taskProxyReadTimeoutSec();
                const std::string trace_id =
                    headerOr(request, "X-Trace-Id", "");
                std::string goal_snip;
                std::string robot_id;
                try {
                    std::ifstream body_ifs(body_path);
                    const nlohmann::json create_json =
                        nlohmann::json::parse(body_ifs);
                    if (create_json.contains("robot_id") &&
                        create_json["robot_id"].is_string()) {
                        robot_id = create_json["robot_id"].get<std::string>();
                    }
                    if (create_json.contains("input") &&
                        create_json["input"].is_object() &&
                        create_json["input"].contains("content") &&
                        create_json["input"]["content"].is_string()) {
                        goal_snip = clipLogText(
                            create_json["input"]["content"].get<std::string>(),
                            160);
                    }
                } catch (...) {
                }
                traceLog(LogLevel::Info, "P01网关", ChainPhase::Entry,
                         "转发创建任务（代理 Task）",
                         {{"trace_id", trace_id},
                          {"robot_id", robot_id},
                          {"goal", goal_snip.empty() ? std::string("-")
                                                     : goal_snip},
                          {"body_bytes", std::to_string(body_size)}});
                TaskProxyResponse upstream = forwardToTaskWithBodyFile(
                    task_upstream, "/v1/tasks", trace_id, body_path, body_size,
                    read_timeout);
                std::string created_task_id;
                if (upstream.status >= 200 && upstream.status < 300 &&
                    !upstream.body.empty()) {
                    try {
                        const auto resp =
                            nlohmann::json::parse(upstream.body);
                        if (resp.contains("task_id") &&
                            resp["task_id"].is_string()) {
                            created_task_id =
                                resp["task_id"].get<std::string>();
                        }
                    } catch (...) {
                    }
                }
                traceLog(LogLevel::Info, "P01网关", ChainPhase::Entry,
                         "创建任务代理完成",
                         {{"trace_id", trace_id},
                          {"task_id", created_task_id},
                          {"goal", goal_snip.empty() ? std::string("-")
                                                     : goal_snip},
                          {"upstream_status",
                           std::to_string(upstream.status)}});
                unlink(body_path);
                response.status = upstream.status;
                response.set_content(std::move(upstream.body),
                                     upstream.content_type);
            } catch (const std::bad_alloc&) {
                unlink(body_path);
                response.status = 503;
                response.set_content(
                    gatewayErrorJson(
                        "E-GW-1097",
                        "P01 task proxy memory error (upstream likely not "
                        "reached)")
                        .dump(),
                    "application/json");
            } catch (const std::exception& ex) {
                unlink(body_path);
                response.status = 503;
                response.set_content(
                    gatewayErrorJson("E-GW-1099", ex.what()).dump(),
                    "application/json");
            }
        });

    server.Get(R"(/v1/tasks/(.+))", [&](const httplib::Request& request,
                                         httplib::Response& response) {
        const std::string path = "/v1/tasks/" + request.matches[1].str();
        proxyTask(request, response, "GET", path, "");
    });

    server.Get("/v1/tasks", [&](const httplib::Request& request,
                                 httplib::Response& response) {
        const std::string path =
            request.target.empty() ? std::string("/v1/tasks") : request.target;
        proxyTask(request, response, "GET", path, "");
    });

    attachHttpAccessLogger(server, "P01网关");
}

}  // namespace htwos::gateway