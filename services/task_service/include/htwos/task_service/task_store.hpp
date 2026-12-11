/**
 * @file task_store.hpp
 * @brief Task 记录内存存储与幂等索引
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#ifndef HTWOS_TASK_SERVICE_TASK_STORE_HPP_H
#define HTWOS_TASK_SERVICE_TASK_STORE_HPP_H

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include "htwos/task_service/types.hpp"

namespace htwos::task_service {

/**
 * @class TaskStore
 * @brief SVC-003 任务状态权威存储（首期进程内，无跨进程一致性）
 */
class TaskStore {
 public:
    std::optional<TaskRecord> findByIdempotency(const std::string& robot_id,
                                              const std::string& key) const;

    TaskRecord insert(TaskRecord task);
    std::optional<TaskRecord> get(const std::string& task_id) const;
    std::optional<TaskRecord> update(const TaskRecord& task);

    std::pair<std::vector<TaskRecord>, std::size_t> list(
        const std::optional<std::string>& robot_id,
        const std::optional<TaskState>& state,
        std::size_t limit,
        std::size_t offset) const;

    void bindIdempotency(const std::string& robot_id, const std::string& key,
                         const std::string& task_id);

    /** @return 因 deadline 转入 FAILED(E-TASK-0402) 的 task_id 列表 */
    std::vector<std::string> applyDeadlineTimeouts();

    /** 从 HTWOS_BRAIN_ROOT/data/task_service/tasks 加载历史任务 */
    void loadPersisted();

 private:
    void persistTaskLocked(const TaskRecord& task);
    mutable std::mutex m_mutex;
    std::unordered_map<std::string, TaskRecord> m_tasks;
    std::unordered_map<std::string, std::string> m_idempotency;
};

}  // namespace htwos::task_service

#endif  // HTWOS_TASK_SERVICE_TASK_STORE_HPP_H