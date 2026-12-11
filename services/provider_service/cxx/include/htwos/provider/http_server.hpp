/**
 * @file http_server.hpp
 * @brief Provider / HAL REST 路由注册
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 */
#ifndef HTWOS_PROVIDER_HTTP_SERVER_HPP_H
#define HTWOS_PROVIDER_HTTP_SERVER_HPP_H

#include <string>

namespace httplib {
class Server;
}

#include "htwos/provider/manager.hpp"

namespace htwos::provider {

void registerRoutes(httplib::Server& server, ProviderManager& manager);
void runHttpServer(ProviderManager& manager, const std::string& host, int port);

}  // namespace htwos::provider

#endif  // HTWOS_PROVIDER_HTTP_SERVER_HPP_H