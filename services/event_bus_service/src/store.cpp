#include "htwos/events/store.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace htwos::events {

namespace {

std::string eventPersistPath()
{
    if (const char* custom = std::getenv("HTWOS_EVENT_DATA_DIR")) {
        return std::string(custom) + "/events.jsonl";
    }
    if (const char* root = std::getenv("HTWOS_BRAIN_ROOT")) {
        return std::string(root) + "/data/event_bus/events.jsonl";
    }
    return {};
}

}  // namespace

EventStore::EventStore() : m_persist_path(eventPersistPath())
{
    loadPersisted();
}

void EventStore::loadPersisted()
{
    if (m_persist_path.empty() || !std::filesystem::exists(m_persist_path)) {
        return;
    }
    std::ifstream input(m_persist_path);
    if (!input) {
        return;
    }
    std::string line;
    while (std::getline(input, line)) {
        if (line.empty()) {
            continue;
        }
        nlohmann::json envelope =
            nlohmann::json::parse(line, nullptr, false);
        if (envelope.is_discarded() || !envelope.is_object()) {
            continue;
        }
        m_sequence = std::max(
            m_sequence, envelope.value("sequence", static_cast<std::uint64_t>(0)));
        m_events.push_back(std::move(envelope));
    }
}

void EventStore::appendPersisted(const nlohmann::json& envelope) const
{
    if (m_persist_path.empty()) {
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(
        std::filesystem::path(m_persist_path).parent_path(), ec);
    std::ofstream output(m_persist_path, std::ios::app);
    if (!output) {
        return;
    }
    output << envelope.dump() << '\n';
}

nlohmann::json EventStore::publish(nlohmann::json envelope)
{
    std::lock_guard lock(m_mutex);
    ++m_sequence;
    envelope["sequence"] = m_sequence;
    if (!envelope.contains("event_id")) {
        envelope["event_id"] = "evt-" + std::to_string(m_sequence);
    }
    if (!envelope.contains("occurred_at_ms")) {
        envelope["occurred_at_ms"] =
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::system_clock::now().time_since_epoch())
                .count();
    }
    m_events.push_back(envelope);
    appendPersisted(envelope);
    return {{"accepted", true},
            {"event_id", envelope["event_id"]},
            {"sequence", m_sequence}};
}

std::vector<nlohmann::json> EventStore::query(const std::string& task_id,
                                              const std::string& robot_id,
                                              const std::string& trace_id,
                                              std::uint64_t after_sequence,
                                              std::size_t limit) const
{
    std::lock_guard lock(m_mutex);
    std::vector<nlohmann::json> out;
    for (const auto& e : m_events) {
        if (e.value("sequence", 0ULL) <= after_sequence) {
            continue;
        }
        if (!task_id.empty() && e.value("task_id", "") != task_id) {
            continue;
        }
        if (!robot_id.empty() && e.value("robot_id", "") != robot_id) {
            continue;
        }
        if (!trace_id.empty() && e.value("trace_id", "") != trace_id) {
            continue;
        }
        out.push_back(e);
        if (out.size() >= limit) {
            break;
        }
    }
    return out;
}

nlohmann::json EventStore::executionChain(const std::string& trace_id,
                                          std::size_t limit) const
{
    const auto rows = query("", "", trace_id, 0, limit);
    bool has_skill = false;
    bool has_capability = false;
    bool has_provider = false;
    for (const auto& e : rows) {
        const auto type = e.value("event_type", "");
        if (type.rfind("skill.", 0) == 0) {
            has_skill = true;
        }
        if (type.rfind("capability.", 0) == 0) {
            has_capability = true;
        }
        if (type.rfind("provider.", 0) == 0) {
            has_provider = true;
        }
    }
    return {{"trace_id", trace_id},
            {"event_count", rows.size()},
            {"observability",
             {{"skill_runtime", has_skill},
              {"capability_runtime", has_capability},
              {"provider_manager", has_provider},
              {"chain_complete", has_skill && has_capability}}},
            {"events", rows}};
}

}  // namespace htwos::events