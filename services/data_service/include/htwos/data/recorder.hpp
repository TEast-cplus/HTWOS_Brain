#ifndef HTWOS_DATA_RECORDER_HPP
#define HTWOS_DATA_RECORDER_HPP

#include <mutex>
#include <vector>

#include <nlohmann/json.hpp>

namespace htwos::data {

class EventRecorder {
public:
    void append(const nlohmann::json& event);

    std::vector<nlohmann::json> list(std::size_t limit) const;

private:
    mutable std::mutex m_mutex;
    std::vector<nlohmann::json> m_events;
};

}  // namespace htwos::data

#endif