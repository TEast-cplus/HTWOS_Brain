/**
 * @file http_api.hpp
 * @brief Task Service HTTP 管理面（docs/task_service/API.md）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#ifndef HTWOS_TASK_SERVICE_HTTP_API_HPP_H
#define HTWOS_TASK_SERVICE_HTTP_API_HPP_H

#include <httplib.h>

#include "htwos/task_service/events.hpp"
#include "htwos/task_service/scheduler.hpp"
#include "htwos/task_service/task_store.hpp"

namespace htwos::task_service {

struct HttpContext {
    TaskStore* store{nullptr};
    TaskScheduler* scheduler{nullptr};
    EventBus* events{nullptr};
};

void registerRoutes(httplib::Server& server, HttpContext context);

}  // namespace htwos::task_service

#endif  // HTWOS_TASK_SERVICE_HTTP_API_HPP_H