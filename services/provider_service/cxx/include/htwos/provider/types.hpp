/**
 * @file types.hpp
 * @brief Provider 契约公共类型（§4.2、§4.5、§0.3）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 *
 * | Date       | Version | Author | Description          |
 * |------------|---------|--------|----------------------|
 * | 2026-12-07 | v0.1    | wangml | 初版，hantewin 规范  |
 */
#ifndef HTWOS_PROVIDER_TYPES_HPP_H
#define HTWOS_PROVIDER_TYPES_HPP_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace htwos::provider {

/** @brief 四类能力实现（§4.1） */
enum class ProviderType { kPhysical, kSimulation, kMock, kRemote };

/** @brief Provider 健康档位（§4.2 Health） */
enum class Health : std::uint8_t { kReady, kDegraded, kUnavailable };

/** @brief Provider 生命周期阶段（§4.4） */
enum class Phase : std::uint8_t {
    kRegistering,
    kActive,
    kDraining,
    kUnloaded,
    kFault
};

/** @brief IProvider 调用模式（§4.2） */
enum class InvokeMode { kSync, kAsync, kStream };

/** @brief 默认租约 TTL（毫秒），契约 §4.5 */
constexpr int kDefaultLeaseTtlMs = 2000;

ProviderType parseProviderType(const std::string& type_str);
const char* toString(ProviderType provider_type);
const char* toString(Health health);
const char* toString(Phase phase);
const char* toString(InvokeMode invoke_mode);
Phase parsePhase(const std::string& phase_str);

/** @brief 内存中的 Provider 注册记录 */
struct ProviderRecord {
    std::string provider_id;
    std::string provider_name;
    ProviderType provider_type = ProviderType::kMock;
    std::string soc;
    std::vector<std::string> capability_ids;
    std::vector<std::string> mutex_groups;
    std::vector<InvokeMode> invoke_modes{InvokeMode::kSync};
    Health health = Health::kReady;
    Phase phase = Phase::kRegistering;
    std::optional<std::string> fallback_local;
    std::string contract_version = "1.0.0";
    int remote_failure_streak = 0;
    std::int64_t circuit_open_until_mono_ns = 0;
    nlohmann::json capability_manifest = nlohmann::json::object();
};

/** @brief 租约申请（§4.5 LeaseRequest） */
struct LeaseRequest {
    std::string capability_id;
    std::string provider_id;
    std::string skill_instance_id;
    int ttl_ms = kDefaultLeaseTtlMs;
    bool exclusive = true;
    int priority = 100;
    std::optional<std::string> mutex_group;
};

/** @brief 租约授予结果 */
struct LeaseGrant {
    std::string lease_id;
    std::int64_t expires_at_mono_ns = 0;
    std::string provider_id;
    std::string capability_id;
    std::string skill_instance_id;
    std::optional<std::string> mutex_group;
};

/** @brief 同步调用请求（管理面 Mock） */
struct SyncInvokeRequest {
    std::string lease_id;
    nlohmann::json input = nlohmann::json::object();
};

std::int64_t monotonicNowNs();
nlohmann::json providerToJson(const ProviderRecord& record);
nlohmann::json leaseToJson(const LeaseGrant& grant);

}  // namespace htwos::provider

#endif  // HTWOS_PROVIDER_TYPES_HPP_H