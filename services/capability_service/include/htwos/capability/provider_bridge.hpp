#ifndef HTWOS_CAPABILITY_PROVIDER_BRIDGE_HPP_H
#define HTWOS_CAPABILITY_PROVIDER_BRIDGE_HPP_H

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

namespace htwos::capability {

struct ProviderInvokeOutcome {
    bool attempted{false};
    bool ok{false};
    std::string error_code;
    std::string error_message;
    nlohmann::json output = nlohmann::json::object();
};

/** @brief 经 Provider Manager 同步调用（HTWOS_PROVIDER_URL 未设置时不尝试） */
ProviderInvokeOutcome tryInvokeProvider(const std::string& provider_id,
                                          const std::string& capability_id,
                                          const std::string& skill_instance_id,
                                          const nlohmann::json& input);

}  // namespace htwos::capability

#endif  // HTWOS_CAPABILITY_PROVIDER_BRIDGE_HPP_H