/**
 * @file router.cpp
 * @brief §3.6 六步路由（内存 MVP，单实现/能力）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include "htwos/capability/router.hpp"

#include <sstream>

namespace htwos::capability {

namespace {

bool permissionAllowed(const CapabilityManifest& manifest,
                       const std::vector<std::string>& granted)
{
    for (const auto& need : manifest.permissions) {
        bool found = false;
        for (const auto& perm : granted) {
            if (need == perm) {
                found = true;
                break;
            }
        }
        if (!found) {
            return false;
        }
    }
    return true;
}

} // namespace

RouteResult routeCapability(const CapabilityManifest& manifest,
                            const RouteRequest& request)
{
    RouteResult result;
    auto pass = [&](const char* step) {
        result.steps_passed.emplace_back(step);
    };

    if (!manifest.routable) {
        result.block_code = manifest.route_block_code.value_or("E-CAP-1001");
        result.block_detail = manifest.route_block_reason.value_or(
            "契约版本不兼容或注册不可路由");
        return result;
    }

    const int manifest_major = manifest.contract_version_major;
    if (request.required_contract_major != manifest_major) {
        result.block_code = "E-CAP-1001";
        result.block_detail = "契约 major 版本不匹配";
        pass("contract_version");
        return result;
    }
    pass("contract_version");

    if (manifest.input_schema_json.empty() ||
        manifest.output_schema_json.empty()) {
        result.block_code = "E-CAP-1002";
        result.block_detail = "Schema 未声明";
        pass("schema");
        return result;
    }
    pass("schema");

    // MVP：跳过 Body Manifest 交叉校验，标记步骤通过
    pass("body_manifest");

    if (!manifest.health_ok ||
        CapabilityStatus::kUnavailable == manifest.status) {
        result.block_code = "E-CAP-1003";
        result.block_detail = "Provider 非 ready";
        pass("provider_health");
        return result;
    }
    if (CapabilityStatus::kDegraded == manifest.status) {
        pass("provider_health_degraded_allowed");
    } else {
        pass("provider_health");
    }

    const auto granted = request.caller_permissions;
    if (!permissionAllowed(manifest, granted)) {
        result.block_code = "E-CAP-1004";
        result.block_detail = "权限不足";
        pass("permission");
        return result;
    }
    pass("permission");

    if (manifest.execution_envs.empty()) {
        pass("execution_env");
    } else {
        bool env_ok = false;
        for (const auto& env : manifest.execution_envs) {
            if (env == request.execution_env) {
                env_ok = true;
                break;
            }
        }
        if (!env_ok) {
            result.block_code = "E-CAP-1008";
            result.block_detail = "执行环境不匹配";
            pass("execution_env");
            return result;
        }
        pass("execution_env");
    }

    pass("latency_pick");
    result.routable = true;
    result.provider_id = manifest.provider_id;
    return result;
}

} // namespace htwos::capability