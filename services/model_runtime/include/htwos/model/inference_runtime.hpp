#pragma once

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "htwos/model/ai_router.hpp"
#include "htwos/model/inference_scheduler.hpp"
#include "htwos/model/native_provider.hpp"
#include "htwos/model/types.hpp"

namespace htwos::model {

/**
 * Model Runtime 执行面：已加载实例与推理在此完成。
 * Registry / 云端不可用时不影响已加载实例的 infer。
 */
class InferenceRuntime {
 public:
    InferenceRuntime(AIRouter& router, InferenceScheduler& scheduler);

    bool loadInstance(const ModelManifest& manifest, std::string& error);

    bool unloadInstance(const std::string& model_id);

    bool isLoaded(const std::string& model_id) const;

    std::vector<LoadedModelInstance> listInstances() const;

    nlohmann::json infer(const UnifiedInferRequest& request);

    void setManagementReachable(bool ok) { m_management_reachable = ok; }

    bool managementReachable() const { return m_management_reachable; }

 private:
    nlohmann::json inferLoaded(const LoadedModelInstance& inst,
                               const UnifiedInferRequest& request);

    AIRouter& m_router;
    InferenceScheduler& m_scheduler;
    mutable std::mutex m_mutex;
    std::unordered_map<std::string, LoadedModelInstance> m_instances;
    std::unordered_map<std::string, std::unique_ptr<INativeModelProvider>> m_providers;
    bool m_management_reachable{true};
};

}  // namespace htwos::model