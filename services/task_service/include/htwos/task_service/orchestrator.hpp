/**
 * @file orchestrator.hpp
 * @brief PDF 主流程：System2 规划、Skill 执行、Control 安全校验
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.3
 */
#ifndef HTWOS_TASK_SERVICE_ORCHESTRATOR_HPP_H
#define HTWOS_TASK_SERVICE_ORCHESTRATOR_HPP_H

#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "htwos/task_service/types.hpp"

namespace htwos::task_service {

/** @brief 规划/逐步执行结果 */
struct OrchestratorError {
    std::string code;
    std::string detail;
    /** 失败所在步骤（便于契约与云端溯源） */
    std::string step_id;
    std::string skill_id;
    /** instantiate / poll / safety */
    std::string phase;
};

/**
 * @class ITaskOrchestrator
 * @brief stub：单测快速成功；http：对接 P02/P03/P08
 */
class ITaskOrchestrator {
 public:
    virtual ~ITaskOrchestrator() = default;

    virtual bool fetchPlan(const TaskRecord& task,
                           std::vector<TaskStep>& out_steps,
                           OrchestratorError& err) = 0;

    virtual bool executeSteps(TaskRecord& task, OrchestratorError& err) = 0;

    /** @brief 对应 AgentService.RequestReplan（M1 采纳新图前由编排器拉取） */
    virtual bool requestReplan(const TaskRecord& task,
                               const OrchestratorError& cause,
                               std::vector<TaskStep>& out_steps,
                               OrchestratorError& err) = 0;
};

/** @brief 无外部依赖，保持单测与 legacy MVP 行为 */
class StubTaskOrchestrator final : public ITaskOrchestrator {
 public:
    bool fetchPlan(const TaskRecord& task, std::vector<TaskStep>& out_steps,
                   OrchestratorError& err) override;

    bool executeSteps(TaskRecord& task, OrchestratorError& err) override;

    bool requestReplan(const TaskRecord& task, const OrchestratorError& cause,
                       std::vector<TaskStep>& out_steps,
                       OrchestratorError& err) override;
};

struct HttpOrchestratorConfig {
    std::string intelligence_base;
    std::string skill_base;
    std::string control_base;
    int plan_timeout_sec{10};
    int skill_poll_timeout_sec{60};
};

/** @brief 对齐《设计思路》端到端：Plan → Skill 实例 → Action Chunk 校验 */
class HttpTaskOrchestrator final : public ITaskOrchestrator {
 public:
    explicit HttpTaskOrchestrator(HttpOrchestratorConfig config);

    bool fetchPlan(const TaskRecord& task, std::vector<TaskStep>& out_steps,
                   OrchestratorError& err) override;

    bool executeSteps(TaskRecord& task, OrchestratorError& err) override;

    bool requestReplan(const TaskRecord& task, const OrchestratorError& cause,
                       std::vector<TaskStep>& out_steps,
                       OrchestratorError& err) override;

 private:
    HttpOrchestratorConfig m_config;
    std::unordered_map<std::string, std::string> m_task_to_agent;
};

std::string resolveSkillManifestName(const std::string& skill_id);

ITaskOrchestrator& defaultOrchestratorForProcess();

}  // namespace htwos::task_service

#endif  // HTWOS_TASK_SERVICE_ORCHESTRATOR_HPP_H