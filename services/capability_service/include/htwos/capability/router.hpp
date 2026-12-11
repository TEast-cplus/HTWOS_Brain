/**
 * @file router.hpp
 * @brief Capability 六步路由 MVP（§3.6）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#ifndef HTWOS_CAPABILITY_ROUTER_HPP_H
#define HTWOS_CAPABILITY_ROUTER_HPP_H

#include <optional>
#include <string>
#include <vector>

#include "htwos/capability/types.hpp"

namespace htwos::capability {

/** @brief 路由请求（Discovery + Routing 合一入口） */
struct RouteRequest {
    std::string caller_id;
    std::string skill_instance_id;
    std::string execution_env = "physical"; // physical | simulation | test
    int required_contract_major = 1;
    std::vector<std::string> caller_permissions;
};

/** @brief 路由结果 */
struct RouteResult {
    bool routable = false;
    std::optional<std::string> provider_id;
    std::vector<std::string> steps_passed;
    std::optional<std::string> block_code;
    std::optional<std::string> block_detail;
};

/**
 * @brief 对单条 Manifest 执行契约规定的筛选顺序（MVP：单 Provider/能力）
 * @date 2026-12-07
 * @author wangml
 */
RouteResult routeCapability(const CapabilityManifest& manifest,
                            const RouteRequest& request);

} // namespace htwos::capability

#endif // HTWOS_CAPABILITY_ROUTER_HPP_H