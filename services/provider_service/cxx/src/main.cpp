/**
 * @file main.cpp
 * @brief provider_service 进程入口
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 */
#include <iostream>
#include <string>

#include "htwos/common/trace_file_sink.hpp"
#include "htwos/provider/hal/device_manager.hpp"
#include "htwos/provider/http_server.hpp"
#include "htwos/provider/manager.hpp"

int main(int argc, char** argv)
{
    htwos::common::initServiceFileLogging("provider_service");

    std::string host = "0.0.0.0";
    int port = 8401;
    for (int arg_idx = 1; arg_idx < argc; ++arg_idx) {
        const std::string arg = argv[arg_idx];
        if ("--port" == arg && (arg_idx + 1) < argc) {
            port = std::stoi(argv[++arg_idx]);
        } else if ("--host" == arg && (arg_idx + 1) < argc) {
            host = argv[++arg_idx];
        }
    }

    htwos::provider::hal::DeviceManager hal_manager;
    htwos::provider::ProviderManager provider_manager(hal_manager);
    provider_manager.seedDefaults();

    std::cout << "provider_service listening on " << host << ":" << port << std::endl;
    htwos::provider::runHttpServer(provider_manager, host, port);
    return 0;
}