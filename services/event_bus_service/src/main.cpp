/**
 * @brief M0 Event Bus（独立进程，对齐 htwos.events.v1.EventBusService HTTP 映射）
 */
#include <iostream>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "htwos/common/http_access_log.hpp"
#include "htwos/common/trace_file_sink.hpp"
#include "htwos/common/trace_log.hpp"
#include "htwos/events/store.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::clipLogText;
using htwos::common::sanitizeLogToken;
using htwos::common::traceLog;

int main(int argc, char** argv)
{
    htwos::common::initServiceFileLogging("event_bus_service_cpp");

    int port = 8098;
    for (int i = 1; i < argc; ++i) {
        if (std::string("--port") == argv[i] && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        }
    }

    htwos::events::EventStore store;
    httplib::Server server;

    server.Get("/v1/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(
            nlohmann::json{{"status", "ok"},
                           {"service", "event-bus"},
                           {"process_id", "M0"},
                           {"contract", "events@1.0.0"},
                           {"capabilities", {"PublishEvent", "SubscribeEvents"}}}
                .dump(),
            "application/json");
    });

    server.Post("/v1/events/publish",
                [&store](const httplib::Request& req, httplib::Response& res) {
                    auto body = nlohmann::json::parse(req.body, nullptr, false);
                    if (body.is_discarded()) {
                        res.status = 400;
                        return;
                    }
                    nlohmann::json envelope =
                        body.contains("event") ? body["event"] : body;
                    const std::string event_type =
                        envelope.value("event_type", "");
                    const std::string trace_id =
                        envelope.value("trace_id", "");
                    const std::string task_id =
                        envelope.value("task_id", "");
                    const std::string entity_id =
                        envelope.value("entity_id", "");
                    const std::string source =
                        envelope.value("source_module", "");
                    std::string payload_snip;
                    if (envelope.contains("payload")) {
                        payload_snip = sanitizeLogToken(
                            envelope["payload"].dump(), 240);
                    }
                    std::string goal_field;
                    if (envelope.contains("payload") &&
                        envelope["payload"].is_object()) {
                        const auto& pay = envelope["payload"];
                        if (pay.contains("goal") && pay["goal"].is_string()) {
                            goal_field = pay["goal"].get<std::string>();
                        } else if (pay.contains("task_goal") &&
                                   pay["task_goal"].is_string()) {
                            goal_field = pay["task_goal"].get<std::string>();
                        }
                    }
                    traceLog(LogLevel::Info, "M0事件总线", ChainPhase::Entry,
                             "收到并汇总事件",
                             {{"event_type", event_type},
                              {"trace_id", trace_id},
                              {"task_id", task_id},
                              {"entity_id", entity_id},
                              {"source_module", source},
                              {"goal", goal_field.empty()
                                           ? std::string("-")
                                           : clipLogText(goal_field, 120)},
                              {"payload", payload_snip}});
                    res.set_content(store.publish(std::move(envelope)).dump(),
                                    "application/json");
                });

    server.Get("/v1/events",
               [&store](const httplib::Request& req, httplib::Response& res) {
                   const std::string task_id = req.get_param_value("task_id");
                   const std::string robot_id = req.get_param_value("robot_id");
                   const std::string trace_id = req.get_param_value("trace_id");
                   const std::uint64_t after =
                       req.has_param("after_sequence")
                           ? static_cast<std::uint64_t>(std::stoull(
                                 req.get_param_value("after_sequence")))
                           : 0;
                   const std::size_t limit = static_cast<std::size_t>(
                       std::stoul(req.has_param("limit")
                                      ? req.get_param_value("limit")
                                      : "200"));
                   const auto rows =
                       store.query(task_id, robot_id, trace_id, after, limit);
                   nlohmann::json arr = nlohmann::json::array();
                   for (const auto& row : rows) {
                       arr.push_back(row);
                   }
                   res.set_content(nlohmann::json{{"events", arr}}.dump(),
                                   "application/json");
               });

    server.Get("/v1/execution-chain",
               [&store](const httplib::Request& req, httplib::Response& res) {
                   const std::string trace_id = req.get_param_value("trace_id");
                   if (trace_id.empty()) {
                       res.status = 422;
                       return;
                   }
                   const std::size_t limit = static_cast<std::size_t>(
                       std::stoul(req.has_param("limit")
                                      ? req.get_param_value("limit")
                                      : "500"));
                   res.set_content(store.executionChain(trace_id, limit).dump(),
                                   "application/json");
               });

    std::cout << "event-bus (M0) :" << port << std::endl;
    return server.listen("0.0.0.0", port) ? 0 : 1;
}