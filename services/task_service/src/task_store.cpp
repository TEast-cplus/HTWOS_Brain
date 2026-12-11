/**
 * @file task_store.cpp
 * @brief TaskStore 实现
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include "htwos/task_service/task_store.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "htwos/task_service/json_codec.hpp"
#include <nlohmann/json.hpp>

namespace htwos::task_service {

namespace {

std::string taskPersistDir()
{
    if (const char* custom = std::getenv("HTWOS_TASK_DATA_DIR")) {
        return custom;
    }
    if (const char* root = std::getenv("HTWOS_BRAIN_ROOT")) {
        return std::string(root) + "/data/task_service/tasks";
    }
    return {};
}

}  // namespace

std::optional<TaskRecord> TaskStore::findByIdempotency(
    const std::string& robot_id,
    const std::string& key) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    const auto iter = m_idempotency.find(robot_id + ":" + key);
    if (m_idempotency.end() == iter) {
        return std::nullopt;
    }
    const auto task_iter = m_tasks.find(iter->second);
    if (m_tasks.end() == task_iter) {
        return std::nullopt;
    }
    return task_iter->second;
}

void TaskStore::loadPersisted()
{
    const std::string dir = taskPersistDir();
    if (dir.empty() || !std::filesystem::exists(dir)) {
        return;
    }
    std::lock_guard<std::mutex> guard(m_mutex);
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".json") {
            continue;
        }
        std::ifstream input(entry.path());
        if (!input) {
            continue;
        }
        nlohmann::json body =
            nlohmann::json::parse(input, nullptr, false);
        if (body.is_discarded()) {
            continue;
        }
        const auto restored = taskFromContractJson(body);
        if (!restored || restored->task_id.empty()) {
            continue;
        }
        m_tasks[restored->task_id] = *restored;
    }
}

void TaskStore::persistTaskLocked(const TaskRecord& task)
{
    const std::string dir = taskPersistDir();
    if (dir.empty()) {
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const auto path = std::filesystem::path(dir) / (task.task_id + ".json");
    std::ofstream output(path);
    if (!output) {
        return;
    }
    output << taskToContractJson(task, true).dump(2);
}

TaskRecord TaskStore::insert(TaskRecord task)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    const std::string task_id = task.task_id;
    m_tasks[task_id] = std::move(task);
    persistTaskLocked(m_tasks.at(task_id));
    return m_tasks.at(task_id);
}

std::optional<TaskRecord> TaskStore::get(const std::string& task_id) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    const auto iter = m_tasks.find(task_id);
    if (m_tasks.end() == iter) {
        return std::nullopt;
    }
    return iter->second;
}

std::optional<TaskRecord> TaskStore::update(const TaskRecord& task)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    if (!m_tasks.contains(task.task_id)) {
        return std::nullopt;
    }
    m_tasks[task.task_id] = task;
    persistTaskLocked(m_tasks[task.task_id]);
    return m_tasks[task.task_id];
}

std::pair<std::vector<TaskRecord>, std::size_t> TaskStore::list(
    const std::optional<std::string>& robot_id,
    const std::optional<TaskState>& state,
    std::size_t limit,
    std::size_t offset) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    std::vector<TaskRecord> items;
    items.reserve(m_tasks.size());
    for (const auto& entry : m_tasks) {
        if (robot_id && entry.second.robot_id != *robot_id) {
            continue;
        }
        if (state && entry.second.state != *state) {
            continue;
        }
        items.push_back(entry.second);
    }
    std::sort(items.begin(), items.end(),
              [](const TaskRecord& left, const TaskRecord& right) {
                  return left.created_at.utc_ns > right.created_at.utc_ns;
              });
    const std::size_t total = items.size();
    if (offset >= total) {
        return {{}, total};
    }
    const std::size_t end_index = std::min(total, offset + limit);
    return {{items.begin() + static_cast<std::ptrdiff_t>(offset),
             items.begin() + static_cast<std::ptrdiff_t>(end_index)},
            total};
}

void TaskStore::bindIdempotency(const std::string& robot_id,
                                const std::string& key,
                                const std::string& task_id)
{
    std::lock_guard<std::mutex> guard(m_mutex);
    m_idempotency[robot_id + ":" + key] = task_id;
}

std::vector<std::string> TaskStore::applyDeadlineTimeouts()
{
    std::vector<std::string> timed_out_ids;
    const auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
    std::lock_guard<std::mutex> guard(m_mutex);
    for (auto& entry : m_tasks) {
        if (isTerminal(entry.second.state)) {
            continue;
        }
        const auto elapsed_ms =
            (now_ns - entry.second.created_at.utc_ns) / 1'000'000;
        if (elapsed_ms > entry.second.constraints.deadline_ms) {
            entry.second.state = TaskState::FAILED;
            entry.second.failure =
                FailureInfo{"TASK", "E-TASK-0402", "deadline exceeded"};
            entry.second.updated_at = nowStamp();
            persistTaskLocked(entry.second);
            timed_out_ids.push_back(entry.second.task_id);
        }
    }
    return timed_out_ids;
}

}  // namespace htwos::task_service