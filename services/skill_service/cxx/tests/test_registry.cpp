/**
 * @file test_registry.cpp
 * @brief SkillRegistry 单元测试（AC-S-01）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>

#include "htwos/skill/errors.hpp"
#include "htwos/skill/registry.hpp"

namespace fs = std::filesystem;

static fs::path manifestsRoot()
{
    return fs::path(__FILE__).parent_path().parent_path().parent_path() /
           "data" / "manifests";
}

TEST(SkillRegistry, LoadsBuiltinManifests)
{
    htwos::skill::SkillRegistry reg(manifestsRoot());
    const auto& manifest = reg.getManifest("grasp_object");
    EXPECT_EQ(manifest["skill_name"], "grasp_object");
}

TEST(SkillRegistry, AcS01RejectsMissingTestHooks)
{
    const fs::path tmp =
        fs::temp_directory_path() / "htwos_skill_registry_test";
    fs::create_directories(tmp);
    const fs::path bad = tmp / "bad.json";
    std::ofstream(bad) << R"({"skill_name":"bad_skill","input_schema":{"type":"object"},"output_schema":{"type":"object"},"permissions":[],"timeouts":{"prepare_ms":1,"execute_ms":1,"verify_ms":1,"teardown_ms":1},"recovery":[{"step":"L4","action":"escalate_to_agent"}]})";
    EXPECT_THROW({ htwos::skill::SkillRegistry reg(tmp); },
                 htwos::skill::SkillServiceError);
    fs::remove_all(tmp);
}

TEST(SkillRegistry, InputSchemaRequiredFields)
{
    htwos::skill::SkillRegistry reg(manifestsRoot());
    EXPECT_THROW(reg.validateInput("observe_scene", nlohmann::json::object()),
                 htwos::skill::SkillServiceError);
    const nlohmann::json ok = {{"camera_id", "rgb_front"}};
    EXPECT_NO_THROW(reg.validateInput("observe_scene", ok));
}