/**
 * @file types.cpp
 * @brief Provider 公共类型序列化与解析
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#include "htwos/provider/types.hpp"

#include <chrono>

namespace htwos::provider {

ProviderType parseProviderType(const std::string& type_str)
{
    if ("physical" == type_str) {
        return ProviderType::kPhysical;
    }
    if ("simulation" == type_str) {
        return ProviderType::kSimulation;
    }
    if ("mock" == type_str) {
        return ProviderType::kMock;
    }
    if ("remote" == type_str) {
        return ProviderType::kRemote;
    }
    throw std::invalid_argument("unknown provider_type");
}

const char* toString(ProviderType provider_type)
{
    switch (provider_type) {
    case ProviderType::kPhysical:
        return "physical";
    case ProviderType::kSimulation:
        return "simulation";
    case ProviderType::kMock:
        return "mock";
    case ProviderType::kRemote:
        return "remote";
    }
    return "mock";
}

const char* toString(Health health)
{
    switch (health) {
    case Health::kReady:
        return "ready";
    case Health::kDegraded:
        return "degraded";
    case Health::kUnavailable:
        return "unavailable";
    }
    return "unavailable";
}

const char* toString(Phase phase)
{
    switch (phase) {
    case Phase::kRegistering:
        return "registering";
    case Phase::kActive:
        return "active";
    case Phase::kDraining:
        return "draining";
    case Phase::kUnloaded:
        return "unloaded";
    case Phase::kFault:
        return "fault";
    }
    return "fault";
}

const char* toString(InvokeMode invoke_mode)
{
    switch (invoke_mode) {
    case InvokeMode::kSync:
        return "sync";
    case InvokeMode::kAsync:
        return "async";
    case InvokeMode::kStream:
        return "stream";
    }
    return "sync";
}

Phase parsePhase(const std::string& phase_str)
{
    if ("registering" == phase_str) {
        return Phase::kRegistering;
    }
    if ("active" == phase_str) {
        return Phase::kActive;
    }
    if ("draining" == phase_str) {
        return Phase::kDraining;
    }
    if ("unloaded" == phase_str) {
        return Phase::kUnloaded;
    }
    if ("fault" == phase_str) {
        return Phase::kFault;
    }
    throw std::invalid_argument("unknown phase");
}

std::int64_t monotonicNowNs()
{
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
}

nlohmann::json providerToJson(const ProviderRecord& record)
{
    nlohmann::json modes = nlohmann::json::array();
    for (auto mode : record.invoke_modes) {
        modes.push_back(toString(mode));
    }
    auto json = nlohmann::json{{"provider_id", record.provider_id},
                               {"provider_name", record.provider_name},
                               {"provider_type", toString(record.provider_type)},
                               {"soc", record.soc},
                               {"capability_ids", record.capability_ids},
                               {"mutex_groups", record.mutex_groups},
                               {"invoke_modes", modes},
                               {"health", toString(record.health)},
                               {"phase", toString(record.phase)},
                               {"contract_version", record.contract_version}};
    if (record.fallback_local) {
        json["fallback_local"] = *record.fallback_local;
    }
    if (!record.capability_manifest.is_null()) {
        json["capability_manifest"] = record.capability_manifest;
    }
    return json;
}

nlohmann::json leaseToJson(const LeaseGrant& grant)
{
    return {{"lease_id", grant.lease_id},
            {"provider_id", grant.provider_id},
            {"capability_id", grant.capability_id},
            {"skill_instance_id", grant.skill_instance_id},
            {"expires_at_mono_ns", grant.expires_at_mono_ns}};
}

}  // namespace htwos::provider