#include "htwos/platform/health_aggregator.hpp"

#include <chrono>
#include <httplib.h>

namespace htwos::platform {

namespace {

std::string healthUrlFromManifest(const nlohmann::json& manifest)
{
    if (!manifest.contains("health_check")) {
        return {};
    }
    return manifest["health_check"].value("url", "");
}

}  // namespace

nlohmann::json probeAllProcesses(const ProcessRegistry& registry)
{
    nlohmann::json processes = nlohmann::json::array();
    for (const auto& manifest : registry.listManifests()) {
        const std::string process_id = manifest.value("process_id", "");
        const std::string health_url = healthUrlFromManifest(manifest);
        nlohmann::json row = {{"process_id", process_id},
                              {"process_name", manifest.value("process_name", "")},
                              {"health_url", health_url}};
        if (health_url.empty()) {
            row["status"] = "unknown";
        } else {
            std::string base_url = health_url;
            std::string path = "/v1/health";
            const auto scheme_pos = health_url.find("://");
            if (scheme_pos != std::string::npos) {
                const auto path_pos = health_url.find('/', scheme_pos + 3);
                if (path_pos != std::string::npos) {
                    base_url = health_url.substr(0, path_pos);
                    path = health_url.substr(path_pos);
                }
            }
            httplib::Client client(base_url);
            client.set_connection_timeout(2, 0);
            client.set_read_timeout(2, 0);
            const auto result = client.Get(path.c_str());
            row["status"] = result ? "reachable" : "unreachable";
            row["http_ok"] = result && result->status == 200;
        }
        processes.push_back(row);
    }
    return {{"processes", processes},
            {"checked_at_unix_ms",
             std::chrono::duration_cast<std::chrono::milliseconds>(
                 std::chrono::system_clock::now().time_since_epoch())
                 .count()}};
}

nlohmann::json systemMetricsSnapshot()
{
    return {{"cpu_percent", nullptr},
            {"memory_rss_mb", nullptr},
            {"note", "PERF-001 MVP: integrate OS collector on target board"}};
}

}  // namespace htwos::platform