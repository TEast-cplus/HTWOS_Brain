/**
 * @file http_server.cpp
 * @brief Capability REST（§8 Capability API）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include "htwos/capability/http_server.hpp"

#include <nlohmann/json.hpp>

#include "htwos/capability/errors.hpp"
#include "htwos/capability/json_codec.hpp"

namespace htwos::capability {

namespace {

bool queryTrue(const httplib::Request& request, const char* key)
{
    if (!request.has_param(key)) {
        return false;
    }
    const auto value = request.get_param_value(key);
    return ("true" == value) || ("1" == value);
}

std::optional<std::string> queryOpt(const httplib::Request& request,
                                    const char* key)
{
    if (!request.has_param(key)) {
        return std::nullopt;
    }
    const auto value = request.get_param_value(key);
    if (value.empty()) {
        return std::nullopt;
    }
    return value;
}

void writeJson(httplib::Response& response, int status,
               const nlohmann::json& body)
{
    response.status = status;
    response.set_content(body.dump(), "application/json; charset=utf-8");
}

int httpStatusForCode(const std::string& code)
{
    return lookupCapabilityError(code).http_status;
}

bool splitCapabilitySubpath(const std::string& path,
                            std::string& capability_id, std::string& action)
{
    const std::string prefix = "/v1/capabilities/";
    if (0 != path.rfind(prefix, 0)) {
        return false;
    }
    const std::string rest = path.substr(prefix.size());
    const auto slash = rest.find('/');
    if (std::string::npos == slash) {
        capability_id = rest;
        action.clear();
        return true;
    }
    capability_id = rest.substr(0, slash);
    action = rest.substr(slash + 1);
    return true;
}

} // namespace

void registerRoutes(httplib::Server& server, CapabilityStore& store)
{
    auto health = [&](const httplib::Request&, httplib::Response& response) {
        writeJson(response, 200,
                  json_codec::serviceHealth(store.capabilityCount(),
                                            store.activeInvocationCount()));
    };
    server.Get("/v1/health", health);
    server.Get("/v1/runtime/health", health);

    server.Get("/v1/capabilities", [&](const httplib::Request& request,
                                       httplib::Response& response) {
        std::optional<CapabilityStatus> status;
        if (const auto status_text = queryOpt(request, "status")) {
            status = parseCapabilityStatus(*status_text);
        }
        std::optional<CallMode> call_mode;
        if (const auto mode_text = queryOpt(request, "call_mode")) {
            call_mode = parseCallMode(*mode_text);
        }
        std::optional<QosClass> qos_class;
        if (const auto qos_text = queryOpt(request, "qos_class")) {
            qos_class = parseQosClass(*qos_text);
        }
        const auto items = store.listCapabilities(
            queryOpt(request, "domain"), queryOpt(request, "provider_id"),
            status, call_mode, qos_class, queryTrue(request, "only_healthy"),
            queryTrue(request, "only_routable"));
        nlohmann::json array = nlohmann::json::array();
        for (const auto& item : items) {
            array.push_back(json_codec::toJson(item));
        }
        writeJson(response, 200, {{"items", array}, {"total", items.size()}});
    });

    server.Post("/v1/capabilities", [&](const httplib::Request& request,
                                        httplib::Response& response) {
        const auto body = nlohmann::json::parse(request.body);
        const auto manifest = json_codec::manifestFromRegisterBody(body);
        if (!manifest) {
            writeJson(
                response, 400,
                errorBodyFromCode("E-CAP-1002", "invalid register body"));
            return;
        }
        writeJson(response, 201,
                  json_codec::toJson(store.registerCapability(*manifest)));
    });

    server.Get(
        R"(/v1/capabilities/[^/]+)",
        [&](const httplib::Request& request, httplib::Response& response) {
            std::string capability_id;
            std::string action;
            if (!splitCapabilitySubpath(request.path, capability_id,
                                        action) ||
                !action.empty()) {
                response.status = 404;
                return;
            }
            const auto manifest = store.getCapability(capability_id);
            if (!manifest) {
                writeJson(
                    response, 404,
                    errorBodyFromCode("E-CAP-0404", "capability not found"));
                return;
            }
            writeJson(response, 200, json_codec::toJson(*manifest));
        });

    server.Post(
        R"(/v1/capabilities/[^/]+/route)",
        [&](const httplib::Request& request, httplib::Response& response) {
            std::string capability_id;
            std::string action;
            if (!splitCapabilitySubpath(request.path, capability_id,
                                        action) ||
                "route" != action) {
                response.status = 404;
                return;
            }
            auto route_request = json_codec::routeRequestFromJson(
                nlohmann::json::parse(request.body));
            if (route_request.caller_permissions.empty()) {
                route_request.caller_permissions =
                    CapabilityStore::permissionsForCaller(
                        route_request.caller_id);
            }
            const RouteResult result =
                store.route(capability_id, route_request);
            const int status =
                result.routable
                    ? 200
                    : httpStatusForCode(
                          result.block_code.value_or("E-CAP-1003"));
            writeJson(response, status, json_codec::toJson(result));
        });

    server.Post(
        R"(/v1/capabilities/[^/]+/invoke)",
        [&](const httplib::Request& request, httplib::Response& response) {
            std::string capability_id;
            std::string action;
            if (!splitCapabilitySubpath(request.path, capability_id,
                                        action) ||
                "invoke" != action) {
                response.status = 404;
                return;
            }
            const auto invoke_request = json_codec::invokeRequestFromJson(
                nlohmann::json::parse(request.body));
            auto [record, error] =
                store.invoke(capability_id, invoke_request);
            if (error) {
                const std::string code = error->cap_error_code.empty()
                                             ? storeErrorToCode(error->code)
                                             : error->cap_error_code;
                writeJson(response, httpStatusForCode(code),
                          errorBodyFromInfo(
                              *error, {{"capability_id", capability_id}}));
                return;
            }
            writeJson(response, 200, json_codec::toJson(*record, false));
        });

    server.Post(
        R"(/v1/capabilities/[^/]+/health)",
        [&](const httplib::Request& request, httplib::Response& response) {
            std::string capability_id;
            std::string action;
            if (!splitCapabilitySubpath(request.path, capability_id,
                                        action) ||
                "health" != action) {
                response.status = 404;
                return;
            }
            try {
                const auto updated = store.updateHealth(
                    capability_id, json_codec::updateHealthFromJson(
                                       nlohmann::json::parse(request.body)));
                writeJson(response, 200, json_codec::toJson(updated));
            } catch (const std::runtime_error&) {
                writeJson(
                    response, 404,
                    errorBodyFromCode("E-CAP-0404", "capability not found"));
            }
        });

    server.Get("/v1/invocations",
               [&](const httplib::Request& request, httplib::Response& response) {
                   if (request.path != "/v1/invocations") {
                       response.status = 404;
                       return;
                   }
                   std::optional<std::string> trace_id;
                   std::optional<std::string> caller_id;
                   if (request.has_param("trace_id")) {
                       trace_id = request.get_param_value("trace_id");
                   }
                   if (request.has_param("caller_id")) {
                       caller_id = request.get_param_value("caller_id");
                   }
                   const std::size_t limit = static_cast<std::size_t>(
                       std::stoul(request.has_param("limit")
                                      ? request.get_param_value("limit")
                                      : "100"));
                   const auto rows =
                       store.listInvocations(trace_id, caller_id, limit);
                   nlohmann::json items = nlohmann::json::array();
                   for (const auto& row : rows) {
                       items.push_back(json_codec::toJson(row, false));
                   }
                   writeJson(response, 200,
                             {{"items", items}, {"total", items.size()}});
               });

    server.Get(
        R"(/v1/invocations/[^/]+)",
        [&](const httplib::Request& request, httplib::Response& response) {
            const std::string prefix = "/v1/invocations/";
            if (0 != request.path.rfind(prefix, 0) ||
                request.path == "/v1/invocations") {
                response.status = 404;
                return;
            }
            const std::string invocation_id =
                request.path.substr(prefix.size());
            const auto record = store.getInvocation(invocation_id);
            if (!record) {
                writeJson(
                    response, 404,
                    errorBodyFromCode("E-CAP-0404", "invocation not found"));
                return;
            }
            writeJson(response, 200, json_codec::toJson(*record, true));
        });

    server.Post(
        R"(/v1/invocations/[^/]+/cancel)",
        [&](const httplib::Request& request, httplib::Response& response) {
            const std::string prefix = "/v1/invocations/";
            const std::string suffix = "/cancel";
            if (0 != request.path.rfind(prefix, 0) ||
                request.path.size() <= prefix.size() + suffix.size() ||
                request.path.substr(request.path.size() - suffix.size()) !=
                    suffix) {
                response.status = 404;
                return;
            }
            const std::string invocation_id = request.path.substr(
                prefix.size(),
                request.path.size() - prefix.size() - suffix.size());
            auto [record, error] = store.cancelInvocation(invocation_id);
            if (error) {
                writeJson(response, 404, errorBodyFromInfo(*error));
                return;
            }
            writeJson(response, 200, json_codec::toJson(*record, true));
        });
}

} // namespace htwos::capability