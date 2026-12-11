#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace htwos::events {

class EventStore {
 public:
    EventStore();

    nlohmann::json publish(nlohmann::json envelope);
    std::vector<nlohmann::json> query(const std::string& task_id,
                                      const std::string& robot_id,
                                      const std::string& trace_id,
                                      std::uint64_t after_sequence,
                                      std::size_t limit) const;
    nlohmann::json executionChain(const std::string& trace_id,
                                  std::size_t limit) const;

 private:
    void loadPersisted();
    void appendPersisted(const nlohmann::json& envelope) const;

    mutable std::mutex m_mutex;
    std::uint64_t m_sequence{0};
    std::vector<nlohmann::json> m_events;
    std::string m_persist_path;
};

}  // namespace htwos::events