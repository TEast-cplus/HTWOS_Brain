#include "htwos/capability/provider_bridge.hpp"

#include <cstdlib>

#include <httplib.h>

namespace htwos::capability {

namespace {

std::string providerAuthScope()
{
    const char* scope = std::getenv("HTWOS_PROVIDER_AUTH_SCOPE");
    return (scope && *scope) ? std::string(scope) : std::string("dev.lease.acquire");
}

std::string providerBaseUrl()
{
    const char* base = std::getenv("HTWOS_PROVIDER_URL");
    return (base && *base) ? std::string(base) : std::string{};
}

}  // namespace

ProviderInvokeOutcome tryInvokeProvider(const std::string& provider_id,
                                        const std::string& capability_id,
                                        const std::string& skill_instance_id,
                                        const nlohmann::json& input)
{
    ProviderInvokeOutcome outcome;
    const std::string base = providerBaseUrl();
    if (base.empty()) {
        return outcome;
    }
    outcome.attempted = true;
    httplib::Client client(base);
    client.set_connection_timeout(3, 0);
    client.set_read_timeout(20, 0);
    const httplib::Headers headers = {{"X-Auth-Scope", providerAuthScope()}};

    nlohmann::json lease_body = {{"capability_id", capability_id},
                                 {"provider_id", provider_id},
                                 {"skill_instance_id", skill_instance_id},
                                 {"ttl_ms", 15000},
                                 {"exclusive", false}};
    const auto lease_resp =
        client.Post("/v1/leases", headers, lease_body.dump(), "application/json");
    if (!lease_resp || lease_resp->status < 200 || lease_resp->status >= 300) {
        outcome.ok = false;
        outcome.error_code = "E-CAP-1201";
        outcome.error_message = "provider lease failed";
        return outcome;
    }
    nlohmann::json lease =
        nlohmann::json::parse(lease_resp->body, nullptr, false);
    if (lease.is_discarded() || !lease.contains("lease_id")) {
        outcome.ok = false;
        outcome.error_code = "E-CAP-1201";
        outcome.error_message = "provider lease response invalid";
        return outcome;
    }
    const std::string lease_id = lease["lease_id"].get<std::string>();

    nlohmann::json invoke_body = {{"lease_id", lease_id}, {"input", input}};
    const auto path = "/v1/providers/" + provider_id + "/invoke/sync";
    const auto invoke_resp =
        client.Post(path.c_str(), headers, invoke_body.dump(), "application/json");
    client.Delete(("/v1/leases/" + lease_id).c_str(), headers);

    if (!invoke_resp || invoke_resp->status < 200 || invoke_resp->status >= 300) {
        outcome.ok = false;
        outcome.error_code = "E-CAP-1202";
        outcome.error_message = "provider invoke HTTP " +
                                std::to_string(invoke_resp ? invoke_resp->status : 0);
        return outcome;
    }
    nlohmann::json parsed =
        nlohmann::json::parse(invoke_resp->body, nullptr, false);
    if (parsed.is_discarded()) {
        outcome.ok = false;
        outcome.error_code = "E-CAP-1202";
        outcome.error_message = "provider invoke JSON invalid";
        return outcome;
    }
    outcome.ok = true;
    outcome.output = parsed;
    return outcome;
}

}  // namespace htwos::capability