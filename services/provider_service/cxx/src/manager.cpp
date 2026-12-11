/**
 * @file manager.cpp
 * @brief Provider Manager 核心业务逻辑
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 */
#include "htwos/provider/manager.hpp"

#include <cstdlib>
#include <fstream>
#include <vector>

#include "htwos/provider/errors.hpp"
#include "htwos/provider/hbox_bridge.hpp"
#include "htwos/provider/model_reserve.hpp"
#include "htwos/provider/state_machine.hpp"

namespace htwos::provider {

namespace {

constexpr int kRemoteFailThreshold = 3;
constexpr std::int64_t kRemoteCircuitOpenNs = 30'000'000'000LL;
constexpr std::int64_t kNsPerMs = 1'000'000LL;

bool providerIdValid(const std::string& provider_id)
{
    return std::string::npos != provider_id.find('@');
}

void transitionPhase(ProviderRecord& record, Phase target_phase)
{
    if (!canTransition(record.phase, target_phase)) {
        throw ProviderServiceError("E-PROV-0420");
    }
    record.phase = target_phase;
}

}  // namespace

ProviderManager::ProviderManager(hal::DeviceManager& hal) : m_hal(hal)
{
}

void ProviderManager::seedDefaults()
{
    std::lock_guard<std::mutex> guard(m_mutex);

    ProviderRecord nav;
    nav.provider_id = "nav2_provider@rk3588-01";
    nav.provider_name = "nav2_provider";
    nav.provider_type = ProviderType::kPhysical;
    nav.soc = "rk3588";
    nav.capability_ids = {"navigation.goto", "localization.get_pose"};
    nav.mutex_groups = {"base_motion"};
    nav.invoke_modes = {InvokeMode::kSync, InvokeMode::kAsync};
    nav.health = Health::kReady;
    nav.phase = Phase::kActive;

    ProviderRecord mock;
    mock.provider_id = "vision_mock@rk3588-01";
    mock.provider_name = "vision_mock";
    mock.provider_type = ProviderType::kMock;
    mock.soc = "rk3588";
    mock.capability_ids = {"vision.object_detection"};
    mock.invoke_modes = {InvokeMode::kSync};
    mock.health = Health::kReady;
    mock.phase = Phase::kActive;

    ProviderRecord remote;
    remote.provider_id = "vlm_remote@rk3588-01";
    remote.provider_name = "vlm_remote";
    remote.provider_type = ProviderType::kRemote;
    remote.soc = "rk3588";
    remote.capability_ids = {"cognition.scene_vlm", "cognition.vlm_infer"};
    remote.fallback_local = "vision_provider@rk3588-01";
    remote.invoke_modes = {InvokeMode::kSync};
    remote.health = Health::kReady;
    remote.phase = Phase::kActive;

    ProviderRecord camera;
    camera.provider_id = "camera_provider@rk3588-01";
    camera.provider_name = "camera_provider";
    camera.provider_type = ProviderType::kPhysical;
    camera.soc = "rk3588";
    camera.capability_ids = {"camera.capture"};
    camera.invoke_modes = {InvokeMode::kSync, InvokeMode::kStream};
    camera.health = Health::kReady;
    camera.phase = Phase::kActive;

    ProviderRecord vision;
    vision.provider_id = "vision_provider@rk3588-01";
    vision.provider_name = "vision_provider";
    vision.provider_type = ProviderType::kMock;
    vision.soc = "rk3588";
    vision.capability_ids = {"vision.scene_understanding",
                             "vision.object_detection",
                             "vision.target_recognition"};
    vision.invoke_modes = {InvokeMode::kSync};
    vision.health = Health::kReady;
    vision.phase = Phase::kActive;

    ProviderRecord localization;
    localization.provider_id = "localization_provider@rk3588-01";
    localization.provider_name = "localization_provider";
    localization.provider_type = ProviderType::kPhysical;
    localization.soc = "rk3588";
    localization.capability_ids = {"localization.get_pose"};
    localization.invoke_modes = {InvokeMode::kSync};
    localization.health = Health::kReady;
    localization.phase = Phase::kActive;

    m_providers[nav.provider_id] = nav;
    m_providers[mock.provider_id] = mock;
    m_providers[remote.provider_id] = remote;
    m_providers[camera.provider_id] = camera;
    m_providers[vision.provider_id] = vision;
    m_providers[localization.provider_id] = localization;

    ProviderRecord manipulation;
    manipulation.provider_id = "manipulation_provider@rk3588-01";
    manipulation.provider_name = "manipulation_provider";
    manipulation.provider_type = ProviderType::kMock;
    manipulation.soc = "rk3588";
    manipulation.capability_ids = {"manipulation.plan_grasp"};
    manipulation.invoke_modes = {InvokeMode::kSync};
    manipulation.health = Health::kReady;
    manipulation.phase = Phase::kActive;

    ProviderRecord motion;
    motion.provider_id = "motion_provider@rk3588-01";
    motion.provider_name = "motion_provider";
    motion.provider_type = ProviderType::kMock;
    motion.soc = "rk3588";
    motion.capability_ids = {"motion.execute_trajectory"};
    motion.invoke_modes = {InvokeMode::kSync, InvokeMode::kAsync};
    motion.mutex_groups = {"arm_motion"};
    motion.health = Health::kReady;
    motion.phase = Phase::kActive;

    ProviderRecord gripper;
    gripper.provider_id = "gripper_provider@rk3588-01";
    gripper.provider_name = "gripper_provider";
    gripper.provider_type = ProviderType::kPhysical;
    gripper.soc = "rk3588";
    gripper.capability_ids = {"gripper.set"};
    gripper.invoke_modes = {InvokeMode::kSync};
    gripper.health = Health::kReady;
    gripper.phase = Phase::kActive;

    ProviderRecord vla;
    vla.provider_id = "vla_provider@rk3588-01";
    vla.provider_name = "vla_provider";
    vla.provider_type = ProviderType::kRemote;
    vla.soc = "rk3588";
    vla.capability_ids = {"policy.vla_infer"};
    vla.invoke_modes = {InvokeMode::kSync};
    vla.health = Health::kReady;
    vla.phase = Phase::kActive;

    ProviderRecord speech;
    speech.provider_id = "speech_provider@rk3588-01";
    speech.provider_name = "speech_provider";
    speech.provider_type = ProviderType::kMock;
    speech.soc = "rk3588";
    speech.capability_ids = {"speech.asr", "speech.tts"};
    speech.invoke_modes = {InvokeMode::kSync, InvokeMode::kStream};
    speech.health = Health::kReady;
    speech.phase = Phase::kActive;

    ProviderRecord world;
    world.provider_id = "world_provider@rk3588-01";
    world.provider_name = "world_provider";
    world.provider_type = ProviderType::kMock;
    world.soc = "rk3588";
    world.capability_ids = {"world.predict_state"};
    world.invoke_modes = {InvokeMode::kSync};
    world.health = Health::kReady;
    world.phase = Phase::kActive;

    m_providers[manipulation.provider_id] = manipulation;
    m_providers[motion.provider_id] = motion;
    m_providers[gripper.provider_id] = gripper;
    m_providers[vla.provider_id] = vla;
    m_providers[speech.provider_id] = speech;
    m_providers[world.provider_id] = world;

    const char* env_path = std::getenv("HTWOS_BODY_MANIFEST_DIR");
    std::vector<std::string> search_dirs;
    if (env_path) {
        search_dirs.emplace_back(env_path);
    }
    search_dirs.emplace_back("data/body_manifests");
    search_dirs.emplace_back("../data/body_manifests");
    search_dirs.emplace_back("../../data/body_manifests");

    std::ifstream manifest_file;
    for (const auto& dir : search_dirs) {
        manifest_file.open(dir + "/wheely-compact-02.json");
        if (manifest_file) {
            break;
        }
    }
    if (manifest_file) {
        nlohmann::json body_json;
        manifest_file >> body_json;
        m_bodies[body_json["body_id"].get<std::string>()] = body_json;
        m_hal.loadFromBodyManifest(body_json);
    }
}

void ProviderManager::resetForTests()
{
    std::lock_guard<std::mutex> guard(m_mutex);
    m_providers.clear();
    m_leases.clear();
    m_bodies.clear();
    m_lease_seq = 0;
    m_hal.resetForTests();
}

std::vector<ProviderRecord> ProviderManager::listProviders(
    const std::optional<std::string>& capability_id,
    const std::optional<ProviderType>& provider_type,
    const std::optional<Phase>& phase) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    std::vector<ProviderRecord> result;
    for (const auto& entry : m_providers) {
        const auto& record = entry.second;
        if (capability_id) {
            bool matched = false;
            for (const auto& cap_id : record.capability_ids) {
                if (cap_id == *capability_id) {
                    matched = true;
                }
            }
            if (!matched) {
                continue;
            }
        }
        if (provider_type && record.provider_type != *provider_type) {
            continue;
        }
        if (phase && record.phase != *phase) {
            continue;
        }
        result.push_back(record);
    }
    return result;
}

ProviderRecord ProviderManager::getProvider(const std::string& provider_id) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    const auto iter = m_providers.find(provider_id);
    if (iter == m_providers.end()) {
        throw ProviderServiceError("E-PROV-0404");
    }
    return iter->second;
}

void ProviderManager::validateRegisterJson(const nlohmann::json& body) const
{
    if (!body.contains("provider_id") || !body.contains("provider_type") ||
        !body.contains("capability_ids")) {
        throw ProviderServiceError("E-PROV-1806",
                                   "缺少 provider_id / provider_type / capability_ids");
    }
    const auto provider_id = body["provider_id"].get<std::string>();
    if (!providerIdValid(provider_id)) {
        throw ProviderServiceError("E-PROV-1806", "provider_id 须为 {name}@{soc}-{seq}");
    }
    if (!body["capability_ids"].is_array() || body["capability_ids"].empty()) {
        throw ProviderServiceError("E-PROV-1806", "capability_ids 非空数组");
    }
    parseProviderType(body["provider_type"].get<std::string>());
    if ("remote" == body["provider_type"].get<std::string>() &&
        (!body.contains("fallback_local") || body["fallback_local"].is_null())) {
        throw ProviderServiceError("E-PROV-1806", "remote Provider 须声明 fallback_local");
    }
}

ProviderRecord ProviderManager::registerProvider(const nlohmann::json& body)
{
    validateRegisterJson(body);
    std::lock_guard<std::mutex> guard(m_mutex);

    ProviderRecord record;
    record.provider_id = body["provider_id"];
    record.provider_name =
        body.value("provider_name", record.provider_id.substr(0, record.provider_id.find('@')));
    record.provider_type = parseProviderType(body["provider_type"]);
    record.soc = body.value("soc", "unknown");
    for (const auto& cap : body["capability_ids"]) {
        record.capability_ids.push_back(cap.get<std::string>());
    }
    if (body.contains("mutex_groups")) {
        for (const auto& group : body["mutex_groups"]) {
            record.mutex_groups.push_back(group.get<std::string>());
        }
    }
    if (body.contains("invoke_modes")) {
        record.invoke_modes.clear();
        for (const auto& mode_json : body["invoke_modes"]) {
            const auto mode_str = mode_json.get<std::string>();
            if ("async" == mode_str) {
                record.invoke_modes.push_back(InvokeMode::kAsync);
            } else if ("stream" == mode_str) {
                record.invoke_modes.push_back(InvokeMode::kStream);
            } else {
                record.invoke_modes.push_back(InvokeMode::kSync);
            }
        }
    }
    if (body.contains("fallback_local") && !body["fallback_local"].is_null()) {
        record.fallback_local = body["fallback_local"].get<std::string>();
    }
    if (body.contains("capability_manifest")) {
        record.capability_manifest = body["capability_manifest"];
    }
    record.contract_version = body.value("contract_version", "1.0.0");
    record.phase = Phase::kRegistering;
    record.health = Health::kReady;

    if (body.contains("calibration_expired") && body["calibration_expired"].get<bool>()) {
        record.phase = Phase::kFault;
        m_providers[record.provider_id] = record;
        throw ProviderServiceError("E-PROV-1806", "标定或契约校验失败");
    }
    transitionPhase(record, Phase::kActive);
    m_providers[record.provider_id] = record;
    return record;
}

ProviderRecord ProviderManager::activate(const std::string& provider_id)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    const auto iter = m_providers.find(provider_id);
    if (iter == m_providers.end()) {
        throw ProviderServiceError("E-PROV-0404");
    }
    auto& record = iter->second;
    if (Phase::kFault == record.phase) {
        transitionPhase(record, Phase::kRegistering);
    }
    transitionPhase(record, Phase::kActive);
    return record;
}

ProviderRecord ProviderManager::drain(const std::string& provider_id)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    auto iter = m_providers.find(provider_id);
    if (iter == m_providers.end()) {
        throw ProviderServiceError("E-PROV-0404");
    }
    transitionPhase(iter->second, Phase::kDraining);
    return iter->second;
}

ProviderRecord ProviderManager::shutdown(const std::string& provider_id)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    auto iter = m_providers.find(provider_id);
    if (iter == m_providers.end()) {
        throw ProviderServiceError("E-PROV-0404");
    }
    if (Phase::kDraining == iter->second.phase) {
        transitionPhase(iter->second, Phase::kUnloaded);
    } else {
        transitionPhase(iter->second, Phase::kDraining);
        transitionPhase(iter->second, Phase::kUnloaded);
    }
    for (auto lease_iter = m_leases.begin(); lease_iter != m_leases.end();) {
        if (lease_iter->second.provider_id == provider_id) {
            lease_iter = m_leases.erase(lease_iter);
        } else {
            ++lease_iter;
        }
    }
    return iter->second;
}

ProviderRecord ProviderManager::reportHealth(const std::string& provider_id, Health health,
                                             const std::optional<std::string>&)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    auto iter = m_providers.find(provider_id);
    if (iter == m_providers.end()) {
        throw ProviderServiceError("E-PROV-0404");
    }
    iter->second.health = health;
    if (Health::kUnavailable == health) {
        iter->second.phase = Phase::kFault;
    }
    return iter->second;
}

void ProviderManager::purgeExpiredLeases()
{
    const auto now_ns = monotonicNowNs();
    for (auto iter = m_leases.begin(); iter != m_leases.end();) {
        if (iter->second.expires_at_mono_ns <= now_ns) {
            iter = m_leases.erase(iter);
        } else {
            ++iter;
        }
    }
}

void ProviderManager::ensureLeaseValid(const std::string& lease_id) const
{
    const auto iter = m_leases.find(lease_id);
    if (iter == m_leases.end()) {
        throw ProviderServiceError("E-PROV-1801");
    }
    if (iter->second.expires_at_mono_ns <= monotonicNowNs()) {
        throw ProviderServiceError("E-PROV-1801");
    }
}

bool ProviderManager::supportsMode(const ProviderRecord& record, InvokeMode mode) const
{
    for (auto supported : record.invoke_modes) {
        if (supported == mode) {
            return true;
        }
    }
    return false;
}

void ProviderManager::checkRemoteCircuit(const ProviderRecord& record) const
{
    if (ProviderType::kRemote != record.provider_type) {
        return;
    }
    if (record.circuit_open_until_mono_ns > monotonicNowNs()) {
        throw ProviderServiceError("E-PROV-1802", "remote 熔断中，走 fallback_local");
    }
}

LeaseGrant ProviderManager::acquireLease(const LeaseRequest& request)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    purgeExpiredLeases();

    const auto provider_iter = m_providers.find(request.provider_id);
    if (provider_iter == m_providers.end()) {
        throw ProviderServiceError("E-PROV-0404");
    }
    auto& provider = provider_iter->second;
    if (!acceptsNewWork(provider.phase)) {
        throw ProviderServiceError("E-PROV-1802", "Provider 非 Active");
    }
    if (Health::kReady != provider.health) {
        throw ProviderServiceError("E-PROV-1802");
    }
    checkRemoteCircuit(provider);

    bool capability_matched = false;
    for (const auto& cap_id : provider.capability_ids) {
        if (cap_id == request.capability_id) {
            capability_matched = true;
        }
    }
    if (!capability_matched) {
        throw ProviderServiceError("E-PROV-0500", "capability 不在该 Provider 上");
    }

    std::optional<std::string> mutex_group;
    if (!provider.mutex_groups.empty()) {
        mutex_group = provider.mutex_groups.front();
    }
    if (request.mutex_group) {
        mutex_group = *request.mutex_group;
    }

    if (request.exclusive && mutex_group) {
        for (const auto& lease_entry : m_leases) {
            const auto& lease = lease_entry.second;
            if (lease.mutex_group && *lease.mutex_group == *mutex_group &&
                lease.expires_at_mono_ns > monotonicNowNs()) {
                throw ProviderServiceError("E-PROV-1805");
            }
        }
    }

    LeaseGrant grant;
    grant.lease_id = "ls-" + std::to_string(++m_lease_seq);
    grant.provider_id = request.provider_id;
    grant.capability_id = request.capability_id;
    grant.skill_instance_id = request.skill_instance_id;
    grant.mutex_group = mutex_group;
    const int ttl_ms = (request.ttl_ms > 0) ? request.ttl_ms : kDefaultLeaseTtlMs;
    grant.expires_at_mono_ns =
        monotonicNowNs() + static_cast<std::int64_t>(ttl_ms) * kNsPerMs;
    m_leases[grant.lease_id] = grant;
    return grant;
}

LeaseGrant ProviderManager::renewLease(const std::string& lease_id, int ttl_ms)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    const auto iter = m_leases.find(lease_id);
    if (iter == m_leases.end()) {
        throw ProviderServiceError("E-PROV-1801");
    }
    const int effective_ttl = (ttl_ms > 0) ? ttl_ms : kDefaultLeaseTtlMs;
    iter->second.expires_at_mono_ns =
        monotonicNowNs() + static_cast<std::int64_t>(effective_ttl) * kNsPerMs;
    return iter->second;
}

void ProviderManager::releaseLease(const std::string& lease_id)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    m_leases.erase(lease_id);
}

nlohmann::json ProviderManager::invokeSync(const SyncInvokeRequest& request)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    purgeExpiredLeases();
    ensureLeaseValid(request.lease_id);

    const auto& lease = m_leases.at(request.lease_id);
    auto& provider = m_providers.at(lease.provider_id);
    if (!acceptsInFlightWork(provider.phase)) {
        throw ProviderServiceError("E-PROV-1802");
    }
    if (Health::kReady != provider.health) {
        throw ProviderServiceError("E-PROV-1802");
    }
    if (!supportsMode(provider, InvokeMode::kSync)) {
        throw ProviderServiceError("E-PROV-1804");
    }
    if (request.input.contains("require_calibration") &&
        request.input["require_calibration"].get<bool>() &&
        false == request.input.value("calibration_valid", true)) {
        throw ProviderServiceError("E-PROV-1807");
    }
    if (request.input.contains("simulate_fault") &&
        request.input["simulate_fault"].get<bool>()) {
        throw ProviderServiceError("E-PROV-1803");
    }
    if (request.input.contains("simulate_remote_fail") &&
        request.input["simulate_remote_fail"].get<bool>() &&
        ProviderType::kRemote == provider.provider_type) {
        provider.remote_failure_streak++;
        if (provider.remote_failure_streak >= kRemoteFailThreshold) {
            provider.circuit_open_until_mono_ns = monotonicNowNs() + kRemoteCircuitOpenNs;
            provider.remote_failure_streak = 0;
        }
        throw ProviderServiceError("E-PROV-1803", "remote 调用失败");
    }
    provider.remote_failure_streak = 0;

    std::optional<nlohmann::json> hbox_output =
        tryHboxBridgeInvoke(lease.capability_id, request.input);

    const auto reserved = tryReservedExternalModel(lease.capability_id,
                                                   lease.provider_id,
                                                   request.input);
    nlohmann::json output =
        hbox_output ? *hbox_output
                    : defaultCapabilityOutput(lease.capability_id, request.input);
    if (reserved.reserved) {
        output["reserved_model"] = reserved.stub_output;
        output["model_id"] = reserved.model_id;
    }
    output["stamp"] = {{"monotonic_ns", monotonicNowNs()},
                       {"utc_ns", monotonicNowNs()},
                       {"quality", "SYNCED"}};
    output["confidence"] = 0.92;

    return {{"provider_id", lease.provider_id},
            {"capability_id", lease.capability_id},
            {"status", "SUCCEEDED"},
            {"output", std::move(output)}};
}

nlohmann::json ProviderManager::getBodyManifest(const std::string& body_id) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    const auto iter = m_bodies.find(body_id);
    if (iter == m_bodies.end()) {
        throw ProviderServiceError("E-PROV-0404", "Body Manifest 不存在");
    }
    return iter->second;
}

nlohmann::json ProviderManager::upsertBodyManifest(const nlohmann::json& manifest)
{
    if (!manifest.contains("body_id")) {
        throw ProviderServiceError("E-PROV-0500");
    }
    std::lock_guard<std::mutex> guard(m_mutex);
    const auto body_id = manifest["body_id"].get<std::string>();
    m_bodies[body_id] = manifest;
    m_hal.loadFromBodyManifest(manifest);
    return manifest;
}

std::vector<nlohmann::json> ProviderManager::listBodies() const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    std::vector<nlohmann::json> result;
    for (const auto& entry : m_bodies) {
        result.push_back(entry.second);
    }
    return result;
}

std::vector<hal::HalDevice> ProviderManager::listHalDevices(
    const std::optional<std::string>& body_id) const
{
    return m_hal.listDevices(body_id);
}

nlohmann::json ProviderManager::halRead(const std::string& device_id,
                                        const std::string& channel_id)
{
    const auto channel_value = m_hal.readChannel(device_id, channel_id);
    return {{"device_id", device_id},
            {"channel_id", channel_id},
            {"value", channel_value.value},
            {"monotonic_ns", channel_value.monotonic_ns}};
}

nlohmann::json ProviderManager::halWrite(const std::string& device_id,
                                         const std::string& channel_id,
                                         const nlohmann::json& value)
{
    m_hal.writeChannel(device_id, channel_id, value);
    return halRead(device_id, channel_id);
}

}  // namespace htwos::provider