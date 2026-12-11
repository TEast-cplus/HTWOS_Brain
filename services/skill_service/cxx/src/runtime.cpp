/**
 * @file runtime.cpp
 * @brief 技能实例异步执行与 Teardown
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#include "htwos/skill/runtime.hpp"

#include <chrono>
#include <iomanip>
#include <random>
#include <sstream>
#include <thread>

#include "htwos/common/event_publish.hpp"
#include "htwos/common/trace_log.hpp"
#include "htwos/skill/capability_client.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::clipLogText;
using htwos::common::traceLog;
#include "htwos/skill/errors.hpp"

namespace htwos::skill {

namespace {

constexpr int kPrepareSleepCapMs = 10;

std::string randomTraceId()
{
    static thread_local std::mt19937 rng{std::random_device{}()};
    std::uniform_int_distribution<int> dist(0, 15);
    std::ostringstream oss;
    oss << "trace-";
    for (int i = 0; i < 8; ++i) {
        oss << std::hex << dist(rng);
    }
    return oss.str();
}

}  // namespace

void SkillInstance::transition(SkillState target)
{
    assertTransition(state, target);
    state = target;
    updated_at = makeStamp();
}

nlohmann::json SkillInstance::toResponse() const
{
    nlohmann::json body = {{"instance_id", instance_id},
                           {"skill_name", skill_name},
                           {"state", std::string(toString(state))},
                           {"robot_id", robot_id},
                           {"trace_id", trace_id},
                           {"progress", progress},
                           {"created_at", created_at},
                           {"updated_at", updated_at},
                           {"teardown_called", teardown_called}};
    if (!strategy.empty()) {
        body["strategy"] = strategy;
    } else {
        body["strategy"] = nullptr;
    }
    body["failure"] = failure;
    if (postconditions_passed.has_value()) {
        body["postconditions_passed"] = *postconditions_passed;
    } else {
        body["postconditions_passed"] = nullptr;
    }
    if (!isTerminal(state)) {
        body["links"] = {
            {"status", "/v1/skills/instances/" + instance_id},
            {"cancel", "/v1/skills/instances/" + instance_id + "/cancel"}};
    } else {
        body["links"] = nullptr;
    }
    return body;
}

SkillRuntime::SkillRuntime(SkillRegistry& registry,
                           std::shared_ptr<ICapabilityClient> capability_client)
    : m_registry(registry),
      m_capability_client(std::move(capability_client))
{
    if (!m_capability_client) {
        m_capability_client = std::make_shared<NullCapabilityClient>();
    }
    capabilities_ready["policy.vla_infer"] = true;
    capabilities_ready["smolvla_rknn"] = true;
}

void SkillRuntime::invokeRequiredCapabilities(
    const nlohmann::json& manifest, const std::shared_ptr<SkillInstance>& inst)
{
    if (!m_capability_client->enabled()) {
        return;
    }
    if (!manifest.contains("required_capabilities") ||
        !manifest["required_capabilities"].is_array()) {
        return;
    }
    for (const auto& cap : manifest["required_capabilities"]) {
        if (cap.value("optional", false)) {
            continue;
        }
        const std::string capability_id = cap.value("capability_id", "");
        if (capability_id.empty()) {
            continue;
        }
        nlohmann::json input = {{"robot_id", inst->robot_id},
                                {"skill", inst->skill_name},
                                {"instance_id", inst->instance_id},
                                {"trace_id", inst->trace_id}};
        if (!inst->task_id.empty()) {
            input["task_id"] = inst->task_id;
        }
        const auto result = m_capability_client->invoke(
            capability_id, inst->instance_id, input);
        if (result.ok) {
            traceLog(LogLevel::Info, "P03技能", ChainPhase::Capability,
                     "Capability 调用成功",
                     {{"trace_id", inst->trace_id},
                      {"task_id", inst->task_id},
                      {"instance_id", inst->instance_id},
                      {"skill_name", inst->skill_name},
                      {"capability_id", capability_id},
                      {"provider_id", result.provider_id},
                      {"invocation_id", result.invocation_id}});
            htwos::common::publishBusEvent(
                "skill.capability.invoked", "SKILL", inst->instance_id,
                inst->trace_id, "skill_service",
                {{"skill_name", inst->skill_name},
                 {"capability_id", capability_id},
                 {"provider_id", result.provider_id},
                 {"invocation_id", result.invocation_id}},
                inst->robot_id, inst->task_id);
        }
        if (!result.ok) {
            traceLog(LogLevel::Warn, "P03技能", ChainPhase::Fail,
                     "Capability 调用失败",
                     {{"trace_id", inst->trace_id},
                      {"task_id", inst->task_id},
                      {"instance_id", inst->instance_id},
                      {"skill_name", inst->skill_name},
                      {"capability_id", capability_id},
                      {"error_code", result.error_code}});
            std::string detail = result.detail.empty() ? "Capability 调用失败"
                                                       : result.detail;
            if (!result.error_code.empty()) {
                detail += " (" + result.error_code + ")";
            }
            throw SkillServiceError("E-SKILL-0522", detail);
        }
    }
}

nlohmann::json makeStamp()
{
    using clock = std::chrono::system_clock;
    const auto now = clock::now();
    const auto utc_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                            now.time_since_epoch())
                            .count();
    const auto mono_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                             std::chrono::steady_clock::now().time_since_epoch())
                             .count();
    return {{"monotonic_ns", mono_ns},
            {"utc_ns", utc_ns},
            {"quality", "Synced"}};
}

const SkillInstance& SkillRuntime::createInstance(
    const std::string& skill_name, const CreateInstanceRequest& req)
{
    const auto& manifest = m_registry.getManifest(skill_name);
    m_registry.validateInput(skill_name, req.input);
    const nlohmann::json pre =
        req.input.contains("_preconditions") ? req.input["_preconditions"]
                                             : nlohmann::json::object();
    m_registry.checkPreconditions(skill_name, pre);

    std::shared_ptr<SkillInstance> inst;
    {
        std::lock_guard lock(m_mutex);
        const int seq = ++m_seq[skill_name];
        std::ostringstream id_stream;
        id_stream << "sk-" << skill_name << "-" << std::setw(4)
                  << std::setfill('0') << seq;
        inst = std::make_shared<SkillInstance>();
        inst->instance_id = id_stream.str();
        inst->skill_name = skill_name;
        inst->robot_id = req.robot_id;
        inst->task_id = req.task_id;
        inst->trace_id =
            req.trace_id.empty() ? randomTraceId() : req.trace_id;
        inst->input = req.input;
        inst->created_at = makeStamp();
        inst->updated_at = inst->created_at;
        inst->transition(SkillState::VALIDATING);
        inst->transition(SkillState::READY);
        inst->transition(SkillState::SCHEDULED);
        m_instances[inst->instance_id] = inst;
    }

    const std::string goal_snip = req.input.contains("_task_goal") &&
                                          req.input["_task_goal"].is_string()
                                      ? req.input["_task_goal"].get<std::string>()
                                      : std::string{};
    traceLog(LogLevel::Info, "P03技能", ChainPhase::Entry,
             "创建技能实例（绑定任务）",
             {{"trace_id", inst->trace_id},
              {"task_id", inst->task_id},
              {"robot_id", inst->robot_id},
              {"skill_name", inst->skill_name},
              {"instance_id", inst->instance_id},
              {"task_goal", clipLogText(goal_snip, 160)}});
    htwos::common::publishBusEvent(
        "skill.accepted", "SKILL", inst->instance_id, inst->trace_id,
        "skill_service",
        {{"skill_name", inst->skill_name},
         {"state", "SCHEDULED"},
         {"task_id", inst->task_id},
         {"task_goal", clipLogText(goal_snip, 120)}},
        inst->robot_id, inst->task_id);

    startInstanceAsync(inst, manifest, req);
    return getInstance(inst->instance_id);
}

void SkillRuntime::startInstanceAsync(std::shared_ptr<SkillInstance> inst,
                                      const nlohmann::json& manifest,
                                      CreateInstanceRequest req)
{
    std::thread([this, inst, manifest, req]() {
        try {
            inst->transition(SkillState::STARTING);
            inst->leases_held = {"lease-" + inst->instance_id};
            const int prepare_ms = manifest["timeouts"].value("prepare_ms", 10);
            const int sleep_ms =
                std::min(prepare_ms, kPrepareSleepCapMs);
            std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
            inst->strategy = m_registry.pickStrategy(
                inst->skill_name, req.strategy, capabilities_ready);
            inst->transition(SkillState::RUNNING);
            htwos::common::publishBusEvent(
                "skill.started", "SKILL", inst->instance_id, inst->trace_id,
                "skill_service",
                {{"skill_name", inst->skill_name}, {"state", "RUNNING"}},
                inst->robot_id);
            invokeRequiredCapabilities(manifest, inst);

            const auto& hooks = manifest["test_hooks"];
            if (hooks.value("simulate_capability_unavailable", false)) {
                throw SkillServiceError("E-SKILL-0503", "mock 能力不可用");
            }
            if (hooks.value("simulate_safety_reject", false)) {
                throw SkillServiceError("E-SKILL-0510", "mock 安全拒绝");
            }

            const int ticks = hooks.value("progress_ticks", 3);
            for (int i = 0; i < ticks; ++i) {
                if (SkillState::CANCELING == inst->state) {
                    break;
                }
                inst->progress = static_cast<double>(i + 1) / ticks;
                inst->updated_at = makeStamp();
                htwos::common::publishBusEvent(
                    "skill.progress", "SKILL", inst->instance_id,
                    inst->trace_id, "skill_service",
                    {{"skill_name", inst->skill_name},
                     {"progress", inst->progress}},
                    inst->robot_id);
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }

            if (SkillState::CANCELING == inst->state) {
                finalizeCancel(inst, manifest);
                teardown(inst);
                return;
            }

            nlohmann::json post = req.input.contains("_postconditions")
                                      ? req.input["_postconditions"]
                                      : nlohmann::json::object();
            if (hooks.value("force_postcondition_fail", false)) {
                post = nlohmann::json::object();
            }
            const bool passed =
                m_registry.verifyPostconditions(inst->skill_name, post);
            inst->postconditions_passed = passed;
            if (passed) {
                inst->transition(SkillState::SUCCEEDED);
                traceLog(LogLevel::Info, "P03技能", ChainPhase::Exit,
                         "技能实例执行成功",
                         {{"instance_id", inst->instance_id},
                          {"skill_name", inst->skill_name},
                          {"trace_id", inst->trace_id}});
                htwos::common::publishBusEvent(
                    "skill.completed", "SKILL", inst->instance_id,
                    inst->trace_id, "skill_service",
                    {{"skill_name", inst->skill_name}, {"state", "SUCCEEDED"}},
                    inst->robot_id);
            } else {
                inst->failure = {{"code", "E-SKILL-0508"},
                                 {"detail", "后置条件验证失败"}};
                inst->transition(SkillState::FAILED);
            }
        } catch (const SkillServiceError& exc) {
            inst->failure = exc.toBody()["error"];
            if (SkillState::CANCELING != inst->state &&
                SkillState::CANCELED != inst->state) {
                try {
                    inst->transition(SkillState::FAILED);
                } catch (...) {
                    inst->state = SkillState::FAILED;
                    inst->updated_at = makeStamp();
                }
            }
        }
        teardown(inst);
    }).detach();
}

void SkillRuntime::teardown(const std::shared_ptr<SkillInstance>& inst)
{
    inst->leases_held.clear();
    inst->teardown_called = true;
    inst->updated_at = makeStamp();
}

void SkillRuntime::finalizeCancel(const std::shared_ptr<SkillInstance>& inst,
                                  const nlohmann::json& manifest)
{
    std::string mode = "after_chunk";
    if (manifest.contains("cancellation") &&
        manifest["cancellation"].contains("mode")) {
        mode = manifest["cancellation"]["mode"].get<std::string>();
    }
    if ("blocked" == mode && inst->progress > 0.0) {
        inst->failure = {{"code", "E-SKILL-0511"},
                         {"detail", "取消清理失败"}};
        inst->transition(SkillState::FAILED);
    } else {
        inst->transition(SkillState::CANCELED);
    }
}

const SkillInstance& SkillRuntime::getInstance(
    const std::string& instance_id) const
{
    std::lock_guard lock(m_mutex);
    const auto iter = m_instances.find(instance_id);
    if (m_instances.end() == iter) {
        throw SkillServiceError("E-SKILL-0404",
                                "实例 " + instance_id + " 不存在");
    }
    return *iter->second;
}

const SkillInstance& SkillRuntime::cancelInstance(
    const std::string& instance_id)
{
    std::shared_ptr<SkillInstance> inst;
    nlohmann::json manifest;
    {
        std::lock_guard lock(m_mutex);
        const auto iter = m_instances.find(instance_id);
        if (m_instances.end() == iter) {
            throw SkillServiceError("E-SKILL-0404",
                                    "实例 " + instance_id + " 不存在");
        }
        inst = iter->second;
        manifest = m_registry.getManifest(inst->skill_name);
    }
    if (isTerminal(inst->state)) {
        throw SkillServiceError(
            "E-SKILL-0420",
            std::string("终态 ") + std::string(toString(inst->state)) +
                " 不可取消");
    }
    if (SkillState::RUNNING == inst->state) {
        inst->transition(SkillState::CANCELING);
    } else if (SkillState::SCHEDULED == inst->state ||
               SkillState::STARTING == inst->state ||
               SkillState::READY == inst->state) {
        inst->transition(SkillState::CANCELING);
        finalizeCancel(inst, manifest);
        teardown(inst);
    }
    return *inst;
}

SkillInstance SkillRuntime::waitUntilTerminal(const std::string& instance_id,
                                              int timeout_ms) const
{
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(timeout_ms);
    while (std::chrono::steady_clock::now() < deadline) {
        const auto& inst = getInstance(instance_id);
        if (isTerminal(inst.state)) {
            return inst;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return getInstance(instance_id);
}

}  // namespace htwos::skill