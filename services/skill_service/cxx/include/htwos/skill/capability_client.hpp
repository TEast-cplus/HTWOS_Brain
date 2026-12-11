/**
 * @file capability_client.hpp
 * @brief Skill→Capability 契约调用（AR-005）
 */
#ifndef HTWOS_SKILL_CAPABILITY_CLIENT_HPP_H
#define HTWOS_SKILL_CAPABILITY_CLIENT_HPP_H

#include <memory>
#include <string>

#include <nlohmann/json.hpp>

namespace htwos::skill {

struct CapabilityInvokeResult {
    bool ok{true};
    std::string error_code;
    std::string detail;
    std::string provider_id;
    std::string invocation_id;
    nlohmann::json output = nlohmann::json::object();
};

class ICapabilityClient {
 public:
    virtual ~ICapabilityClient() = default;
    virtual bool enabled() const = 0;
    virtual CapabilityInvokeResult invoke(const std::string& capability_id,
                                          const std::string& caller_id,
                                          const nlohmann::json& input) const = 0;
};

class NullCapabilityClient final : public ICapabilityClient {
 public:
    bool enabled() const override { return false; }
    CapabilityInvokeResult invoke(const std::string&, const std::string&,
                                  const nlohmann::json&) const override;
};

class HttpCapabilityClient final : public ICapabilityClient {
 public:
    explicit HttpCapabilityClient(std::string base_url);
    bool enabled() const override { return !m_base_url.empty(); }
    CapabilityInvokeResult invoke(const std::string& capability_id,
                                  const std::string& caller_id,
                                  const nlohmann::json& input) const override;

 private:
    std::string m_base_url;
};

std::shared_ptr<ICapabilityClient> capabilityClientFromEnvironment();

}  // namespace htwos::skill

#endif  // HTWOS_SKILL_CAPABILITY_CLIENT_HPP_H