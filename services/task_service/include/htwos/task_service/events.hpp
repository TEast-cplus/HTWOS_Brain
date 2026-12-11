/**
 * @file events.hpp
 * @brief Task 生命周期事件（对齐 §15.3 / §7.2，MVP 内存）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#ifndef HTWOS_TASK_SERVICE_EVENTS_HPP_H
#define HTWOS_TASK_SERVICE_EVENTS_HPP_H

#include <mutex>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace htwos::task_service {

/**
 * @class EventBus
 * @brief 任务可观测事件总线；生产环境对接 MQTT/Event Manager
 */
class EventBus {
 public:
    nlohmann::json emit(const std::string& event_type, const std::string& robot_id,
                        const std::string& task_id, const std::string& trace_id,
                        const nlohmann::json& payload = nlohmann::json::object());

    std::vector<nlohmann::json> listForTask(const std::string& task_id) const;
    void clear();

 private:
    mutable std::mutex m_mutex;
    std::vector<nlohmann::json> m_events;
};

}  // namespace htwos::task_service

#endif  // HTWOS_TASK_SERVICE_EVENTS_HPP_H