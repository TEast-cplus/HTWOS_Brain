#ifndef HTWOS_PROVIDER_HBOX_BRIDGE_HPP
#define HTWOS_PROVIDER_HBOX_BRIDGE_HPP

#include <nlohmann/json.hpp>

#include <optional>
#include <string>

namespace htwos::provider {

/**
 * 经 HTTP 调用板端 Hbox 桥接进程（内部使用 hbox_sdk::HtwNavigate）。
 * 环境变量 HTWOS_HBOX_BRIDGE_URL，例如 http://127.0.0.1:8410
 *
 * 桥接约定：POST {base}/v1/invoke
 *   body: { "capability_id": "...", "input": { ... } }
 *   200: { "status": "SUCCEEDED", "output": { ... } }
 */
std::optional<nlohmann::json> tryHboxBridgeInvoke(const std::string& capability_id,
                                                  const nlohmann::json& skill_input);

}  // namespace htwos::provider

#endif