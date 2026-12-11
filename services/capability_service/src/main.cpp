/**
 * @file main.cpp
 * @brief capability_service_cpp 进程入口
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1.1
 */
#include <cstdlib>
#include <iostream>
#include <string>

#include <httplib.h>

#include "htwos/common/trace_file_sink.hpp"
#include "htwos/capability/http_server.hpp"
#include "htwos/capability/store.hpp"
#include "htwos/capability/types.hpp"

int main()
{
    htwos::common::initServiceFileLogging("capability_service_cpp");

    const char* port_env = std::getenv("CAPABILITY_HTTP_PORT");
    int port = port_env ? std::atoi(port_env) : 8077;

    htwos::capability::CapabilityStore store;
    httplib::Server server;
    htwos::capability::registerRoutes(server, store);

    std::cout << htwos::capability::kServiceName << " C++ "
              << htwos::capability::kServiceVersion
              << " listening on :" << port << std::endl;

    if (!server.listen("0.0.0.0", port)) {
        std::cerr << "Failed to bind port " << port << std::endl;
        return 1;
    }
    return 0;
}