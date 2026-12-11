/**
 * @file events.cpp
 * @brief EventBus：本地列表 + 可选独立 M0 进程发布
 */
#include "htwos/task_service/events.hpp"

#include <chrono>
#include <cstdlib>

#include <httplib.h>

#include "htwos/common/trace_log.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::traceLog;

namespace htwos::task_service {

namespace {

void publishRemote(const nlohmann::json& event)
{
    const char* base = std::getenv("HTWOS_EVENT_BUS_URL");
    if (!base || !*base) {
        return;
    }
    httplib::Client client(base);
    client.set_connection_timeout(2, 0);
    client.set_read_timeout(2, 0);
    nlohmann::json body = {{"event", event}};
    client.Post("/v1/events/publish", body.dump(), "application/json");
}

}  // namespace

nlohmann::json EventBus::emit(const std::string& event_type,
                              const std::string& robot_id,
                              const std::string& task_id,
                              const std::string& trace_id,
                              const nlohmann::json& payload)
{
    const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
    nlohmann::json event = {{"event_type", event_type},
                            {"entity_type", "TASK"},
                            {"entity_id", task_id},
                            {"robot_id", robot_id},
                            {"task_id", task_id},
                            {"trace_id", trace_id},
                            {"timestamp", now_ms},
                            {"occurred_at_ms", now_ms},
                            {"severity", "info"},
                            {"source_module", "task_service_cpp"},
                            {"payload", payload}};
    traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Entry, "推送 EventBus",
             {{"event_type", event_type},
              {"task_id", task_id},
              {"trace_id", trace_id},
              {"robot_id", robot_id},
              {"state", payload.value("state", "")},
              {"goal", payload.value("goal", "")}});
    std::lock_guard<std::mutex> guard(m_mutex);
    m_events.push_back(event);
    const nlohmann::json copy = m_events.back();
    publishRemote(copy);
    return m_events.back();
}

std::vector<nlohmann::json> EventBus::listForTask(
    const std::string& task_id) const
{
    std::lock_guard<std::mutex> guard(m_mutex);
    std::vector<nlohmann::json> filtered;
    for (const auto& event : m_events) {
        if (event.value("task_id", "") == task_id) {
            filtered.push_back(event);
        }
    }
    return filtered;
}

void EventBus::clear()
{
    std::lock_guard<std::mutex> guard(m_mutex);
    m_events.clear();
}

}  // namespace htwos::task_service