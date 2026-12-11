#include "htwos/data/recorder.hpp"

namespace htwos::data {

void EventRecorder::append(const nlohmann::json& event)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_events.push_back(event);
}

std::vector<nlohmann::json> EventRecorder::list(std::size_t limit) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<nlohmann::json> out;
    const std::size_t start =
        m_events.size() > limit ? m_events.size() - limit : 0;
    for (std::size_t idx = start; idx < m_events.size(); ++idx) {
        out.push_back(m_events[idx]);
    }
    return out;
}

}  // namespace htwos::data