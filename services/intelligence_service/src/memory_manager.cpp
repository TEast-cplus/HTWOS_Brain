#include "htwos/intelligence/memory_manager.hpp"

#include <cstdlib>
#include <fstream>

#include <httplib.h>

namespace htwos::intelligence {

namespace {

std::string memoryServiceUrl()
{
    const char* url = std::getenv("HTWOS_MEMORY_SERVICE_URL");
    return (url && *url) ? std::string(url) : std::string{};
}

}  // namespace

MemoryManager::MemoryManager(std::filesystem::path memory_dir)
    : m_memory_dir(std::move(memory_dir))
{
    std::filesystem::create_directories(m_memory_dir);
}

nlohmann::json MemoryManager::retrieveRelevant(const std::string& robot_id,
                                               const std::string& goal_text) const
{
    const std::string remote = memoryServiceUrl();
    if (!remote.empty()) {
        httplib::Client client(remote);
        client.set_read_timeout(8, 0);
        nlohmann::json body = {{"robot_id", robot_id}, {"goal", goal_text}};
        const auto resp = client.Post("/v1/memory/retrieve", body.dump(),
                                      "application/json");
        if (resp && resp->status >= 200 && resp->status < 300) {
            nlohmann::json parsed =
                nlohmann::json::parse(resp->body, nullptr, false);
            if (!parsed.is_discarded()) {
                return parsed;
            }
        }
    }

    nlohmann::json hits = nlohmann::json::array();
    const auto path = m_memory_dir / (robot_id + ".json");
    if (!std::filesystem::is_regular_file(path)) {
        return {{"robot_id", robot_id}, {"entries", hits}, {"matched", 0}};
    }
    std::ifstream in(path);
    const auto store = nlohmann::json::parse(in, nullptr, false);
    if (!store.is_object() || !store.contains("entries")) {
        return {{"robot_id", robot_id}, {"entries", hits}, {"matched", 0}};
    }
    for (const auto& entry : store["entries"]) {
        const auto keywords = entry.value("keywords", std::string{});
        bool match = keywords.empty();
        if (!match) {
            for (const auto& token :
                 {"导航", "nav", "抓取", "grasp", "厨房", "杯", "桌"}) {
                if (goal_text.find(token) != std::string::npos &&
                    keywords.find(token) != std::string::npos) {
                    match = true;
                    break;
                }
            }
            if (!match && goal_text.size() > 4) {
                match = true;
            }
        }
        if (match) {
            hits.push_back(entry);
        }
    }
    return {{"robot_id", robot_id},
            {"entries", hits},
            {"matched", hits.size()},
            {"constraints_hint",
             store.value("default_constraints", nlohmann::json::object())}};
}

}  // namespace htwos::intelligence