/**
 * @brief P02 robot-intelligence：Agent Runtime（时序图 01 System 2）
 */
#include <iostream>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "htwos/common/trace_file_sink.hpp"
#include "htwos/common/trace_log.hpp"
#include "htwos/intelligence/agent_runtime.hpp"
#include "htwos/intelligence/plan_builder.hpp"
#include "htwos/intelligence/types.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::traceLog;
using htwos::intelligence::AgentRuntime;
using htwos::intelligence::StartAgentRequest;
using htwos::intelligence::buildLegacyPlanResponse;
using htwos::intelligence::defaultAgentRuntime;

namespace {

StartAgentRequest parseStartBody(const nlohmann::json& body)
{
    StartAgentRequest req;
    req.task_id = body.value("task_id", "");
    req.robot_id = body.value("robot_id", "");
    req.trace_id = body.value("trace_id", "");
    req.input = body.value("input", nlohmann::json::object());
    req.constraints = body.value("constraints", nlohmann::json::object());
    req.config = body.value("config", nlohmann::json::object());
    return req;
}

}  // namespace

int main(int argc, char** argv)
{
    htwos::common::initServiceFileLogging("intelligence_service_cpp");

    int port = 8091;
    for (int i = 1; i < argc; ++i) {
        if (std::string("--port") == argv[i] && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        }
    }

    AgentRuntime& runtime = defaultAgentRuntime();
    httplib::Server server;

    server.Get("/v1/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(
            nlohmann::json{{"status", "ok"},
                           {"service", "robot-intelligence"},
                           {"process_id", "P02"},
                           {"contract", "agent@1.0.0"},
                           {"capabilities",
                            {"StartAgent", "RequestReplan", "GetAgentStatus",
                             "StopAgent"}}}
                .dump(),
            "application/json");
    });

    server.Post("/v1/agent/start",
                [&runtime](const httplib::Request& req, httplib::Response& res) {
                    nlohmann::json body =
                        nlohmann::json::parse(req.body, nullptr, false);
                    if (body.is_discarded()) {
                        res.status = 400;
                        res.set_content(R"({"success":false,"error":"invalid json"})",
                                        "application/json");
                        return;
                    }
                    std::string error;
                    const auto out =
                        runtime.startAgent(parseStartBody(body), error);
                    if (!error.empty()) {
                        res.status = 422;
                        res.set_content(
                            nlohmann::json{{"success", false}, {"error", error}}
                                .dump(),
                            "application/json");
                        return;
                    }
                    res.status = 200;
                    res.set_content(out.dump(), "application/json");
                });

    server.Get(R"(/v1/agent/([^/]+)/status)",
               [&runtime](const httplib::Request& req, httplib::Response& res) {
                   const std::string agent_id = req.matches[1].str();
                   const auto status = runtime.getAgentStatus(agent_id);
                   if (!status) {
                       res.status = 404;
                       return;
                   }
                   res.set_content(
                       nlohmann::json{{"success", true}, {"status", *status}}.dump(),
                       "application/json");
               });

    server.Post(R"(/v1/agent/([^/]+)/replan)",
                [&runtime](const httplib::Request& req, httplib::Response& res) {
                    const std::string agent_id = req.matches[1].str();
                    nlohmann::json body =
                        nlohmann::json::parse(req.body, nullptr, false);
                    if (body.is_discarded()) {
                        body = nlohmann::json::object();
                    }
                    std::string error;
                    const auto out =
                        runtime.requestReplan(agent_id, body, error);
                    if (!error.empty()) {
                        res.status = 422;
                        res.set_content(
                            nlohmann::json{{"success", false}, {"error", error}}
                                .dump(),
                            "application/json");
                        return;
                    }
                    res.set_content(out.dump(), "application/json");
                });

    server.Post(R"(/v1/agent/([^/]+)/stop)",
                [&runtime](const httplib::Request& req, httplib::Response& res) {
                    const std::string agent_id = req.matches[1].str();
                    nlohmann::json body =
                        nlohmann::json::parse(req.body, nullptr, false);
                    if (body.is_discarded()) {
                        body = nlohmann::json::object();
                    }
                    if (!runtime.stopAgent(agent_id,
                                           body.value("reason", "user"))) {
                        res.status = 404;
                        return;
                    }
                    res.set_content(nlohmann::json{{"success", true}}.dump(),
                                    "application/json");
                });

    server.Post("/v1/intelligence/plan",
                [&runtime](const httplib::Request& req, httplib::Response& res) {
                    nlohmann::json body =
                        nlohmann::json::parse(req.body, nullptr, false);
                    if (body.is_discarded()) {
                        body = nlohmann::json::object();
                    }
                    // 无时序图 01 的 task_id 时，用 trace_id 接入 StartAgent（仍保留无二者时的 legacy）
                    std::string task_id = body.value("task_id", "");
                    if (task_id.empty()) {
                        task_id = body.value("trace_id", "");
                        if (!task_id.empty()) {
                            body["task_id"] = task_id;
                        }
                    }
                    if (!task_id.empty()) {
                        std::string error;
                        const auto out =
                            runtime.startAgent(parseStartBody(body), error);
                        if (!error.empty()) {
                            res.status = 422;
                            res.set_content(
                                nlohmann::json{{"success", false},
                                               {"error", error}}
                                    .dump(),
                                "application/json");
                            return;
                        }
                        res.set_content(out.dump(), "application/json");
                        return;
                    }
                    res.set_content(buildLegacyPlanResponse(body).dump(),
                                    "application/json");
                });

    std::cout << "robot-intelligence (P02 Agent Runtime) :" << port << std::endl;
    return server.listen("0.0.0.0", port) ? 0 : 1;
}