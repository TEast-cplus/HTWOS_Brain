#include "htwos/model/types.hpp"

namespace htwos::model {

ModelManifest ModelManifest::fromJson(const nlohmann::json& body)
{
    ModelManifest manifest;
    manifest.model_id = body.value("model_id", "");
    manifest.model_version = body.value("model_version", "1.0.0");
    manifest.model_contract_version =
        body.value("model_contract_version", "1.0.0");
    manifest.model_type = body.value("model_type", "");
    manifest.model_format = body.value("model_format", "");
    manifest.model_hash = body.value("model_hash", "");
    if (body.contains("backend") && body["backend"].is_string()) {
        manifest.backend = backendFromString(body["backend"].get<std::string>());
    }
    manifest.target_soc = body.value("target_soc", "");
    manifest.quantization = body.value("quantization", "");
    if (body.contains("io_contract")) {
        manifest.io_contract = body["io_contract"];
    }
    if (body.contains("extensions")) {
        manifest.extensions = body["extensions"];
    }
    return manifest;
}

nlohmann::json ModelManifest::toJson() const
{
    return {{"model_id", model_id},
            {"model_version", model_version},
            {"model_contract_version", model_contract_version},
            {"model_type", model_type},
            {"model_format", model_format},
            {"model_hash", model_hash},
            {"backend", toString(backend)},
            {"target_soc", target_soc},
            {"quantization", quantization},
            {"io_contract", io_contract},
            {"extensions", extensions}};
}

std::string toString(InferenceCaller caller)
{
    switch (caller) {
    case InferenceCaller::kAgent:
        return "agent";
    case InferenceCaller::kTaskPlanner:
        return "task_planner";
    case InferenceCaller::kSkill:
        return "skill";
    case InferenceCaller::kProviderBridge:
        return "provider_bridge";
    default:
        return "unknown";
    }
}

std::string toString(NativeBackendKind backend)
{
    switch (backend) {
    case NativeBackendKind::kRkllmNative:
        return "rkllm_native";
    case NativeBackendKind::kOeLlmNative:
        return "oe_llm_native";
    default:
        return "stub";
    }
}

NativeBackendKind backendFromString(std::string_view text)
{
    if (text == "rkllm_native") {
        return NativeBackendKind::kRkllmNative;
    }
    if (text == "oe_llm_native") {
        return NativeBackendKind::kOeLlmNative;
    }
    return NativeBackendKind::kStub;
}

InferenceCaller callerFromString(std::string_view text)
{
    if (text == "agent") {
        return InferenceCaller::kAgent;
    }
    if (text == "task_planner" || text == "planner") {
        return InferenceCaller::kTaskPlanner;
    }
    if (text == "skill") {
        return InferenceCaller::kSkill;
    }
    if (text == "provider_bridge" || text == "provider") {
        return InferenceCaller::kProviderBridge;
    }
    return InferenceCaller::kUnknown;
}

}  // namespace htwos::model