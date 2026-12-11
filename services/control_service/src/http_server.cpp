#include "htwos/control/http_server.hpp"

#include "htwos/common/trace_log.hpp"
#include "htwos/control/action_arbitration.hpp"
#include "htwos/control/action_pipeline.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::traceLog;
#include "htwos/control/safety_guard.hpp"

namespace htwos::control {

namespace {

SafetyState g_safety_state = SafetyState::Normal;

}  // namespace

void registerRoutes(httplib::Server& server)
{
    server.Get("/v1/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(
            nlohmann::json{{"status", "ok"},
                           {"service", "robot-control"},
                           {"contract", "safety@1.0.0"},
                           {"process_id", "P08"}}
                .dump(),
            "application/json");
    });

    server.Get("/v1/safety/state", [](const httplib::Request&,
                                      httplib::Response& res) {
        std::string state_text = "normal";
        if (SafetyState::EmergencyStop == g_safety_state) {
            state_text = "emergency_stop";
        } else if (SafetyState::Limited == g_safety_state) {
            state_text = "limited";
        }
        res.set_content(
            nlohmann::json{{"safety_state", state_text}}.dump(),
            "application/json");
    });

    server.Post("/v1/safety/emergency_stop",
                [](const httplib::Request&, httplib::Response& res) {
                    g_safety_state = SafetyState::EmergencyStop;
                    res.set_content(
                        nlohmann::json{{"success", true},
                                       {"safety_state", "emergency_stop"}}
                            .dump(),
                        "application/json");
                });

    server.Post("/v1/safety/limited",
                [](const httplib::Request&, httplib::Response& res) {
                    g_safety_state = SafetyState::Limited;
                    res.set_content(
                        nlohmann::json{{"success", true},
                                       {"safety_state", "limited"}}
                            .dump(),
                        "application/json");
                });

    server.Post("/v1/safety/recover",
                [](const httplib::Request& req, httplib::Response& res) {
                    std::string target = "normal";
                    if (!req.body.empty()) {
                        nlohmann::json body =
                            nlohmann::json::parse(req.body, nullptr, false);
                        if (!body.is_discarded() && body.contains("safety_state")) {
                            target = body["safety_state"].get<std::string>();
                        }
                    }
                    g_safety_state = safetyStateFromString(target);
                    std::string label = "normal";
                    if (SafetyState::EmergencyStop == g_safety_state) {
                        label = "emergency_stop";
                    } else if (SafetyState::Limited == g_safety_state) {
                        label = "limited";
                    }
                    res.set_content(
                        nlohmann::json{{"success", true}, {"safety_state", label}}
                            .dump(),
                        "application/json");
                });

    server.Post("/v1/actions/chunks/adapt",
                [](const httplib::Request& req, httplib::Response& res) {
                    nlohmann::json body =
                        nlohmann::json::parse(req.body, nullptr, false);
                    if (body.is_discarded()) {
                        res.status = 400;
                        return;
                    }
                    const auto now = steadyMonotonicNs();
                    res.set_content(adaptActionProposal(body, now).dump(),
                                    "application/json");
                    traceLog(LogLevel::Info, "P08控制", ChainPhase::Safety,
                             "已适配动作提案为规范动作块", {});
                });

    server.Post("/v1/actions/chunks/validate",
                [](const httplib::Request& req, httplib::Response& res) {
                    nlohmann::json body =
                        nlohmann::json::parse(req.body, nullptr, false);
                    if (body.is_discarded()) {
                        res.status = 400;
                        return;
                    }
                    ValidateOptions options;
                    nlohmann::json chunk = body;
                    if (body.contains("chunk")) {
                        chunk = body["chunk"];
                    }
                    if (body.contains("validation_context") &&
                        body["validation_context"].contains("now_monotonic_ns")) {
                        options.now_monotonic_ns =
                            body["validation_context"]["now_monotonic_ns"]
                                .get<std::int64_t>();
                        options.use_now_monotonic_ns = true;
                    }
                    const auto verdict =
                        validateActionChunk(chunk, g_safety_state, options);
                    res.set_content(verdict.dump(), "application/json");
                    traceLog(verdict.value("allowed", false) ? LogLevel::Info
                                                             : LogLevel::Warn,
                             "P08控制", ChainPhase::Safety,
                             verdict.value("allowed", false)
                                 ? "动作块校验通过"
                                 : "动作块校验拒绝",
                             {{"allowed",
                               verdict.value("allowed", false) ? "true"
                                                               : "false"}});
                });

    server.Post("/v1/actions/arbitrate",
                [](const httplib::Request& req, httplib::Response& res) {
                    nlohmann::json body =
                        nlohmann::json::parse(req.body, nullptr, false);
                    if (body.is_discarded() || !body.contains("candidates") ||
                        !body["candidates"].is_array()) {
                        res.status = 400;
                        res.set_content(
                            nlohmann::json{{"error", "candidates array required"}}
                                .dump(),
                            "application/json");
                        return;
                    }
                    std::vector<ActionCandidate> candidates;
                    for (const auto& item : body["candidates"]) {
                        ActionCandidate c;
                        c.session_id = item.value("session_id", "");
                        c.source = item.value("source", "");
                        c.priority = item.value("priority", 0);
                        c.source_sequence =
                            item.value("source_sequence", std::uint64_t{0});
                        c.stop_request = item.value("stop_request", false);
                        if (item.contains("chunk")) {
                            c.chunk = item["chunk"];
                        }
                        candidates.push_back(std::move(c));
                    }
                    const auto winner = arbitrateWinningCandidate(candidates);
                    if (!winner) {
                        res.status = 422;
                        res.set_content(
                            nlohmann::json{{"winner", nullptr}}.dump(),
                            "application/json");
                        return;
                    }
                    res.set_content(
                        nlohmann::json{{"winner", candidateToJson(*winner)}}.dump(),
                        "application/json");
                    traceLog(LogLevel::Info, "P08控制", ChainPhase::Safety,
                             "动作仲裁已选出胜者",
                             {{"session_id", winner->session_id}});
                });
}

}  // namespace htwos::control