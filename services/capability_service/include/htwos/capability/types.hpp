/**
 * @file types.hpp
 * @brief Capability 契约公共类型（Robot OS §3.2～§3.7）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 *
 * | Date       | Version | Author | Description                |
 * |------------|---------|--------|----------------------------|
 * | 2026-12-07 | v0.1    | wangml | 初版                       |
 * | 2026-12-07 | v0.1.1  | wangml | hantewin 命名与 Doxygen    |
 * | 2026-12-07 | v0.2    | wangml | 对齐六组契约 §3 字段与错误 |
 *
 * **迁移（PLUG-009）：** 领域消息以 `htwos::contract::v1::capability::*` 为准；
 * 本文件为 HTTP MVP 遗留，禁止新增与 .proto 同名的 message 字段集。
 */
#ifndef HTWOS_CAPABILITY_TYPES_HPP_H
#define HTWOS_CAPABILITY_TYPES_HPP_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace htwos::capability {

/** @brief 服务逻辑名（SVC-401 Capability Contract） */
inline constexpr const char* kServiceName = "capability_service";
/** @brief C++ 实现版本 */
inline constexpr const char* kServiceVersion = "0.2.0-cpp";
/** @brief 冻结契约版本（§3.2 contract_version） */
inline constexpr const char* kContractVersion = "1.0.0";
inline constexpr int kContractMajor = 1;

/** @brief §3.3 调用模式 */
enum class CallMode { kSync, kAsyncHandle, kStream };

/** @brief §3.4 QoS 档位 */
enum class QosClass { kRtControl, kFast, kCognitive, kOffline };

/** @brief 能力目录生命周期状态 */
enum class CapabilityStatus { kRegistered, kActive, kDegraded, kUnavailable };

/** @brief 调用实例状态 */
enum class InvocationStatus {
    kPending,
    kRunning,
    kSucceeded,
    kFailed,
    kCancelled
};

enum class RiskLevel { kLow, kMedium, kHigh, kCritical };
enum class CapabilityLevel { kFull, kDegraded };

std::string toString(CapabilityStatus value);
std::string toString(InvocationStatus value);
std::string toString(RiskLevel value);
std::string toString(CapabilityLevel value);
std::string toString(CallMode value);
std::string toString(QosClass value);

std::optional<CapabilityStatus>
parseCapabilityStatus(const std::string& text);
std::optional<CallMode> parseCallMode(const std::string& text);
std::optional<QosClass> parseQosClass(const std::string& text);

int parseContractMajor(const std::string& contract_version);

struct QoSProfile {
    int latency_budget_ms = 5000;
    double availability_target = 0.99;
};

struct CapabilityDependency {
    std::vector<std::string> capabilities;
    std::vector<std::string> models;
    std::vector<std::string> devices;
};

struct ConcurrencyProfile {
    int max_instances = 1;
    std::string mutex_group;
};

/**
 * @brief Capability Manifest（§3.2，不含 ROS topic 等实现私有字段）
 */
struct CapabilityManifest {
    std::string capability_id;
    std::string name;
    std::string contract_version = kContractVersion;
    int contract_version_major = kContractMajor;
    std::string version = "1.0.0";
    std::string description;
    std::string category;
    CallMode call_mode = CallMode::kSync;
    QosClass qos_class = QosClass::kFast;
    bool idempotent = true;
    std::string input_schema_json;
    std::string output_schema_json;
    /** @brief §3.2 permissions（如 navigation.execute） */
    std::vector<std::string> permissions;
    RiskLevel risk_level = RiskLevel::kLow;
    QoSProfile qos{};
    CapabilityDependency dependencies{};
    ConcurrencyProfile concurrency{};
    std::vector<std::string> input_frames;
    std::vector<std::string> output_frames;
    std::vector<std::string> supported_hardware;
    std::vector<std::string> execution_envs{"physical", "simulation", "mock",
                                            "test"};
    std::string provider_id;
    std::vector<std::string> suspend_points;
    int max_uninterruptible_ms = 0;
    std::optional<std::string> abort_safe_pose;
    CapabilityStatus status = CapabilityStatus::kActive;
    bool health_ok = true;
    bool routable = true;
    std::optional<std::string> route_block_reason;
    std::optional<std::string> route_block_code;
    std::string updated_at_iso;
};

struct CapabilitySummary {
    std::string capability_id;
    std::string name;
    std::string contract_version;
    std::string version;
    std::string category;
    CallMode call_mode;
    QosClass qos_class;
    CapabilityStatus status;
    bool routable;
    std::string provider_id;
    bool health_ok;
};

struct InvokeRequest {
    std::string caller_id;
    std::optional<std::string> skill_instance_id;
    std::optional<std::string> task_id;
    std::optional<std::string> trace_id;
    std::optional<std::string> idempotency_key;
    std::string input_json;
    std::optional<int> deadline_ms;
    std::string context_json = "{}";
    std::string execution_env = "physical";
};

struct InvocationRecord {
    std::string invocation_id;
    std::string capability_id;
    std::string provider_id;
    InvocationStatus status;
    CapabilityLevel capability_level = CapabilityLevel::kFull;
    std::optional<std::string> degraded_reason;
    std::optional<std::string> output_json;
    std::optional<std::string> error_code;
    std::optional<std::string> error_message;
    std::string created_at_iso;
    std::optional<std::string> completed_at_iso;
    std::string caller_id;
    std::optional<std::string> task_id;
    std::optional<std::string> trace_id;
    std::string input_json;
};

struct UpdateHealthRequest {
    bool health_ok;
    std::optional<CapabilityStatus> status;
    std::optional<std::string> reason;
};

enum class StoreError {
    kCapabilityNotFound,
    kInvocationNotFound,
    kInvalidInput,
    kPermissionDenied,
    kCapabilityUnavailable,
    kCapabilityUnhealthy,
    kNotRoutable,
    kFrameRequirement,
};

struct StoreErrorInfo {
    StoreError code;
    std::string message;
    std::string cap_error_code;
};

} // namespace htwos::capability

#endif // HTWOS_CAPABILITY_TYPES_HPP_H