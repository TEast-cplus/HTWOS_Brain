#include "htwos/model/http_server.hpp"

#include "htwos/model/types.hpp"

namespace htwos::model {

namespace {

UnifiedInferRequest parseInferBody(const nlohmann::json& body,
                                   const std::string& model_id_override)
{
    UnifiedInferRequest request;
    request.model_id =
        model_id_override.empty()
            ? body.value("model_id", std::string{})
            : model_id_override;
    request.caller =
        callerFromString(body.value("caller", std::string("unknown")));
    request.priority = body.value("priority", 100);
    if (body.contains("input") && body["input"].is_object()) {
        request.input = body["input"];
    } else {
        request.input = body;
    }
    request.trace_id = body.value("trace_id", std::string{});
    request.task_id = body.value("task_id", std::string{});
    if (request.input.contains("prompt") && request.input["prompt"].is_string()) {
        // keep
    } else if (body.contains("prompt")) {
        request.input["prompt"] = body["prompt"];
    }
    return request;
}

}  // namespace

void registerRoutes(httplib::Server& server, ModelManager& manager,
                    InferenceRuntime& runtime, ModelRegistry& registry)
{
    server.Get("/v1/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(
            nlohmann::json{{"status", "ok"},
                           {"service", "model-runtime"},
                           {"contract", "model@1.0.0"},
                           {"process_id", "P05"},
                           {"planes", {"registry", "runtime"}}}
                .dump(),
            "application/json");
    });

    server.Get("/v1/runtime/health",
               [&runtime](const httplib::Request&, httplib::Response& res) {
                   res.set_content(
                       nlohmann::json{{"status", "ok"},
                                      {"loaded_instances",
                                       runtime.listInstances().size()},
                                      {"management_reachable",
                                       runtime.managementReachable()}}
                           .dump(),
                       "application/json");
               });

    server.Get("/v1/runtime/instances",
               [&runtime](const httplib::Request&, httplib::Response& res) {
                   nlohmann::json arr = nlohmann::json::array();
                   for (const auto& row : runtime.listInstances()) {
                       arr.push_back(
                           {{"model_id", row.model_id},
                            {"provider", row.provider_name},
                            {"backend", toString(row.manifest_snapshot.backend)},
                            {"target_soc", row.manifest_snapshot.target_soc},
                            {"loaded_at_utc_ms", row.loaded_at_utc_ms},
                            {"registry_sync_ok", row.registry_sync_ok}});
                   }
                   res.set_content(nlohmann::json{{"instances", arr}}.dump(),
                                   "application/json");
               });

    server.Get("/v1/models", [&registry](const httplib::Request&,
                                           httplib::Response& res) {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& row : registry.list()) {
            arr.push_back(row);
        }
        res.set_content(nlohmann::json{{"models", arr}}.dump(),
                        "application/json");
    });

    server.Post("/v1/models/register",
                [&manager](const httplib::Request& req, httplib::Response& res) {
                    try {
                        const auto body = nlohmann::json::parse(req.body);
                        manager.registerManifest(body);
                        res.status = 201;
                        res.set_content(nlohmann::json{{"success", true}}.dump(),
                                        "application/json");
                    } catch (const std::exception& ex) {
                        res.status = 400;
                        res.set_content(
                            nlohmann::json{{"success", false},
                                           {"error", ex.what()}}
                                .dump(),
                            "application/json");
                    }
                });

    server.Post(R"(/v1/models/([^/]+)/load)",
                [&manager](const httplib::Request& req, httplib::Response& res) {
                    const std::string model_id = req.matches[1].str();
                    std::string error;
                    if (!manager.load(model_id, error)) {
                        res.status = 400;
                        res.set_content(
                            nlohmann::json{{"success", false}, {"error", error}}
                                .dump(),
                            "application/json");
                        return;
                    }
                    res.set_content(nlohmann::json{{"success", true}}.dump(),
                                    "application/json");
                });

    server.Post(R"(/v1/models/([^/]+)/unload)",
                [&manager](const httplib::Request& req, httplib::Response& res) {
                    const std::string model_id = req.matches[1].str();
                    manager.unload(model_id);
                    res.set_content(nlohmann::json{{"success", true}}.dump(),
                                    "application/json");
                });

    /** Agent / Task Planner / Skill 统一推理入口 */
    server.Post("/v1/infer",
                [&manager](const httplib::Request& req, httplib::Response& res) {
                    const auto body = nlohmann::json::parse(req.body);
                    const auto request = parseInferBody(body, "");
                    res.set_content(manager.inferUnified(request).dump(),
                                    "application/json");
                });

    server.Post(R"(/v1/models/([^/]+)/infer)",
                [&manager](const httplib::Request& req, httplib::Response& res) {
                    const std::string model_id = req.matches[1].str();
                    const auto body = nlohmann::json::parse(req.body);
                    auto request = parseInferBody(body, model_id);
                    if (body.contains("task") && !request.input.contains("task")) {
                        request.input["task"] = body["task"];
                    }
                    res.set_content(manager.inferUnified(request).dump(),
                                    "application/json");
                });
}

}  // namespace htwos::model