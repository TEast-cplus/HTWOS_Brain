#include "htwos/intelligence/context_manager.hpp"

#include <chrono>
#include <cstdlib>
#include <fstream>

#include <httplib.h>

namespace htwos::intelligence {

namespace {

std::string contextServiceUrl()
{
    const char* url = std::getenv("HTWOS_CONTEXT_SERVICE_URL");
    return (url && *url) ? std::string(url) : std::string{};
}

}  // namespace

ContextManager::ContextManager(std::filesystem::path store_dir)
    : m_store_dir(std::move(store_dir))
{
    std::filesystem::create_directories(m_store_dir);
}

nlohmann::json ContextManager::initializeContext(
    const std::string& task_id, const StartAgentRequest& request,
    const nlohmann::json& memory_slice)
{
    nlohmann::json ctx = {{"task_id", task_id},
                          {"robot_id", request.robot_id},
                          {"trace_id", request.trace_id},
                          {"input", request.input},
                          {"constraints", request.constraints},
                          {"memory", memory_slice},
                          {"initialized_at_utc_ms",
                           std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::system_clock::now().time_since_epoch())
                               .count()}};

    const std::string remote = contextServiceUrl();
    if (!remote.empty()) {
        httplib::Client client(remote);
        client.set_read_timeout(8, 0);
        const auto resp =
            client.Post("/v1/context/initialize", ctx.dump(), "application/json");
        if (resp && resp->status >= 200 && resp->status < 300) {
            nlohmann::json parsed =
                nlohmann::json::parse(resp->body, nullptr, false);
            if (!parsed.is_discarded() && parsed.contains("context")) {
                return parsed["context"];
            }
        }
    }

    const auto path = m_store_dir / (task_id + ".json");
    std::ofstream out(path);
    out << ctx.dump(2);
    return ctx;
}

void ContextManager::saveIntent(const std::string& task_id,
                                const nlohmann::json& intent)
{
    const std::string remote = contextServiceUrl();
    if (!remote.empty()) {
        httplib::Client client(remote);
        client.set_read_timeout(8, 0);
        nlohmann::json body = {{"intent", intent}};
        const auto resp = client.Put(
            ("/v1/context/" + task_id + "/intent").c_str(), body.dump(),
            "application/json");
        if (resp && resp->status >= 200 && resp->status < 300) {
            return;
        }
    }

    auto ctx = loadContext(task_id);
    ctx["intent"] = intent;
    const auto path = m_store_dir / (task_id + ".json");
    std::ofstream out(path);
    out << ctx.dump(2);
}

void ContextManager::savePlan(const std::string& task_id,
                              const nlohmann::json& task_graph)
{
    const std::string remote = contextServiceUrl();
    if (!remote.empty()) {
        httplib::Client client(remote);
        client.set_read_timeout(8, 0);
        nlohmann::json body = {{"task_graph", task_graph}};
        const auto resp = client.Put(
            ("/v1/context/" + task_id + "/plan").c_str(), body.dump(),
            "application/json");
        if (resp && resp->status >= 200 && resp->status < 300) {
            return;
        }
    }

    auto ctx = loadContext(task_id);
    ctx["task_graph"] = task_graph;
    ctx["plan_saved_at_utc_ms"] =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count();
    const auto path = m_store_dir / (task_id + ".json");
    std::ofstream out(path);
    out << ctx.dump(2);
}

nlohmann::json ContextManager::loadContext(const std::string& task_id) const
{
    const std::string remote = contextServiceUrl();
    if (!remote.empty()) {
        httplib::Client client(remote);
        client.set_read_timeout(8, 0);
        const auto resp =
            client.Get(("/v1/context/" + task_id).c_str());
        if (resp && resp->status == 200) {
            nlohmann::json parsed =
                nlohmann::json::parse(resp->body, nullptr, false);
            if (!parsed.is_discarded() && parsed.contains("context")) {
                return parsed["context"];
            }
        }
    }

    const auto path = m_store_dir / (task_id + ".json");
    if (!std::filesystem::is_regular_file(path)) {
        return nlohmann::json::object();
    }
    std::ifstream in(path);
    return nlohmann::json::parse(in, nullptr, false);
}

}  // namespace htwos::intelligence