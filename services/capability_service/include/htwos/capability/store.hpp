/**
 * @file store.hpp
 * @brief 能力目录与调用（SVC-401 Registry + SVC-402 Router MVP）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#ifndef HTWOS_CAPABILITY_STORE_HPP_H
#define HTWOS_CAPABILITY_STORE_HPP_H

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "htwos/capability/router.hpp"
#include "htwos/capability/types.hpp"

namespace htwos::capability {

/**
 * @class CapabilityStore
 * @brief §3.6 Registry 元数据 + 受控 Invoke 门面
 */
class CapabilityStore {
  public:
    CapabilityStore();

    std::vector<CapabilitySummary>
    listCapabilities(const std::optional<std::string>& domain,
                     const std::optional<std::string>& provider_id,
                     const std::optional<CapabilityStatus>& status,
                     const std::optional<CallMode>& call_mode,
                     const std::optional<QosClass>& qos_class,
                     bool only_healthy, bool only_routable) const;

    std::optional<CapabilityManifest>
    getCapability(const std::string& capability_id) const;

    CapabilityManifest registerCapability(const CapabilityManifest& manifest);

    CapabilityManifest updateHealth(const std::string& capability_id,
                                    const UpdateHealthRequest& request);

    RouteResult route(const std::string& capability_id,
                      const RouteRequest& request) const;

    std::pair<std::optional<InvocationRecord>, std::optional<StoreErrorInfo>>
    invoke(const std::string& capability_id, const InvokeRequest& request);

    std::optional<InvocationRecord>
    getInvocation(const std::string& invocation_id) const;

    std::vector<InvocationRecord>
    listInvocations(const std::optional<std::string>& trace_id,
                    const std::optional<std::string>& caller_id,
                    std::size_t limit) const;

    std::pair<std::optional<InvocationRecord>, std::optional<StoreErrorInfo>>
    cancelInvocation(const std::string& invocation_id);

    void resetForTests();

    /** @brief MVP 调用方权限（对接 Policy Gate 前） */
    static std::vector<std::string>
    permissionsForCaller(const std::string& caller_id);

    int capabilityCount() const;
    int activeInvocationCount() const;

  private:
    void seedDefaults();
    void validateInput(const CapabilityManifest& manifest,
                       const std::string& input_json) const;
    void validateFrames(const CapabilityManifest& manifest,
                        const std::string& input_json) const;
    std::string mockOutput(const CapabilityManifest& manifest,
                           const std::string& input_json) const;
    mutable std::mutex m_mutex;
    std::unordered_map<std::string, CapabilityManifest> m_capabilities;
    std::unordered_map<std::string, InvocationRecord> m_invocations;
    std::unordered_map<std::string, std::string> m_idempotency;
};

} // namespace htwos::capability

#endif // HTWOS_CAPABILITY_STORE_HPP_H