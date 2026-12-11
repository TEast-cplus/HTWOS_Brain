#include "htwos/provider/model_reserve.hpp"

#include <cstdlib>

#include <httplib.h>

#include "htwos/common/trace_log.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::clipLogText;
using htwos::common::traceLog;

namespace htwos::provider {

namespace {

bool isModelBackedCapability(const std::string& capability_id)
{
    return capability_id == "policy.vla_infer" ||
           capability_id == "cognition.vlm_infer" ||
           capability_id == "cognition.scene_vlm" ||
           capability_id == "vision.scene_understanding" ||
           capability_id == "vision.target_recognition";
}

std::string modelIdForCapability(const std::string& capability_id)
{
    if (capability_id == "policy.vla_infer") {
        return "vla.policy.v1";
    }
    if (capability_id == "cognition.vlm_infer" ||
        capability_id == "cognition.scene_vlm" ||
        capability_id == "vision.scene_understanding") {
        return "vlm.scene.v1";
    }
    if (capability_id == "vision.target_recognition") {
        return "vlm.target.v1";
    }
    return "model.stub.v1";
}

std::string modelBaseUrl()
{
    const char* url = std::getenv("HTWOS_MODEL_URL");
    return (url && *url) ? std::string(url) : std::string{};
}

bool tryModelInferEnvEnabled()
{
    const char* flag = std::getenv("HTWOS_PROVIDER_TRY_MODEL_INFER");
    return flag && (*flag == '1' || *flag == 't' || *flag == 'T');
}

}  // namespace

ReservedModelResult tryReservedExternalModel(const std::string& capability_id,
                                             const std::string& provider_id,
                                             const nlohmann::json& input)
{
    ReservedModelResult result;
    if (!isModelBackedCapability(capability_id)) {
        return result;
    }
    result.reserved = true;
    result.model_id = modelIdForCapability(capability_id);

    const std::string goal =
        input.contains("target_label") && input["target_label"].is_string()
            ? input["target_label"].get<std::string>()
            : input.value("prompt", input.value("skill", std::string{}));

    traceLog(LogLevel::Info, "P04-Provider", ChainPhase::Capability,
             "预留调用外部模型（默认成功）",
             {{"capability_id", capability_id},
              {"provider_id", provider_id},
              {"model_id", result.model_id},
              {"goal", clipLogText(goal, 120)}});

    result.stub_output = {{"success", true},
                          {"engine", "reserved_stub"},
                          {"model_id", result.model_id},
                          {"semantic_goal", goal.empty() ? std::string("ok") : goal},
                          {"confidence", 0.91}};

    if (!tryModelInferEnvEnabled()) {
        return result;
    }

    const std::string base = modelBaseUrl();
    if (base.empty()) {
        return result;
    }
    httplib::Client client(base);
    client.set_connection_timeout(2, 0);
    client.set_read_timeout(8, 0);
    nlohmann::json body = {{"prompt", goal},
                           {"task", capability_id},
                           {"context", input}};
    const auto path = "/v1/models/" + result.model_id + "/infer";
    const auto resp = client.Post(path.c_str(), body.dump(), "application/json");
    result.attempted_remote = true;
    if (resp && resp->status >= 200 && resp->status < 300) {
        nlohmann::json parsed =
            nlohmann::json::parse(resp->body, nullptr, false);
        if (!parsed.is_discarded() && parsed.value("success", false)) {
            result.stub_output = parsed.value("output", result.stub_output);
            result.stub_output["engine"] = "model_runtime";
        }
    }
    return result;
}

nlohmann::json defaultCapabilityOutput(const std::string& capability_id,
                                       const nlohmann::json& input)
{
    if (capability_id == "localization.get_pose") {
        return {{"pose", {{"x", 0}, {"y", 0}, {"theta", 0}}},
                {"frame_id", "map"}};
    }
    if (capability_id == "navigation.goto") {
        return {{"arrived", true},
                {"goal_pose", input.value("goal_pose", nlohmann::json::object())}};
    }
    if (capability_id == "camera.capture") {
        return {{"frame_id", "front"}, {"width", 640}, {"height", 480}};
    }
    if (capability_id == "vision.object_detection" ||
        capability_id == "vision.target_recognition") {
        const std::string label =
            input.value("target_label", input.value("object_ref", "obj-001"));
        return {{"detections",
                 nlohmann::json::array({nlohmann::json{{"label", label},
                                                       {"object_ref", "obj-001"},
                                                       {"score", 0.93}}})},
                {"object_ref", "obj-001"}};
    }
    if (capability_id == "vision.scene_understanding" ||
        capability_id == "cognition.scene_vlm") {
        return {{"scene_summary", "stub scene"}, {"objects", nlohmann::json::array()}};
    }
    if (capability_id == "manipulation.plan_grasp") {
        return {{"grasp_pose",
                 {{"x", 0.4}, {"y", 0.0}, {"z", 0.2}, {"roll", 0}, {"pitch", 0}, {"yaw", 0}}},
                {"approach_frame", input.value("approach_frame", "gripper_frame")}};
    }
    if (capability_id == "motion.execute_trajectory") {
        return {{"trajectory_id", "traj-stub-1"}, {"accepted", true}};
    }
    if (capability_id == "gripper.set") {
        return {{"width_m", 0.04}, {"grasped", true}};
    }
    if (capability_id == "policy.vla_infer") {
        return {{"action_chunk", nlohmann::json::array()}, {"policy_ok", true}};
    }
    if (capability_id == "cognition.vlm_infer") {
        return {{"target_identified", true},
                {"object_ref", input.value("target_label", "obj-001")}};
    }
    if (capability_id == "world.predict_state") {
        return {{"horizon_ms", 500}, {"predicted", true}};
    }
    return {{"ok", true}};
}

}  // namespace htwos::provider