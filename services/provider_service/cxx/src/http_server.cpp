/**
 * @file http_server.cpp
 * @brief HTTP 管理面端点实现（docs/API.md）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 */
#include "htwos/provider/http_server.hpp"

#include <httplib.h>

#include "htwos/provider/auth.hpp"
#include "htwos/provider/errors.hpp"

namespace htwos::provider {

namespace {

std::set<std::string> scopesFrom(const httplib::Request& request)
{
    auto header_iter = request.headers.find("X-Auth-Scope");
    if (header_iter == request.headers.end()) {
        return {};
    }
    return parseScopes(header_iter->second);
}

void sendError(httplib::Response& response, const ProviderServiceError& error)
{
    response.status = error.httpStatus();
    response.set_content(error.toBody().dump(), "application/json");
}

Health parseHealth(const std::string& health_str)
{
    if ("ready" == health_str) {
        return Health::kReady;
    }
    if ("degraded" == health_str) {
        return Health::kDegraded;
    }
    return Health::kUnavailable;
}

}  // namespace

void registerRoutes(httplib::Server& server, ProviderManager& manager)
{
    server.Get("/v1/health", [](const httplib::Request&, httplib::Response& response) {
        response.set_content(
            nlohmann::json{{"status", "ok"},
                           {"service", "provider_service"},
                           {"contract", "provider@1.0.0"}}
                .dump(),
            "application/json");
    });

    server.Get("/v1/providers", [&](const httplib::Request& request, httplib::Response& response) {
        try {
            requireAnyScope(scopesFrom(request), kScopeProviderRead, 2);
            std::optional<std::string> capability_filter;
            std::optional<ProviderType> type_filter;
            std::optional<Phase> phase_filter;
            if (request.has_param("capability_id")) {
                capability_filter = request.get_param_value("capability_id");
            }
            if (request.has_param("provider_type")) {
                type_filter = parseProviderType(request.get_param_value("provider_type"));
            }
            if (request.has_param("phase")) {
                phase_filter = parsePhase(request.get_param_value("phase"));
            }
            nlohmann::json items = nlohmann::json::array();
            for (const auto& record :
                 manager.listProviders(capability_filter, type_filter, phase_filter)) {
                items.push_back(providerToJson(record));
            }
            response.set_content(
                nlohmann::json{{"items", items}, {"total", items.size()}}.dump(),
                "application/json");
        } catch (const ProviderServiceError& error) {
            sendError(response, error);
        }
    });

    server.Post("/v1/providers",
                [&](const httplib::Request& request, httplib::Response& response) {
                    try {
                        requireScope(scopesFrom(request), kScopeProviderRegister);
                        const auto body =
                            nlohmann::json::parse(request.body.empty() ? "{}" : request.body);
                        const auto saved = manager.registerProvider(body);
                        response.status = 201;
                        response.set_content(providerToJson(saved).dump(), "application/json");
                    } catch (const nlohmann::json::exception&) {
                        sendError(response, ProviderServiceError("E-PROV-0500", "JSON 无效"));
                    } catch (const ProviderServiceError& error) {
                        sendError(response, error);
                    } catch (const std::invalid_argument&) {
                        sendError(response, ProviderServiceError("E-PROV-1806"));
                    }
                });

    server.Get(R"(/v1/providers/([^/]+))",
               [&](const httplib::Request& request, httplib::Response& response) {
                   try {
                       requireAnyScope(scopesFrom(request), kScopeProviderRead, 2);
                       const auto provider_id = request.matches[1].str();
                       response.set_content(providerToJson(manager.getProvider(provider_id)).dump(),
                                            "application/json");
                   } catch (const ProviderServiceError& error) {
                       sendError(response, error);
                   }
               });

    server.Post(R"(/v1/providers/([^/]+)/activate)",
                [&](const httplib::Request& request, httplib::Response& response) {
                    try {
                        requireScope(scopesFrom(request), kScopeProviderControl);
                        const auto provider_id = request.matches[1].str();
                        response.set_content(providerToJson(manager.activate(provider_id)).dump(),
                                             "application/json");
                    } catch (const ProviderServiceError& error) {
                        sendError(response, error);
                    }
                });

    server.Post(R"(/v1/providers/([^/]+)/drain)",
                [&](const httplib::Request& request, httplib::Response& response) {
                    try {
                        requireScope(scopesFrom(request), kScopeProviderControl);
                        const auto provider_id = request.matches[1].str();
                        response.set_content(providerToJson(manager.drain(provider_id)).dump(),
                                             "application/json");
                    } catch (const ProviderServiceError& error) {
                        sendError(response, error);
                    }
                });

    server.Post(R"(/v1/providers/([^/]+)/shutdown)",
                [&](const httplib::Request& request, httplib::Response& response) {
                    try {
                        requireScope(scopesFrom(request), kScopeProviderControl);
                        const auto provider_id = request.matches[1].str();
                        response.set_content(providerToJson(manager.shutdown(provider_id)).dump(),
                                             "application/json");
                    } catch (const ProviderServiceError& error) {
                        sendError(response, error);
                    }
                });

    server.Put(R"(/v1/providers/([^/]+)/health)",
               [&](const httplib::Request& request, httplib::Response& response) {
                   try {
                       requireScope(scopesFrom(request), kScopeProviderControl);
                       const auto body =
                           nlohmann::json::parse(request.body.empty() ? "{}" : request.body);
                       const auto health = parseHealth(body.value("health", "ready"));
                       std::optional<std::string> detail;
                       if (body.contains("detail")) {
                           detail = body["detail"].get<std::string>();
                       }
                       const auto provider_id = request.matches[1].str();
                       response.set_content(
                           providerToJson(manager.reportHealth(provider_id, health, detail)).dump(),
                           "application/json");
                   } catch (const ProviderServiceError& error) {
                       sendError(response, error);
                   }
               });

    server.Post("/v1/leases", [&](const httplib::Request& request, httplib::Response& response) {
        try {
            requireScope(scopesFrom(request), kScopeLeaseAcquire);
            const auto body = nlohmann::json::parse(request.body.empty() ? "{}" : request.body);
            LeaseRequest lease_req;
            lease_req.capability_id = body.at("capability_id");
            lease_req.provider_id = body.at("provider_id");
            lease_req.skill_instance_id = body.at("skill_instance_id");
            lease_req.ttl_ms = body.value("ttl_ms", kDefaultLeaseTtlMs);
            lease_req.exclusive = body.value("exclusive", true);
            lease_req.priority = body.value("priority", 100);
            if (body.contains("mutex_group") && !body["mutex_group"].is_null()) {
                lease_req.mutex_group = body["mutex_group"].get<std::string>();
            }
            const auto grant = manager.acquireLease(lease_req);
            response.status = 201;
            response.set_content(leaseToJson(grant).dump(), "application/json");
        } catch (const ProviderServiceError& error) {
            sendError(response, error);
        }
    });

    server.Post(R"(/v1/leases/([^/]+)/renew)",
                [&](const httplib::Request& request, httplib::Response& response) {
                    try {
                        requireScope(scopesFrom(request), kScopeLeaseAcquire);
                        const auto body =
                            nlohmann::json::parse(request.body.empty() ? "{}" : request.body);
                        const auto grant = manager.renewLease(request.matches[1].str(),
                                                              body.value("ttl_ms", kDefaultLeaseTtlMs));
                        response.set_content(leaseToJson(grant).dump(), "application/json");
                    } catch (const ProviderServiceError& error) {
                        sendError(response, error);
                    }
                });

    server.Delete(R"(/v1/leases/([^/]+))",
                  [&](const httplib::Request& request, httplib::Response& response) {
                      try {
                          requireScope(scopesFrom(request), kScopeLeaseAcquire);
                          manager.releaseLease(request.matches[1].str());
                          response.status = 204;
                      } catch (const ProviderServiceError& error) {
                          sendError(response, error);
                      }
                  });

    server.Post(R"(/v1/providers/([^/]+)/invoke/sync)",
                [&](const httplib::Request& request, httplib::Response& response) {
                    try {
                        requireScope(scopesFrom(request), kScopeLeaseAcquire);
                        const auto body =
                            nlohmann::json::parse(request.body.empty() ? "{}" : request.body);
                        SyncInvokeRequest invoke_req;
                        invoke_req.lease_id = body.at("lease_id");
                        invoke_req.input = body.value("input", nlohmann::json::object());
                        response.set_content(manager.invokeSync(invoke_req).dump(),
                                             "application/json");
                    } catch (const ProviderServiceError& error) {
                        sendError(response, error);
                    }
                });

    server.Get("/v1/bodies", [&](const httplib::Request& request, httplib::Response& response) {
        try {
            requireAnyScope(scopesFrom(request), kScopeProviderRead, 2);
            nlohmann::json items = nlohmann::json::array();
            for (const auto& body_json : manager.listBodies()) {
                items.push_back(body_json);
            }
            response.set_content(
                nlohmann::json{{"items", items}, {"total", items.size()}}.dump(),
                "application/json");
        } catch (const ProviderServiceError& error) {
            sendError(response, error);
        }
    });

    server.Get(R"(/v1/bodies/([^/]+))",
               [&](const httplib::Request& request, httplib::Response& response) {
                   try {
                       requireAnyScope(scopesFrom(request), kScopeProviderRead, 2);
                       response.set_content(
                           manager.getBodyManifest(request.matches[1].str()).dump(),
                           "application/json");
                   } catch (const ProviderServiceError& error) {
                       sendError(response, error);
                   }
               });

    server.Put("/v1/bodies", [&](const httplib::Request& request, httplib::Response& response) {
        try {
            requireScope(scopesFrom(request), kScopeProviderRegister);
            const auto body = nlohmann::json::parse(request.body.empty() ? "{}" : request.body);
            response.set_content(manager.upsertBodyManifest(body).dump(), "application/json");
        } catch (const ProviderServiceError& error) {
            sendError(response, error);
        }
    });

    server.Get("/v1/hal/devices",
               [&](const httplib::Request& request, httplib::Response& response) {
                   try {
                       requireScope(scopesFrom(request), kScopeHalRead);
                       std::optional<std::string> body_id;
                       if (request.has_param("body_id")) {
                           body_id = request.get_param_value("body_id");
                       }
                       nlohmann::json items = nlohmann::json::array();
                       for (const auto& device : manager.listHalDevices(body_id)) {
                           items.push_back({{"device_id", device.device_id},
                                            {"device_class", device.device_class},
                                            {"body_id", device.body_id},
                                            {"safety", device.safety}});
                       }
                       response.set_content(
                           nlohmann::json{{"items", items}, {"total", items.size()}}.dump(),
                           "application/json");
                   } catch (const ProviderServiceError& error) {
                       sendError(response, error);
                   }
               });

    server.Get(R"(/v1/hal/devices/([^/]+))",
               [&](const httplib::Request& request, httplib::Response& response) {
                   try {
                       requireScope(scopesFrom(request), kScopeHalRead);
                       const auto device_id = request.matches[1].str();
                       for (const auto& device : manager.listHalDevices(std::nullopt)) {
                           if (device.device_id == device_id) {
                               response.set_content(
                                   nlohmann::json{{"device_id", device.device_id},
                                                  {"device_class", device.device_class},
                                                  {"body_id", device.body_id},
                                                  {"safety", device.safety}}
                                       .dump(),
                                   "application/json");
                               return;
                           }
                       }
                       throw ProviderServiceError("E-HAL-3501");
                   } catch (const ProviderServiceError& error) {
                       sendError(response, error);
                   }
               });

    server.Post(R"(/v1/hal/devices/([^/]+)/channels/([^/]+)/read)",
                [&](const httplib::Request& request, httplib::Response& response) {
                    try {
                        requireScope(scopesFrom(request), kScopeHalAccess);
                        response.set_content(
                            manager.halRead(request.matches[1].str(), request.matches[2].str())
                                .dump(),
                            "application/json");
                    } catch (const ProviderServiceError& error) {
                        sendError(response, error);
                    }
                });

    server.Post(R"(/v1/hal/devices/([^/]+)/channels/([^/]+)/write)",
                [&](const httplib::Request& request, httplib::Response& response) {
                    try {
                        requireScope(scopesFrom(request), kScopeHalAccess);
                        const auto body =
                            nlohmann::json::parse(request.body.empty() ? "{}" : request.body);
                        response.set_content(
                            manager
                                .halWrite(request.matches[1].str(), request.matches[2].str(),
                                          body.value("value", nlohmann::json::object()))
                                .dump(),
                            "application/json");
                    } catch (const ProviderServiceError& error) {
                        sendError(response, error);
                    }
                });
}

void runHttpServer(ProviderManager& manager, const std::string& host, int port)
{
    httplib::Server server;
    registerRoutes(server, manager);
    server.listen(host.c_str(), port);
}

}  // namespace htwos::provider