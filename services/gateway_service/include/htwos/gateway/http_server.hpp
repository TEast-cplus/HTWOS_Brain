/**
 * @file http_server.hpp
 * @brief P01 API Gateway HTTP 路由
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v1.0
 */
#ifndef HTWOS_GATEWAY_HTTP_SERVER_HPP
#define HTWOS_GATEWAY_HTTP_SERVER_HPP

#include <httplib.h>
#include <string>

namespace htwos::gateway {

void registerRoutes(httplib::Server& server, const std::string& task_base_url);

}  // namespace htwos::gateway

#endif  // HTWOS_GATEWAY_HTTP_SERVER_HPP