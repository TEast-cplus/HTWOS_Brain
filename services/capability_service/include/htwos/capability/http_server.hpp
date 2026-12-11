/**
 * @file http_server.hpp
 * @brief Capability REST 路由注册（§8 Capability API）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1.1
 */
#ifndef HTWOS_CAPABILITY_HTTP_SERVER_HPP_H
#define HTWOS_CAPABILITY_HTTP_SERVER_HPP_H

#include <httplib.h>

#include "htwos/capability/store.hpp"

namespace htwos::capability {

/** @brief 向 httplib::Server 挂载 /v1/capabilities 等路由 */
void registerRoutes(httplib::Server& server, CapabilityStore& store);

} // namespace htwos::capability

#endif // HTWOS_CAPABILITY_HTTP_SERVER_HPP_H