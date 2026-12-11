/**
 * @file event_publish.hpp
 * @brief 向独立 M0 Event Bus 发布事件（HTWOS_EVENT_BUS_URL 未设置时无操作）
 */
#ifndef HTWOS_COMMON_EVENT_PUBLISH_HPP_H
#define HTWOS_COMMON_EVENT_PUBLISH_HPP_H

#include <cstdlib>
#include <string>

#include <httplib.h>
#include <nlohmann/json.hpp>

namespace htwos::common {

inline void publishBusEvent(const nlohmann::json& event)
{
    const char* base = std::getenv("HTWOS_EVENT_BUS_URL");
    if (!base || !*base) {
        return;
    }
    httplib::Client client(base);
    client.set_connection_timeout(2, 0);
    client.set_read_timeout(2, 0);
    const nlohmann::json body = {{"event", event}};
    client.Post("/v1/events/publish", body.dump(), "application/json");
}

inline void publishBusEvent(const std::string& event_type,
                            const std::string& entity_type,
                            const std::string& entity_id,
                            const std::string& trace_id,
                            const std::string& source_module,
                            const nlohmann::json& payload = nlohmann::json::object(),
                            const std::string& robot_id = {},
                            const std::string& task_id = {})
{
    nlohmann::json event = {{"event_type", event_type},
                            {"entity_type", entity_type},
                            {"entity_id", entity_id},
                            {"trace_id", trace_id},
                            {"source_module", source_module},
                            {"payload", payload}};
    if (!robot_id.empty()) {
        event["robot_id"] = robot_id;
    }
    if (!task_id.empty()) {
        event["task_id"] = task_id;
    }
    publishBusEvent(event);
}

}  // namespace htwos::common

#endif  // HTWOS_COMMON_EVENT_PUBLISH_HPP_H