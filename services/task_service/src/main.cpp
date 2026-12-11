/**
 * @file main.cpp
 * @brief Task Service 进程入口（SVC-003）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include <cstdlib>
#include <iostream>

#include <httplib.h>

#include "htwos/common/trace_file_sink.hpp"
#include "htwos/task_service/events.hpp"
#include "htwos/task_service/http_api.hpp"
#include "htwos/task_service/scheduler.hpp"
#include "htwos/task_service/task_store.hpp"

int main(int argc, char** argv)
{
    htwos::common::initServiceFileLogging("task_service_cpp");

    const char* listen_host = "0.0.0.0";
    int listen_port = 8089;
    if (argc > 1) {
        listen_port = std::atoi(argv[1]);
    }

    htwos::task_service::TaskStore store;
    store.loadPersisted();
    htwos::task_service::EventBus events;
    htwos::task_service::TaskScheduler scheduler(store, events);

    httplib::Server server;
    htwos::task_service::HttpContext context{&store, &scheduler, &events};
    htwos::task_service::registerRoutes(server, context);

    std::cout << "task_service_cpp listen " << listen_host << ":"
              << listen_port << std::endl;
    if (!server.listen(listen_host, listen_port)) {
        std::cerr << "bind failed port=" << listen_port << std::endl;
        return 1;
    }
    return 0;
}