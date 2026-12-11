/**
 * @file manager.hpp
 * @brief Provider Manager：注册、生命周期、租约、Body Manifest
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 */
#ifndef HTWOS_PROVIDER_MANAGER_HPP_H
#define HTWOS_PROVIDER_MANAGER_HPP_H

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "htwos/provider/hal/device_manager.hpp"
#include "htwos/provider/types.hpp"

namespace htwos::provider {

/**
 * @class ProviderManager
 * @brief SVC-403～406 管理面内存事实源（租约、阶段、健康）
 */
class ProviderManager {
 public:
    explicit ProviderManager(hal::DeviceManager& hal);

    void seedDefaults();
    void resetForTests();

    std::vector<ProviderRecord> listProviders(
        const std::optional<std::string>& capability_id,
        const std::optional<ProviderType>& provider_type,
        const std::optional<Phase>& phase) const;

    ProviderRecord getProvider(const std::string& provider_id) const;
    ProviderRecord registerProvider(const nlohmann::json& body);

    ProviderRecord activate(const std::string& provider_id);
    ProviderRecord drain(const std::string& provider_id);
    ProviderRecord shutdown(const std::string& provider_id);
    ProviderRecord reportHealth(const std::string& provider_id, Health health,
                                const std::optional<std::string>& detail);

    LeaseGrant acquireLease(const LeaseRequest& request);
    LeaseGrant renewLease(const std::string& lease_id, int ttl_ms);
    void releaseLease(const std::string& lease_id);

    nlohmann::json invokeSync(const SyncInvokeRequest& request);

    nlohmann::json getBodyManifest(const std::string& body_id) const;
    nlohmann::json upsertBodyManifest(const nlohmann::json& manifest);
    std::vector<nlohmann::json> listBodies() const;

    std::vector<hal::HalDevice> listHalDevices(
        const std::optional<std::string>& body_id) const;
    nlohmann::json halRead(const std::string& device_id, const std::string& channel_id);
    nlohmann::json halWrite(const std::string& device_id, const std::string& channel_id,
                            const nlohmann::json& value);

    void purgeExpiredLeases();

 private:
    void validateRegisterJson(const nlohmann::json& body) const;
    void ensureLeaseValid(const std::string& lease_id) const;
    bool supportsMode(const ProviderRecord& record, InvokeMode mode) const;
    void checkRemoteCircuit(const ProviderRecord& record) const;

    hal::DeviceManager& m_hal;
    mutable std::mutex m_mutex;
    std::unordered_map<std::string, ProviderRecord> m_providers;
    std::unordered_map<std::string, LeaseGrant> m_leases;
    std::unordered_map<std::string, nlohmann::json> m_bodies;
    int m_lease_seq = 0;
};

}  // namespace htwos::provider

#endif  // HTWOS_PROVIDER_MANAGER_HPP_H