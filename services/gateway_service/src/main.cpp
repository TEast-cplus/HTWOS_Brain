/**
 * @file main.cpp
 * @brief robot-gateway（P01）进程入口
 */
#include <cstdlib>
#include <iostream>

#include <httplib.h>

#include "htwos/common/trace_file_sink.hpp"
#include "htwos/gateway/http_server.hpp"
#include "htwos/gateway/types.hpp"

int main(int argc, char** argv)
{
    htwos::common::initServiceFileLogging("gateway_service_cpp");

    int port = 8080;
    if (const char* env = std::getenv("GATEWAY_HTTP_PORT")) {
        port = std::atoi(env);
    }
    for (int arg_idx = 1; arg_idx < argc; ++arg_idx) {
        if (std::string("--port") == argv[arg_idx] && arg_idx + 1 < argc) {
            port = std::atoi(argv[++arg_idx]);
        }
    }

    const std::string task_url = htwos::gateway::defaultTaskBaseUrl();
    httplib::Server server;
    htwos::gateway::registerRoutes(server, task_url);

    std::cout << htwos::gateway::kServiceName << " "
              << htwos::gateway::kServiceVersion << " :" << port
              << " task_upstream=" << task_url
              << " task_proxy=post-file,get-curl" << std::endl;
    if (!server.listen("0.0.0.0", port)) {
        return 1;
    }
    return 0;
}