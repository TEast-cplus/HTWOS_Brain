/**
 * @file seed_data.cpp
 * @brief §3.5 冻结能力种子（导航/抓取/视觉/VLA-VLM 预留）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include "htwos/capability/seed_data.hpp"

#include "htwos/capability/types.hpp"
#include "htwos/capability/util.hpp"

namespace htwos::capability {

namespace {

struct FrozenRow {
    const char* capability_id;
    const char* display_name;
    CallMode call_mode;
    QosClass qos_class;
    bool idempotent;
    const char* permission;
    const char* provider_suffix;
};

CapabilityManifest makeFromRow(const FrozenRow& row, const std::string& now)
{
    CapabilityManifest manifest;
    manifest.capability_id = row.capability_id;
    manifest.name = row.display_name;
    manifest.contract_version = kContractVersion;
    manifest.contract_version_major = kContractMajor;
    manifest.call_mode = row.call_mode;
    manifest.qos_class = row.qos_class;
    manifest.idempotent = row.idempotent;
    manifest.category =
        manifest.capability_id.substr(0, manifest.capability_id.find('.'));
    manifest.input_schema_json = R"({"type":"object","properties":{}})";
    manifest.output_schema_json = R"({"type":"object","properties":{}})";
    manifest.permissions = {row.permission};
    manifest.provider_id = std::string(row.provider_suffix) + "@rk3588-01";
    manifest.updated_at_iso = now;
    if (QosClass::kRtControl == row.qos_class) {
        manifest.qos.latency_budget_ms = 10;
    } else if (QosClass::kFast == row.qos_class) {
        manifest.qos.latency_budget_ms = 100;
    } else if (QosClass::kCognitive == row.qos_class) {
        manifest.qos.latency_budget_ms = 3000;
    }
    return manifest;
}

} // namespace

std::vector<CapabilityManifest> defaultCapabilityManifests()
{
    const std::string now = iso8601UtcNow();
    // §3.5 冻结清单（模式 / QoS / 幂等 / 权限）
    static const FrozenRow kFrozen[] = {
        {"camera.capture", "相机采集", CallMode::kStream, QosClass::kFast,
         true, "sensor.read", "camera_provider"},
        {"vision.object_detection", "目标检测", CallMode::kSync,
         QosClass::kFast, true, "vision.execute", "vision_provider"},
        {"vision.target_recognition", "识别目标", CallMode::kSync,
         QosClass::kFast, true, "vision.execute", "vision_provider"},
        {"vision.scene_understanding", "场景理解", CallMode::kSync,
         QosClass::kCognitive, true, "vision.execute", "vision_provider"},
        {"cognition.vlm_infer", "VLM 推理（预留）", CallMode::kSync,
         QosClass::kCognitive, true, "vision.execute", "vlm_remote"},
        {"cognition.scene_vlm", "场景 VLM（预留）", CallMode::kSync,
         QosClass::kCognitive, true, "vision.execute", "vlm_remote"},
        {"speech.asr", "语音识别", CallMode::kStream, QosClass::kCognitive,
         false, "speech.execute", "speech_provider"},
        {"speech.tts", "语音合成", CallMode::kAsyncHandle,
         QosClass::kCognitive, false, "speech.execute", "speech_provider"},
        {"localization.get_pose", "位姿查询", CallMode::kSync,
         QosClass::kFast, true, "sensor.read", "localization_provider"},
        {"navigation.goto", "导航到目标", CallMode::kAsyncHandle,
         QosClass::kFast, false, "navigation.execute", "nav2_provider"},
        {"manipulation.plan_grasp", "抓取规划", CallMode::kSync,
         QosClass::kCognitive, true, "manipulation.plan",
         "manipulation_provider"},
        {"manipulation.plan_place", "放置规划", CallMode::kSync,
         QosClass::kCognitive, true, "manipulation.plan",
         "manipulation_provider"},
        {"motion.execute_trajectory", "轨迹执行", CallMode::kAsyncHandle,
         QosClass::kRtControl, false, "arm.lease", "motion_provider"},
        {"policy.vla_infer", "VLA 推理", CallMode::kSync, QosClass::kFast,
         false, "model.vla", "vla_provider"},
        {"gripper.set", "夹爪控制", CallMode::kSync, QosClass::kFast, true,
         "gripper.execute", "gripper_provider"},
        {"world.predict_state", "世界状态预测", CallMode::kSync,
         QosClass::kCognitive, true, "world.read", "world_provider"},
    };
    std::vector<CapabilityManifest> result;
    result.reserve(sizeof(kFrozen) / sizeof(kFrozen[0]));
    for (const FrozenRow& row : kFrozen) {
        result.push_back(makeFromRow(row, now));
    }
    return result;
}

} // namespace htwos::capability