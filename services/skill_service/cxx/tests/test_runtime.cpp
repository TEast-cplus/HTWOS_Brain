/**
 * @file test_runtime.cpp
 * @brief SkillRuntime 集成逻辑测试
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include <gtest/gtest.h>

#include "htwos/skill/registry.hpp"
#include "htwos/skill/runtime.hpp"
#include "htwos/skill/skill_state.hpp"

namespace fs = std::filesystem;

static fs::path manifestsRoot()
{
    return fs::path(__FILE__).parent_path().parent_path().parent_path() /
           "data" / "manifests";
}

TEST(SkillRuntime, InstanceSucceedsWithPostconditions)
{
    htwos::skill::SkillRegistry reg(manifestsRoot());
    htwos::skill::SkillRuntime runtime(reg);
    htwos::skill::CreateInstanceRequest req;
    req.robot_id = "robot-001";
    req.input = {{"camera_id", "rgb_front"},
                 {"_postconditions", {{"scene_captured", true}}}};
    const auto& created = runtime.createInstance("observe_scene", req);
    const auto fin = runtime.waitUntilTerminal(created.instance_id, 3000);
    EXPECT_EQ(fin.state, htwos::skill::SkillState::SUCCEEDED);
    EXPECT_TRUE(fin.teardown_called);
    EXPECT_TRUE(fin.leases_held.empty());
}

TEST(SkillRuntime, VlaFallbackTraditional)
{
    htwos::skill::SkillRegistry reg(manifestsRoot());
    htwos::skill::SkillRuntime runtime(reg);
    runtime.capabilities_ready["smolvla_rknn"] = false;
    runtime.capabilities_ready["policy.vla_infer"] = false;
    htwos::skill::CreateInstanceRequest req;
    req.robot_id = "robot-001";
    req.input = {{"object_ref", "cup"},
                 {"approach_frame", "tool0"},
                 {"_postconditions", {{"object_in_gripper", true}}}};
    const auto& created = runtime.createInstance("grasp_object", req);
    const auto fin = runtime.waitUntilTerminal(created.instance_id, 3000);
    EXPECT_EQ(fin.strategy, "traditional_grasp");
    EXPECT_EQ(fin.state, htwos::skill::SkillState::SUCCEEDED);
}

TEST(SkillRuntime, PostconditionFailNotSucceeded)
{
    htwos::skill::SkillRegistry reg(manifestsRoot());
    htwos::skill::SkillRuntime runtime(reg);
    htwos::skill::CreateInstanceRequest req;
    req.robot_id = "robot-001";
    req.input = {{"goal_pose", nlohmann::json::object()},
                 {"map_id", "floor-01"},
                 {"_postconditions", nlohmann::json::object()}};
    const auto& created = runtime.createInstance("navigate_to", req);
    const auto fin = runtime.waitUntilTerminal(created.instance_id, 3000);
    EXPECT_EQ(fin.state, htwos::skill::SkillState::FAILED);
    ASSERT_TRUE(fin.failure.is_object());
    EXPECT_EQ(fin.failure.value("code", ""), "E-SKILL-0508");
}