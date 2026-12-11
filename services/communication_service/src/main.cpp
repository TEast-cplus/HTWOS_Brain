/**
 * @brief P06 robot-communication MVP：ROS2/HAL 桥接状态占位
 */
#include <iostream>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "htwos/common/trace_file_sink.hpp"

int main(int argc, char** argv)
{
    htwos::common::initServiceFileLogging("communication_service_cpp");

    int port = 8093;
    for (int i = 1; i < argc; ++i) {
        if (std::string("--port") == argv[i] && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        }
    }
    httplib::Server server;
    server.Get("/v1/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(
            nlohmann::json{{"status", "ok"},
                           {"service", "robot-communication"},
                           {"process_id", "P06"},
                           {"contract", "communication@1.0.0"},
                           {"ros2_bridge", "stub"}}
                .dump(),
            "application/json");
    });
    server.Get("/v1/communication/links",
               [](const httplib::Request&, httplib::Response& res) {
                   res.set_content(
                       nlohmann::json{
                           {"links",
                            {{{"name", "ros2_dds"}, {"state", "stub"}},
                             {{"name", "hal_contract"}, {"state", "stub"}}}}}
                           .dump(),
                       "application/json");
               });
    std::cout << "robot-communication (P06) :" << port << std::endl;
    return server.listen("0.0.0.0", port) ? 0 : 1;
}