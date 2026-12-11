/**
 * @file runtime.hpp
 * @brief 技能实例调度与异步执行（契约 §2.3 管理面子集）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#ifndef HTWOS_SKILL_RUNTIME_HPP_H
#define HTWOS_SKILL_RUNTIME_HPP_H

#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "htwos/skill/capability_client.hpp"
#include "htwos/skill/registry.hpp"
#include "htwos/skill/skill_state.hpp"

namespace htwos::skill {

nlohmann::json makeStamp();

/** @brief POST .../instances 请求体 */
struct CreateInstanceRequest {
    std::string robot_id;
    std::string task_id;
    std::string trace_id;
    nlohmann::json input = nlohmann::json::object();
    std::string strategy;
    bool test_mode = false;
};

/** @brief 运行中的技能实例快照 */
struct SkillInstance {
    std::string instance_id;
    std::string skill_name;
    std::string robot_id;
    std::string task_id;
    std::string trace_id;
    SkillState state = SkillState::SELECTED;
    std::string strategy;
    double progress = 0.0;
    nlohmann::json input = nlohmann::json::object();
    nlohmann::json created_at;
    nlohmann::json updated_at;
    nlohmann::json failure = nullptr;
    std::optional<bool> postconditions_passed;
    bool teardown_called = false;
    std::vector<std::string> leases_held;

    void transition(SkillState target);
    nlohmann::json toResponse() const;
};

/**
 * @class SkillRuntime
 * @brief 实例 ID 分配、状态推进与 Teardown（AC-S-04）
 */
class SkillRuntime {
 public:
    explicit SkillRuntime(SkillRegistry& registry,
                          std::shared_ptr<ICapabilityClient> capability_client =
                              nullptr);

    const SkillInstance& createInstance(const std::string& skill_name,
                                        const CreateInstanceRequest& req);
    const SkillInstance& getInstance(const std::string& instance_id) const;
    const SkillInstance& cancelInstance(const std::string& instance_id);
    SkillInstance waitUntilTerminal(const std::string& instance_id,
                                    int timeout_ms = 2000) const;

    std::map<std::string, bool> capabilities_ready;

 private:
    void startInstanceAsync(std::shared_ptr<SkillInstance> inst,
                            const nlohmann::json& manifest,
                            CreateInstanceRequest req);
    void teardown(const std::shared_ptr<SkillInstance>& inst);
    void finalizeCancel(const std::shared_ptr<SkillInstance>& inst,
                        const nlohmann::json& manifest);

    void invokeRequiredCapabilities(const nlohmann::json& manifest,
                                    const std::shared_ptr<SkillInstance>& inst);

    SkillRegistry& m_registry;
    std::shared_ptr<ICapabilityClient> m_capability_client;
    mutable std::mutex m_mutex;
    std::map<std::string, std::shared_ptr<SkillInstance>> m_instances;
    std::map<std::string, int> m_seq;
};

}  // namespace htwos::skill

#endif  // HTWOS_SKILL_RUNTIME_HPP_H