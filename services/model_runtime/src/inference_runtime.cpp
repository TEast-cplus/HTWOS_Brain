#include "htwos/model/inference_runtime.hpp"

#include <chrono>

#include "htwos/common/trace_log.hpp"
#include "htwos/model/action_output_guard.hpp"
#include "htwos/model/intent_inferencer.hpp"
#include "htwos/model/model_contract.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::traceLog;

namespace htwos::model {

InferenceRuntime::InferenceRuntime(AIRouter& router,
                                 InferenceScheduler& scheduler)
    : m_router(router), m_scheduler(scheduler)
{
}

bool InferenceRuntime::loadInstance(const ModelManifest& manifest,
                                    std::string& error)
{
    const auto loadable = validateLoadable(manifest);
    if (!loadable.ok) {
        error = loadable.message;
        return false;
    }
    const NativeBackendKind backend = m_router.route(manifest);
    auto provider = createNativeProvider(backend);
    if (!provider->load(manifest, error)) {
        return false;
    }
    LoadedModelInstance inst;
    inst.model_id = manifest.model_id;
    inst.manifest_snapshot = manifest;
    inst.provider_name = provider->providerName();
    inst.loaded_at_utc_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::system_clock::now().time_since_epoch())
                                .count();
    inst.registry_sync_ok = m_management_reachable;
    std::lock_guard lock(m_mutex);
    m_providers[manifest.model_id] = std::move(provider);
    m_instances[manifest.model_id] = std::move(inst);
    traceLog(LogLevel::Info, "P05-Runtime", ChainPhase::Entry, "执行面加载完成",
             {{"model_id", manifest.model_id},
              {"backend", m_router.routeLabel(manifest)},
              {"provider", m_instances[manifest.model_id].provider_name}});
    return true;
}

bool InferenceRuntime::unloadInstance(const std::string& model_id)
{
    std::lock_guard lock(m_mutex);
    const auto prov = m_providers.find(model_id);
    if (prov != m_providers.end()) {
        prov->second->unload(model_id);
        m_providers.erase(prov);
    }
    return m_instances.erase(model_id) > 0;
}

bool InferenceRuntime::isLoaded(const std::string& model_id) const
{
    std::lock_guard lock(m_mutex);
    return m_instances.contains(model_id);
}

std::vector<LoadedModelInstance> InferenceRuntime::listInstances() const
{
    std::lock_guard lock(m_mutex);
    std::vector<LoadedModelInstance> rows;
    for (const auto& pair : m_instances) {
        rows.push_back(pair.second);
    }
    return rows;
}

nlohmann::json InferenceRuntime::infer(const UnifiedInferRequest& request)
{
    LoadedModelInstance inst;
    std::unique_ptr<INativeModelProvider>* provider_slot = nullptr;
    {
        std::lock_guard lock(m_mutex);
        const auto iter = m_instances.find(request.model_id);
        if (m_instances.end() == iter) {
            return {{"success", false},
                    {"error", {{"code", "E-MDL-1002"}, {"message", "not loaded on runtime"}}}};
        }
        inst = iter->second;
        provider_slot = &m_providers[request.model_id];
    }

    if (!m_scheduler.acquire(request.priority)) {
        return {{"success", false},
                {"error", {{"code", "E-MDL-2003"}, {"message", "scheduler busy"}}}};
    }

    const auto start = std::chrono::steady_clock::now();
    nlohmann::json body = inferLoaded(inst, request);
    const auto latency_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start)
            .count();
    m_scheduler.release();

    if (body.value("success", false) && body.contains("output")) {
        const auto guarded =
            guardModelOutput(body["output"], request.caller);
        body["output"] = guarded.output;
        body["safety"] = {{"actuation_hints", guarded.contained_actuation_hints},
                          {"direct_actuation", guarded.direct_actuation_allowed}};
    }
    body["stats"] = {{"latency_ms", latency_ms},
                     {"scheduler_active", m_scheduler.activeJobs()},
                     {"management_reachable", m_management_reachable},
                     {"registry_sync_ok", inst.registry_sync_ok}};
    body["caller"] = toString(request.caller);
    if (provider_slot && *provider_slot) {
        body["provider"] = (*provider_slot)->providerName();
    }
    traceLog(LogLevel::Info, "P05-Runtime", ChainPhase::Exit, "统一推理完成",
             {{"model_id", request.model_id},
              {"caller", toString(request.caller)},
              {"trace_id", request.trace_id}});
    return body;
}

nlohmann::json InferenceRuntime::inferLoaded(
    const LoadedModelInstance& inst, const UnifiedInferRequest& request)
{
    if (inst.model_id.rfind("intent.", 0) == 0) {
        return IntentInferencer::infer(inst.model_id, request.input);
    }

    std::lock_guard lock(m_mutex);
    const auto prov_it = m_providers.find(inst.model_id);
    if (prov_it == m_providers.end() || !prov_it->second) {
        return {{"success", false},
                {"error", {{"code", "E-MDL-2002"}, {"message", "provider missing"}}}};
    }
    std::string error;
    nlohmann::json raw =
        prov_it->second->infer(inst.manifest_snapshot, request.input, error);
    if (!error.empty()) {
        return {{"success", false},
                {"error", {{"code", "E-MDL-2004"}, {"message", error}}}};
    }
    return {{"success", true},
            {"model_id", inst.model_id},
            {"backend", m_router.routeLabel(inst.manifest_snapshot)},
            {"output", raw}};
}

}  // namespace htwos::model