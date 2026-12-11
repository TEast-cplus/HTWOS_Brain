#include <iostream>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "htwos/common/trace_file_sink.hpp"
#include "htwos/data/recorder.hpp"

int main(int argc, char** argv)
{
    htwos::common::initServiceFileLogging("data_service_cpp");

    int port = 8097;
    for (int i = 1; i < argc; ++i) {
        if (std::string("--port") == argv[i] && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        }
    }
    htwos::data::EventRecorder recorder;
    httplib::Server server;

    server.Get("/v1/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(
            nlohmann::json{{"status", "ok"},
                           {"service", "robot-data"},
                           {"contract", "data@1.0.0"},
                           {"process_id", "P07"}}
                .dump(),
            "application/json");
    });

    server.Post("/v1/records/events",
                [&recorder](const httplib::Request& req, httplib::Response& res) {
                    recorder.append(nlohmann::json::parse(req.body));
                    res.status = 202;
                    res.set_content(nlohmann::json{{"success", true}}.dump(),
                                    "application/json");
                });

    server.Get("/v1/records/events",
               [&recorder](const httplib::Request& req, httplib::Response& res) {
                   const std::size_t limit =
                       req.has_param("limit")
                           ? static_cast<std::size_t>(
                                 std::stoul(req.get_param_value("limit")))
                           : 50;
                   nlohmann::json arr = nlohmann::json::array();
                   for (const auto& event : recorder.list(limit)) {
                       arr.push_back(event);
                   }
                   res.set_content(nlohmann::json{{"events", arr}}.dump(),
                                   "application/json");
               });

    std::cout << "robot-data (P07) :" << port << std::endl;
    return server.listen("0.0.0.0", port) ? 0 : 1;
}