/**
 * @file capability_client.cpp
 */
#include "htwos/common/trace_log.hpp"
#include "htwos/skill/capability_client.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::traceLog;

#include <cstdlib>

#include <httplib.h>

namespace htwos::skill {

CapabilityInvokeResult NullCapabilityClient::invoke(
    const std::string&, const std::string&, const nlohmann::json&) const
{
    return {};
}

HttpCapabilityClient::HttpCapabilityClient(std::string base_url)
    : m_base_url(std::move(base_url))
{
    while (!m_base_url.empty() && '/' == m_base_url.back()) {
        m_base_url.pop_back();
    }
}

CapabilityInvokeResult HttpCapabilityClient::invoke(
    const std::string& capability_id, const std::string& caller_id,
    const nlohmann::json& input) const
{
    CapabilityInvokeResult result;
    if (!enabled()) {
        result.ok = false;
        result.error_code = "E-SKILL-0520";
        result.detail = "capability client disabled";
        return result;
    }
    httplib::Client client(m_base_url);
    client.set_connection_timeout(5, 0);
    client.set_read_timeout(15, 0);
    nlohmann::json body = {{"caller_id", "skill.executor"},
                           {"skill_instance_id", caller_id},
                           {"input", input}};
    if (input.contains("trace_id") && input["trace_id"].is_string()) {
        body["trace_id"] = input["trace_id"];
    }
    if (input.contains("task_id") && input["task_id"].is_string()) {
        body["task_id"] = input["task_id"];
    }
    const auto path = "/v1/capabilities/" + capability_id + "/invoke";
    const std::string trace =
        input.value("trace_id", input.value("trace", std::string{}));
    const std::string task_id = input.value("task_id", std::string{});
    traceLog(LogLevel::Info, "P03技能", ChainPhase::Capability,
             "调用 Capability 服务",
             {{"trace_id", trace},
              {"task_id", task_id},
              {"capability_id", capability_id},
              {"caller_id", caller_id},
              {"skill", input.value("skill", std::string{})}});
    const auto response = client.Post(path, body.dump(), "application/json");
    if (!response) {
        result.ok = false;
        result.error_code = "E-SKILL-0521";
        result.detail = "capability unreachable: " + capability_id;
        return result;
    }
    nlohmann::json parsed =
        nlohmann::json::parse(response->body, nullptr, false);
    if (response->status < 200 || response->status >= 300) {
        result.ok = false;
        result.error_code = parsed.value("error", nlohmann::json::object())
                                .value("code", "E-SKILL-0522");
        result.detail = "capability invoke HTTP " +
                        std::to_string(response->status) + " " + capability_id;
        return result;
    }
    result.output = parsed;
    if (parsed.contains("provider_id") && parsed["provider_id"].is_string()) {
        result.provider_id = parsed["provider_id"].get<std::string>();
    }
    if (parsed.contains("invocation_id") &&
        parsed["invocation_id"].is_string()) {
        result.invocation_id = parsed["invocation_id"].get<std::string>();
    }
    traceLog(LogLevel::Info, "P03技能", ChainPhase::Capability,
             "Capability 响应",
             {{"trace_id", trace},
              {"task_id", task_id},
              {"capability_id", capability_id},
              {"provider_id", result.provider_id},
              {"invocation_id", result.invocation_id}});
    return result;
}

std::shared_ptr<ICapabilityClient> capabilityClientFromEnvironment()
{
    const char* url = std::getenv("HTWOS_CAPABILITY_URL");
    if (url && *url) {
        return std::make_shared<HttpCapabilityClient>(std::string(url));
    }
    return std::make_shared<NullCapabilityClient>();
}

}  // namespace htwos::skill