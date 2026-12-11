/**
 * @file scheduler.hpp
 * @brief Task 状态机与单机器人互斥调度（§1.4）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#ifndef HTWOS_TASK_SERVICE_SCHEDULER_HPP_H
#define HTWOS_TASK_SERVICE_SCHEDULER_HPP_H

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>

#include "htwos/task_service/events.hpp"
#include "htwos/task_service/orchestrator.hpp"
#include "htwos/task_service/task_store.hpp"
#include "htwos/task_service/types.hpp"

namespace htwos::task_service {

/**
 * @class TaskScheduler
 * @brief 仅 Task Service 可写入 state；Agent 通过 attachPlan 注入 DAG
 */
class TaskScheduler {
 public:
    TaskScheduler(TaskStore& store, EventBus& events,
                  ITaskOrchestrator* orchestrator = nullptr);

    TaskRecord submit(const CreateTaskRequest& request, const std::string& trace_id,
                      const std::string& request_id);

    std::optional<TaskRecord> attachPlan(const std::string& task_id,
                                         const std::string& plan_id,
                                         const std::vector<TaskStep>& steps);

    std::optional<TaskRecord> cancel(const std::string& task_id,
                                     const std::optional<std::string>& reason);
    std::optional<TaskRecord> pause(const std::string& task_id);
    std::optional<TaskRecord> resume(const std::string& task_id);

    /** @brief L3 安全事件：仅 M1 迁态至 INTERRUPTED（设计思路 图05） */
    std::optional<TaskRecord> reportSafetyIncident(
        const std::string& task_id, const std::string& incident_ref,
        const std::string& reason);

 private:
    std::optional<std::string> validateSteps(const TaskRecord& task) const;
    bool transition(const std::string& task_id, TaskState next,
                    const std::optional<FailureInfo>& failure = std::nullopt);
    void fillLinks(TaskRecord& task);
    void emitState(const TaskRecord& task, const char* event_type);
    void advanceExecution(const std::string& task_id);
    void runExecutionChain(const std::string& task_id);
    void finishSuccess(const std::string& task_id);
    void finishFailure(const std::string& task_id,
                       const OrchestratorError& err);
    bool tryAutoPlan(const std::string& task_id);
    bool maybeReplan(const std::string& task_id,
                     const OrchestratorError& err);

    TaskStore& m_store;
    EventBus& m_events;
    ITaskOrchestrator& m_orchestrator;
    std::unordered_map<std::string, std::string> m_active_by_robot;
    std::unordered_map<std::string, std::int32_t> m_retry_remaining;
};

}  // namespace htwos::task_service

#endif  // HTWOS_TASK_SERVICE_SCHEDULER_HPP_H