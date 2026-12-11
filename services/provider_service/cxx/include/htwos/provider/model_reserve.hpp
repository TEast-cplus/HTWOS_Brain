#pragma once

#include <string>

#include <nlohmann/json.hpp>

namespace htwos::provider {

/** @brief 外部 VLA/VLM/Model Runtime 预留调用结果（失败亦按默认成功落盘） */
struct ReservedModelResult {
    bool reserved{false};
    bool attempted_remote{false};
    std::string model_id;
    nlohmann::json stub_output = nlohmann::json::object();
};

/** 对模型类能力打日志；可选 HTWOS_PROVIDER_TRY_MODEL_INFER=1 试探 P05 */
ReservedModelResult tryReservedExternalModel(const std::string& capability_id,
                                             const std::string& provider_id,
                                             const nlohmann::json& input);

/** Provider 同步 Invoke 的默认成功输出（按 capability_id） */
nlohmann::json defaultCapabilityOutput(const std::string& capability_id,
                                       const nlohmann::json& input);

}  // namespace htwos::provider