#include "htwos/provider/hbox_bridge.hpp"

#include <cstdlib>

#include <httplib.h>

namespace htwos::provider {

namespace {

std::string bridgeBaseUrl()
{
    const char* env = std::getenv("HTWOS_HBOX_BRIDGE_URL");
    return (env && *env) ? std::string(env) : std::string{};
}

nlohmann::json toHboxInput(const std::string& capability_id,
                           const nlohmann::json& skill_input)
{
    nlohmann::json hbox_in = nlohmann::json::object();
    if ("localization.get_pose" == capability_id) {
        hbox_in["action"] = "get_pose";
        return hbox_in;
    }
    if ("navigation.goto" == capability_id) {
        hbox_in["action"] = "navigate_to";
        if (skill_input.contains("goal_pose")) {
            hbox_in["goal_pose"] = skill_input["goal_pose"];
        }
        if (skill_input.contains("map_id")) {
            hbox_in["map_id"] = skill_input["map_id"];
        }
        if (skill_input.contains("map_name")) {
            hbox_in["map_name"] = skill_input["map_name"];
        }
        if (skill_input.contains("tolerance_m")) {
            hbox_in["tolerance_m"] = skill_input["tolerance_m"];
        }
        if (skill_input.contains("location_hint") &&
            skill_input["location_hint"].is_string()) {
            hbox_in["location"] = skill_input["location_hint"];
        }
        if (skill_input.contains("target_location") &&
            skill_input["target_location"].is_string()) {
            hbox_in["location"] = skill_input["target_location"];
        }
        return hbox_in;
    }
    if ("htw_navigate" == capability_id) {
        hbox_in = skill_input;
        if (!hbox_in.contains("action")) {
            if (hbox_in.contains("goal_pose") || hbox_in.contains("location")) {
                hbox_in["action"] = "navigate_to";
            } else {
                hbox_in["action"] = "get_pose";
            }
        }
        return hbox_in;
    }
    return nlohmann::json::object();
}

}  // namespace

std::optional<nlohmann::json> tryHboxBridgeInvoke(const std::string& capability_id,
                                                  const nlohmann::json& skill_input)
{
    const std::string base = bridgeBaseUrl();
    if (base.empty()) {
        return std::nullopt;
    }
    const nlohmann::json hbox_in = toHboxInput(capability_id, skill_input);
    if (hbox_in.empty() && "htw_navigate" != capability_id) {
        return std::nullopt;
    }

    httplib::Client client(base);
    client.set_connection_timeout(3, 0);
    client.set_read_timeout(120, 0);
    const nlohmann::json body = {{"capability_id", capability_id},
                                  {"input", hbox_in}};
    const auto resp =
        client.Post("/v1/invoke", body.dump(), "application/json");
    if (!resp || resp->status < 200 || resp->status >= 300) {
        return std::nullopt;
    }
    nlohmann::json parsed = nlohmann::json::parse(resp->body, nullptr, false);
    if (parsed.is_discarded()) {
        return std::nullopt;
    }
    if (parsed.contains("output") && parsed["output"].is_object()) {
        return parsed["output"].get<nlohmann::json>();
    }
    if (parsed.contains("pose") || parsed.contains("arrived")) {
        return parsed;
    }
    return std::nullopt;
}

}  // namespace htwos::provider