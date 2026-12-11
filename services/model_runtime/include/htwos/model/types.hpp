#ifndef HTWOS_MODEL_TYPES_HPP
#define HTWOS_MODEL_TYPES_HPP

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

namespace htwos::model {

/** 推理调用方（Agent / Task Planner / Skill），统一入口 */
enum class InferenceCaller : std::uint8_t {
    kAgent = 0,
    kTaskPlanner = 1,
    kSkill = 2,
    kProviderBridge = 3,
    kUnknown = 4,
};

/** 原生后端类型（业务层不得依赖厂商 SDK，仅识别契约字段） */
enum class NativeBackendKind : std::uint8_t {
    kStub = 0,
    kRkllmNative = 1,
    kOeLlmNative = 2,
};

enum class ModelLoadState : std::uint8_t {
    kUnloaded = 0,
    kLoading = 1,
    kLoaded = 2,
    kFailed = 3,
};

struct ModelManifest {
    std::string model_id;
    std::string model_version{"1.0.0"};
    std::string model_contract_version{"1.0.0"};
    std::string model_type;
    std::string model_format;
    std::string model_hash;
    NativeBackendKind backend{NativeBackendKind::kStub};
    std::string target_soc;       // rk3588 | rdk_s100
    std::string quantization;     // w8a8 | official
    nlohmann::json io_contract = nlohmann::json::object();
    nlohmann::json extensions = nlohmann::json::object();

    static ModelManifest fromJson(const nlohmann::json& body);
    nlohmann::json toJson() const;
};

struct LoadedModelInstance {
    std::string model_id;
    ModelManifest manifest_snapshot;
    std::string provider_name;
    std::int64_t loaded_at_utc_ms{0};
    bool registry_sync_ok{true};
};

struct UnifiedInferRequest {
    std::string model_id;
    InferenceCaller caller{InferenceCaller::kUnknown};
    int priority{100};
    nlohmann::json input = nlohmann::json::object();
    std::string trace_id;
    std::string task_id;
};

std::string toString(InferenceCaller caller);
std::string toString(NativeBackendKind backend);
NativeBackendKind backendFromString(std::string_view text);
InferenceCaller callerFromString(std::string_view text);

}  // namespace htwos::model

#endif