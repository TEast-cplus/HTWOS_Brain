#include "htwos/platform/http_server.hpp"

#include "htwos/platform/health_aggregator.hpp"
#include "htwos/platform/types.hpp"

namespace htwos::platform {

void registerRoutes(httplib::Server& server, ProcessRegistry& registry)
{
    server.Get("/v1/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(
            nlohmann::json{{"status", "ok"},
                           {"service", kServiceName},
                           {"version", kServiceVersion},
                           {"contract", kContractId},
                           {"process_id", "P09"}}
                .dump(),
            "application/json");
    });

    server.Get("/v1/processes", [&registry](const httplib::Request&,
                                            httplib::Response& res) {
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& manifest : registry.listManifests()) {
            arr.push_back({{"process_id", manifest.value("process_id", "")},
                           {"process_name", manifest.value("process_name", "")},
                           {"version", manifest.value("version", "")},
                           {"executable", manifest.value("executable", "")}});
        }
        res.set_content(nlohmann::json{{"processes", arr}}.dump(),
                        "application/json");
    });

    server.Get("/v1/processes/health/all",
               [&registry](const httplib::Request&, httplib::Response& res) {
                   res.set_content(probeAllProcesses(registry).dump(),
                                   "application/json");
               });

    server.Get(R"(/v1/processes/([^/]+))",
               [&registry](const httplib::Request& req, httplib::Response& res) {
                   const auto manifest = registry.findById(req.matches[1].str());
                   if (!manifest) {
                       res.status = 404;
                       res.set_content(
                           nlohmann::json{{"error", {{"code", "E-PLT-0404"}}}}
                               .dump(),
                           "application/json");
                       return;
                   }
                   res.set_content(manifest->dump(), "application/json");
               });

    server.Get("/v1/metrics/system",
               [](const httplib::Request&, httplib::Response& res) {
                   res.set_content(systemMetricsSnapshot().dump(),
                                   "application/json");
               });
}

}  // namespace htwos::platform