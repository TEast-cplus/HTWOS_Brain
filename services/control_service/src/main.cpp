#include <cstdlib>
#include <iostream>

#include <httplib.h>

#include "htwos/common/trace_file_sink.hpp"
#include "htwos/control/http_server.hpp"

int main(int argc, char** argv)
{
    htwos::common::initServiceFileLogging("control_service_cpp");

    int port = 8095;
    for (int i = 1; i < argc; ++i) {
        if (std::string("--port") == argv[i] && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        }
    }
    httplib::Server server;
    htwos::control::registerRoutes(server);
    std::cout << "robot-control (P08) :" << port << std::endl;
    return server.listen("0.0.0.0", port) ? 0 : 1;
}