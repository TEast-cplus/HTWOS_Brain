#include "htwos/model/model_manager.hpp"

#include <stdexcept>

#include "htwos/common/trace_log.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::traceLog;

namespace htwos::model {

ModelManager::ModelManager(ModelRegistry& registry, InferenceRuntime& runtime)
    : m_registry(registry), m_runtime(runtime)
{
}

void ModelManager::registerManifest(const nlohmann::json& body)
{
    if (!m_registry_reachable) {
        throw std::runtime_error("registry unreachable");
    }
    m_registry.registerModel(body);
    traceLog(LogLevel::Info, "P05-Registry", ChainPhase::Entry, "注册模型元数据",
             {{"model_id", body.value("model_id", std::string{})}});
}

bool ModelManager::load(const std::string& model_id, std::string& error)
{
    std::optional<ModelManifest> manifest;
    if (m_registry_reachable) {
        manifest = m_registry.get(model_id);
        if (!manifest) {
            error = "unknown model_id in registry";
            return false;
        }
        m_registry.setLoadState(model_id, ModelLoadState::kLoading);
    } else if (m_runtime.isLoaded(model_id)) {
        return true;
    } else {
        error = "registry unreachable and instance not loaded";
        return false;
    }
    m_runtime.setManagementReachable(m_registry_reachable);
    if (!m_runtime.loadInstance(*manifest, error)) {
        if (m_registry_reachable) {
            m_registry.setLoadState(model_id, ModelLoadState::kFailed);
        }
        return false;
    }
    if (m_registry_reachable) {
        m_registry.setLoadState(model_id, ModelLoadState::kLoaded);
    }
    return true;
}

bool ModelManager::unload(const std::string& model_id)
{
    const bool ok = m_runtime.unloadInstance(model_id);
    if (m_registry_reachable) {
        m_registry.setLoadState(model_id, ModelLoadState::kUnloaded);
    }
    return ok;
}

void ModelManager::setRegistryReachable(bool ok)
{
    m_registry_reachable = ok;
    m_runtime.setManagementReachable(ok);
}

nlohmann::json ModelManager::inferUnified(const UnifiedInferRequest& request)
{
    if (request.model_id.empty()) {
        return {{"success", false},
                {"error", {{"code", "E-MDL-2000"}, {"message", "model_id required"}}}};
    }
    if (!m_runtime.isLoaded(request.model_id)) {
        std::string error;
        if (!load(request.model_id, error)) {
            return {{"success", false},
                    {"model_id", request.model_id},
                    {"error",
                     {{"code", "E-MDL-1002"},
                      {"message", error.empty() ? "not loaded on runtime" : error}}}};
        }
    }
    return m_runtime.infer(request);
}

}  // namespace htwos::model