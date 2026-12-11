/**
 * @file store.cpp
 * @brief CapabilityStore（§3.6 注册/发现/路由 + Invoke）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include "htwos/capability/store.hpp"

#include <nlohmann/json.hpp>
#include <set>
#include <stdexcept>

#include "htwos/capability/errors.hpp"
#include "htwos/capability/provider_bridge.hpp"
#include "htwos/capability/seed_data.hpp"
#include "htwos/capability/util.hpp"

#include "htwos/common/event_publish.hpp"
#include "htwos/common/trace_log.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::publishBusEvent;
using htwos::common::traceLog;

namespace htwos::capability {

CapabilityStore::CapabilityStore()
{
    seedDefaults();
}

void CapabilityStore::resetForTests()
{
    std::lock_guard<std::mutex> guard(m_mutex);
    m_capabilities.clear();
    m_invocations.clear();
    m_idempotency.clear();
    seedDefaults();
}

void CapabilityStore::seedDefaults()
{
    for (const auto& manifest : defaultCapabilityManifests()) {
        m_capabilities[manifest.capability_id] = manifest;
    }
}

int CapabilityStore::capabilityCount() const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    return static_cast<int>(m_capabilities.size());
}

int CapabilityStore::activeInvocationCount() const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    int active = 0;
    for (const auto& entry : m_invocations) {
        const InvocationRecord& record = entry.second;
        if (InvocationStatus::kPending == record.status ||
            InvocationStatus::kRunning == record.status) {
            ++active;
        }
    }
    return active;
}

std::vector<CapabilitySummary> CapabilityStore::listCapabilities(
    const std::optional<std::string>& domain,
    const std::optional<std::string>& provider_id,
    const std::optional<CapabilityStatus>& status,
    const std::optional<CallMode>& call_mode,
    const std::optional<QosClass>& qos_class, bool only_healthy,
    bool only_routable) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    std::vector<CapabilitySummary> items;
    for (const auto& entry : m_capabilities) {
        const CapabilityManifest& cap = entry.second;
        if (domain) {
            const std::string cap_domain =
                cap.capability_id.substr(0, cap.capability_id.find('.'));
            if (cap_domain != *domain) {
                continue;
            }
        }
        if (provider_id && cap.provider_id != *provider_id) {
            continue;
        }
        if (status && cap.status != *status) {
            continue;
        }
        if (call_mode && cap.call_mode != *call_mode) {
            continue;
        }
        if (qos_class && cap.qos_class != *qos_class) {
            continue;
        }
        if (only_healthy && !cap.health_ok) {
            continue;
        }
        if (only_routable && !cap.routable) {
            continue;
        }
        items.push_back(CapabilitySummary{
            cap.capability_id,
            cap.name,
            cap.contract_version,
            cap.version,
            cap.category,
            cap.call_mode,
            cap.qos_class,
            cap.status,
            cap.routable,
            cap.provider_id,
            cap.health_ok,
        });
    }
    return items;
}

std::optional<CapabilityManifest>
CapabilityStore::getCapability(const std::string& capability_id) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    const auto iterator = m_capabilities.find(capability_id);
    if (m_capabilities.end() == iterator) {
        return std::nullopt;
    }
    return iterator->second;
}

CapabilityManifest
CapabilityStore::registerCapability(const CapabilityManifest& manifest)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    CapabilityManifest copy = manifest;
    copy.contract_version_major = parseContractMajor(copy.contract_version);
    copy.updated_at_iso = iso8601UtcNow();
    if (copy.contract_version_major != kContractMajor) {
        copy.routable = false;
        copy.route_block_code = "E-CAP-1001";
        copy.route_block_reason = "契约 major 与平台不兼容";
    }
    m_capabilities[copy.capability_id] = copy;
    return copy;
}

CapabilityManifest
CapabilityStore::updateHealth(const std::string& capability_id,
                              const UpdateHealthRequest& request)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    auto iterator = m_capabilities.find(capability_id);
    if (m_capabilities.end() == iterator) {
        throw std::runtime_error("capability_not_found");
    }
    CapabilityManifest& cap = iterator->second;
    cap.health_ok = request.health_ok;
    if (request.status) {
        cap.status = *request.status;
    } else if (!request.health_ok) {
        cap.status = CapabilityStatus::kDegraded;
    } else if (CapabilityStatus::kDegraded == cap.status &&
               request.health_ok) {
        cap.status = CapabilityStatus::kActive;
    }
    cap.updated_at_iso = iso8601UtcNow();
    return cap;
}

RouteResult CapabilityStore::route(const std::string& capability_id,
                                   const RouteRequest& request) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    const auto iterator = m_capabilities.find(capability_id);
    if (m_capabilities.end() == iterator) {
        RouteResult blocked;
        blocked.block_code = "E-CAP-0404";
        blocked.block_detail = "能力不存在";
        return blocked;
    }
    return routeCapability(iterator->second, request);
}

void CapabilityStore::validateInput(const CapabilityManifest& manifest,
                                    const std::string& input_json) const
{
    const auto input = nlohmann::json::parse(input_json);
    if (!input.is_object()) {
        throw std::invalid_argument("missing_required_field:input");
    }
    const auto schema = nlohmann::json::parse(manifest.input_schema_json);
    const auto required = schema.value("required", nlohmann::json::array());
    for (const auto& key : required) {
        if (!input.contains(key.get<std::string>())) {
            throw std::invalid_argument("missing_required_field:" +
                                        key.get<std::string>());
        }
    }
}

void CapabilityStore::validateFrames(const CapabilityManifest& manifest,
                                     const std::string& input_json) const
{
    if (manifest.input_frames.empty()) {
        return;
    }
    const auto input = nlohmann::json::parse(input_json);
    if (!input.contains("frame_id")) {
        throw std::invalid_argument("frame_id_required");
    }
    const std::string frame = input["frame_id"].get<std::string>();
    bool allowed = false;
    for (const auto& need : manifest.input_frames) {
        if (need == frame) {
            allowed = true;
            break;
        }
    }
    if (!allowed) {
        throw std::invalid_argument("frame_not_allowed");
    }
}

std::string CapabilityStore::mockOutput(const CapabilityManifest& manifest,
                                        const std::string& input_json) const
{
    (void)input_json;
    if ("localization.get_pose" == manifest.capability_id) {
        return R"({"pose":{"x":0,"y":0,"theta":0},"frame_id":"map"})";
    }
    if ("navigation.goto" == manifest.capability_id) {
        return R"({"arrived":true})";
    }
    if ("gripper.set" == manifest.capability_id) {
        return R"({"width_m":0.04,"grasped":true})";
    }
    if ("vision.object_detection" == manifest.capability_id ||
        "vision.target_recognition" == manifest.capability_id) {
        return R"({"object_ref":"obj-001","detections":[{"label":"cup","score":0.9}]})";
    }
    if ("manipulation.plan_grasp" == manifest.capability_id) {
        return R"({"grasp_pose":{"x":0.4,"y":0,"z":0.2}})";
    }
    if ("manipulation.plan_place" == manifest.capability_id) {
        return R"({"place_pose":{"x":0.5,"y":0.1,"z":0.25},"released":true})";
    }
    if ("motion.execute_trajectory" == manifest.capability_id) {
        return R"({"trajectory_id":"traj-mock","accepted":true})";
    }
    if ("policy.vla_infer" == manifest.capability_id) {
        return R"({"policy_ok":true,"reserved":"vla"})";
    }
    if ("cognition.vlm_infer" == manifest.capability_id ||
        "cognition.scene_vlm" == manifest.capability_id) {
        return R"({"target_identified":true,"reserved":"vlm"})";
    }
    return R"({"ok":true})";
}

std::vector<std::string>
CapabilityStore::permissionsForCaller(const std::string& caller_id)
{
    if ("skill.executor" == caller_id || "planner.executor" == caller_id) {
        return {"sensor.read",        "vision.execute",    "speech.execute",
                "navigation.execute", "manipulation.plan", "arm.lease",
                "model.vla",          "gripper.execute",   "world.read"};
    }
    if ("speech.only" == caller_id) {
        return {"speech.execute"};
    }
    return {};
}

std::pair<std::optional<InvocationRecord>, std::optional<StoreErrorInfo>>
CapabilityStore::invoke(const std::string& capability_id,
                        const InvokeRequest& request)
{
    RouteRequest route_request;
    route_request.caller_id = request.caller_id.empty() ? "skill.executor"
                                                        : request.caller_id;
    route_request.skill_instance_id =
        request.skill_instance_id.value_or(route_request.caller_id);
    route_request.execution_env = request.execution_env;
    route_request.caller_permissions =
        permissionsForCaller(request.caller_id);

    RouteResult routed;
    {
        std::lock_guard<std::mutex> guard(m_mutex);
        const auto cap_it = m_capabilities.find(capability_id);
        if (m_capabilities.end() == cap_it) {
            return {std::nullopt,
                    StoreErrorInfo{StoreError::kCapabilityNotFound,
                                   "capability not found", "E-CAP-0404"}};
        }
        routed = routeCapability(cap_it->second, route_request);
        if (!routed.routable) {
            return {
                std::nullopt,
                StoreErrorInfo{StoreError::kNotRoutable,
                               routed.block_detail.value_or("not routable"),
                               routed.block_code.value_or("E-CAP-1003")}};
        }

        if (request.idempotency_key) {
            const auto idem_it = m_idempotency.find(*request.idempotency_key);
            if (m_idempotency.end() != idem_it) {
                const auto inv_it = m_invocations.find(idem_it->second);
                if (m_invocations.end() != inv_it) {
                    return {inv_it->second, std::nullopt};
                }
            }
        }

        const CapabilityManifest& manifest = cap_it->second;
        try {
            validateInput(manifest, request.input_json);
            validateFrames(manifest, request.input_json);
        } catch (const std::invalid_argument& exception) {
            const std::string message = exception.what();
            StoreError code = StoreError::kInvalidInput;
            std::string cap_code = "E-CAP-1002";
            if (message.find("frame") != std::string::npos) {
                code = StoreError::kFrameRequirement;
                cap_code = "E-CAP-1005";
            }
            return {std::nullopt, StoreErrorInfo{code, message, cap_code}};
        }

        InvocationRecord record;
        record.invocation_id = generateUuidV4();
        record.capability_id = capability_id;
        record.provider_id =
            routed.provider_id.value_or(manifest.provider_id);
        record.status = InvocationStatus::kSucceeded;
        record.capability_level =
            (CapabilityStatus::kDegraded == manifest.status)
                ? CapabilityLevel::kDegraded
                : CapabilityLevel::kFull;
        if (CapabilityLevel::kDegraded == record.capability_level) {
            record.degraded_reason = "provider_degraded";
        }
        const std::string skill_inst =
            request.skill_instance_id.value_or(request.caller_id);
        record.caller_id = skill_inst;
        record.task_id = request.task_id;
        record.trace_id = request.trace_id;
        record.input_json = request.input_json;
        record.created_at_iso = iso8601UtcNow();
        record.completed_at_iso = record.created_at_iso;

        nlohmann::json input_obj =
            nlohmann::json::parse(request.input_json, nullptr, false);
        if (input_obj.is_discarded()) {
            input_obj = nlohmann::json::object();
        }

        const std::string trace =
            request.trace_id ? *request.trace_id : std::string{};
        const std::string robot_id =
            input_obj.value("robot_id", std::string{});

        traceLog(LogLevel::Info, "P04能力", ChainPhase::Capability,
                 "InvokeCapability",
                 {{"trace_id", trace},
                  {"task_id", request.task_id ? *request.task_id : std::string{}},
                  {"capability_id", capability_id},
                  {"caller_id", skill_inst},
                  {"skill", input_obj.value("skill", std::string{})},
                  {"provider_id", record.provider_id}});

        publishBusEvent(
            "capability.invoke.started", "CAPABILITY", record.invocation_id,
            trace, "capability_service_cpp",
            {{"capability_id", capability_id},
             {"provider_id", record.provider_id},
             {"skill_instance_id", skill_inst},
             {"invocation_id", record.invocation_id}},
            robot_id, request.task_id ? *request.task_id : std::string{});

        bool provider_output = false;
        const auto provider_out = tryInvokeProvider(
            record.provider_id, capability_id, skill_inst, input_obj);
        if (provider_out.attempted && provider_out.ok) {
            provider_output = true;
            record.output_json = provider_out.output.dump();
            publishBusEvent(
                "provider.invoke.completed", "PROVIDER", record.provider_id, trace,
                "capability_service_cpp",
                {{"capability_id", capability_id},
                 {"invocation_id", record.invocation_id},
                 {"status", provider_out.output.value("status", "SUCCEEDED")}},
                robot_id);
        } else if (provider_out.attempted && !provider_out.ok) {
            record.capability_level = CapabilityLevel::kDegraded;
            record.degraded_reason = "provider_invoke_failed";
            publishBusEvent(
                "provider.invoke.failed", "PROVIDER", record.provider_id, trace,
                "capability_service_cpp",
                {{"capability_id", capability_id},
                 {"error_code", provider_out.error_code}},
                robot_id);
        }
        if (!provider_output && InvocationStatus::kSucceeded == record.status) {
            record.output_json = mockOutput(manifest, request.input_json);
        }

        if (request.deadline_ms && 0 == *request.deadline_ms) {
            record.status = InvocationStatus::kFailed;
            record.output_json = std::nullopt;
            record.error_code = "E-CAP-1006";
            record.error_message = "QoS deadline 违约";
        }

        if (CallMode::kAsyncHandle == manifest.call_mode &&
            InvocationStatus::kSucceeded == record.status) {
            record.status = InvocationStatus::kRunning;
        }

        publishBusEvent(
            InvocationStatus::kSucceeded == record.status
                ? "capability.invoke.completed"
                : "capability.invoke.failed",
            "CAPABILITY", record.invocation_id, trace, "capability_service_cpp",
            {{"capability_id", capability_id},
             {"provider_id", record.provider_id},
             {"invocation_id", record.invocation_id},
             {"status", toString(record.status)},
             {"provider_bound", provider_out.attempted}},
            robot_id, request.task_id ? *request.task_id : std::string{});

        m_invocations[record.invocation_id] = record;
        if (request.idempotency_key) {
            m_idempotency[*request.idempotency_key] = record.invocation_id;
        }
        return {record, std::nullopt};
    }
}

std::optional<InvocationRecord>
CapabilityStore::getInvocation(const std::string& invocation_id) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    const auto iterator = m_invocations.find(invocation_id);
    if (m_invocations.end() == iterator) {
        return std::nullopt;
    }
    return iterator->second;
}

std::vector<InvocationRecord> CapabilityStore::listInvocations(
    const std::optional<std::string>& trace_id,
    const std::optional<std::string>& caller_id, std::size_t limit) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    std::vector<InvocationRecord> rows;
    for (const auto& entry : m_invocations) {
        if (trace_id &&
            entry.second.trace_id.value_or("") != *trace_id) {
            continue;
        }
        if (caller_id && entry.second.caller_id != *caller_id) {
            continue;
        }
        rows.push_back(entry.second);
        if (rows.size() >= limit) {
            break;
        }
    }
    return rows;
}

std::pair<std::optional<InvocationRecord>, std::optional<StoreErrorInfo>>
CapabilityStore::cancelInvocation(const std::string& invocation_id)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    auto iterator = m_invocations.find(invocation_id);
    if (m_invocations.end() == iterator) {
        return {std::nullopt,
                StoreErrorInfo{StoreError::kInvocationNotFound,
                               "invocation not found", "E-CAP-0404"}};
    }
    InvocationRecord& record = iterator->second;
    if (InvocationStatus::kSucceeded == record.status ||
        InvocationStatus::kFailed == record.status ||
        InvocationStatus::kCancelled == record.status) {
        return {record, std::nullopt};
    }
    record.status = InvocationStatus::kCancelled;
    record.completed_at_iso = iso8601UtcNow();
    record.error_code = "CANCELLED";
    record.error_message = "cancelled by caller";
    return {record, std::nullopt};
}

} // namespace htwos::capability