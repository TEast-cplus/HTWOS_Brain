#pragma once

#include <string>

#include <nlohmann/json.hpp>

#include "htwos/model/inference_runtime.hpp"
#include "htwos/model/registry.hpp"

namespace htwos::model {

/** Model Manager（管理面）：注册元数据、触发加载/卸载，委托执行面 */
class ModelManager {
 public:
    ModelManager(ModelRegistry& registry, InferenceRuntime& runtime);

    void registerManifest(const nlohmann::json& body);

    bool load(const std::string& model_id, std::string& error);

    bool unload(const std::string& model_id);

    /** 管理面失联时仅禁止新 load；已加载实例由 Runtime 继续服务 */
    void setRegistryReachable(bool ok);

    nlohmann::json inferUnified(const UnifiedInferRequest& request);

 private:
    ModelRegistry& m_registry;
    InferenceRuntime& m_runtime;
    bool m_registry_reachable{true};
};

}  // namespace htwos::model