/**
 * @file json_codec.cpp
 * @brief JSON 编解码实现
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include "htwos/capability/json_codec.hpp"

#include "htwos/capability/util.hpp"

namespace htwos::capability::json_codec {

namespace {

nlohmann::json parseSchema(const std::string& raw)
{
    if (raw.empty()) {
        return nlohmann::json::object();
    }
    return nlohmann::json::parse(raw);
}

} // namespace

nlohmann::json toJson(const CapabilityManifest& manifest)
{
    nlohmann::json body;
    body["capability_id"] = manifest.capability_id;
    body["name"] = manifest.name;
    body["contract_version"] = manifest.contract_version;
    body["version"] = manifest.version;
    body["description"] = manifest.description;
    body["category"] = manifest.category;
    body["call_mode"] = toString(manifest.call_mode);
    body["qos_class"] = toString(manifest.qos_class);
    body["idempotent"] = manifest.idempotent;
    body["input_schema"] = parseSchema(manifest.input_schema_json);
    body["output_schema"] = parseSchema(manifest.output_schema_json);
    body["permissions"] = manifest.permissions;
    body["provider_id"] = manifest.provider_id;
    body["status"] = toString(manifest.status);
    body["health_ok"] = manifest.health_ok;
    body["routable"] = manifest.routable;
    body["updated_at"] = manifest.updated_at_iso;
    return body;
}

nlohmann::json toJson(const CapabilitySummary& summary)
{
    return {
        {"capability_id", summary.capability_id},
        {"name", summary.name},
        {"contract_version", summary.contract_version},
        {"version", summary.version},
        {"category", summary.category},
        {"call_mode", toString(summary.call_mode)},
        {"qos_class", toString(summary.qos_class)},
        {"status", toString(summary.status)},
        {"routable", summary.routable},
        {"provider_id", summary.provider_id},
        {"health_ok", summary.health_ok},
    };
}

nlohmann::json toJson(const InvocationRecord& record,
                      bool include_caller_fields)
{
    nlohmann::json body;
    body["invocation_id"] = record.invocation_id;
    body["capability_id"] = record.capability_id;
    body["provider_id"] = record.provider_id;
    body["status"] = toString(record.status);
    body["capability_level"] = toString(record.capability_level);
    if (record.output_json) {
        body["output"] = nlohmann::json::parse(*record.output_json);
    } else {
        body["output"] = nullptr;
    }
    body["created_at"] = record.created_at_iso;
    if (record.trace_id) {
        body["trace_id"] = *record.trace_id;
    }
    if (record.task_id) {
        body["task_id"] = *record.task_id;
    }
    if (include_caller_fields) {
        body["caller_id"] = record.caller_id;
        body["input"] = nlohmann::json::parse(record.input_json);
    }
    return body;
}

nlohmann::json toJson(const RouteResult& route)
{
    return {
        {"routable", route.routable},
        {"provider_id",
         route.provider_id ? nlohmann::json(*route.provider_id) : nullptr},
        {"steps_passed", route.steps_passed},
        {"block_code",
         route.block_code ? nlohmann::json(*route.block_code) : nullptr},
        {"block_detail",
         route.block_detail ? nlohmann::json(*route.block_detail) : nullptr},
    };
}

nlohmann::json serviceHealth(int capability_count, int active_invocations)
{
    return {
        {"status", "ok"},
        {"service", kServiceName},
        {"version", kServiceVersion},
        {"contract", std::string("capability@") + kContractVersion},
        {"capability_count", capability_count},
        {"active_invocation_count", active_invocations},
    };
}

std::optional<CapabilityManifest>
manifestFromRegisterBody(const nlohmann::json& body)
{
    if (!body.contains("manifest") || !body["manifest"].is_object()) {
        return std::nullopt;
    }
    const auto& manifest_json = body["manifest"];
    CapabilityManifest manifest;
    manifest.capability_id = manifest_json.value("capability_id", "");
    manifest.name = manifest_json.value("name", "");
    manifest.contract_version =
        manifest_json.value("contract_version", kContractVersion);
    manifest.contract_version_major =
        parseContractMajor(manifest.contract_version);
    manifest.provider_id = manifest_json.value("provider_id", "");
    manifest.input_schema_json = manifest_json.contains("input_schema")
                                     ? manifest_json["input_schema"].dump()
                                     : "{}";
    manifest.output_schema_json = manifest_json.contains("output_schema")
                                      ? manifest_json["output_schema"].dump()
                                      : "{}";
    if (manifest_json.contains("permissions")) {
        for (const auto& perm : manifest_json["permissions"]) {
            manifest.permissions.push_back(perm);
        }
    }
    if (manifest.capability_id.empty() || manifest.provider_id.empty()) {
        return std::nullopt;
    }
    return manifest;
}

UpdateHealthRequest updateHealthFromJson(const nlohmann::json& body)
{
    UpdateHealthRequest request;
    request.health_ok = body.value("health_ok", true);
    if (body.contains("status") && body["status"].is_string()) {
        request.status =
            parseCapabilityStatus(body["status"].get<std::string>());
    }
    return request;
}

InvokeRequest invokeRequestFromJson(const nlohmann::json& body)
{
    InvokeRequest request;
    request.caller_id = body.value("caller_id", "skill.executor");
    if (body.contains("skill_instance_id") && body["skill_instance_id"].is_string()) {
        request.skill_instance_id = body["skill_instance_id"].get<std::string>();
    }
    request.input_json = body.contains("input") ? body["input"].dump() : "{}";
    if (body.contains("trace_id") && body["trace_id"].is_string()) {
        request.trace_id = body["trace_id"].get<std::string>();
    }
    if (body.contains("task_id") && body["task_id"].is_string()) {
        request.task_id = body["task_id"].get<std::string>();
    }
    if (body.contains("idempotency_key") &&
        !body["idempotency_key"].is_null()) {
        request.idempotency_key = body["idempotency_key"].get<std::string>();
    }
    if (body.contains("execution_env")) {
        request.execution_env = body["execution_env"].get<std::string>();
    }
    return request;
}

RouteRequest routeRequestFromJson(const nlohmann::json& body)
{
    RouteRequest request;
    request.caller_id = body.value("caller_id", "skill.executor");
    request.skill_instance_id =
        body.value("skill_instance_id", "sk-route-mvp");
    request.execution_env = body.value("execution_env", "physical");
    request.required_contract_major =
        body.value("required_contract_major", kContractMajor);
    if (body.contains("caller_permissions")) {
        for (const auto& perm : body["caller_permissions"]) {
            request.caller_permissions.push_back(perm);
        }
    }
    return request;
}

} // namespace htwos::capability::json_codec