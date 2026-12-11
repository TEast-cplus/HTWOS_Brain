/**
 * @file test_manager.cpp
 * @brief Provider Manager 与 AC-P-04/05 用例
 * @author wangml
 * @date 2026-12-07
 */
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include "htwos/provider/errors.hpp"
#include "htwos/provider/hal/device_manager.hpp"
#include "htwos/provider/manager.hpp"

using namespace htwos::provider;

namespace {

struct TestEnv {
    hal::DeviceManager hal;
    ProviderManager manager{hal};
    TestEnv()
    {
        manager.resetForTests();
        manager.seedDefaults();
    }
};

LeaseRequest navLease()
{
    LeaseRequest request;
    request.capability_id = "navigation.goto";
    request.provider_id = "nav2_provider@rk3588-01";
    request.skill_instance_id = "sk-navigate_to-0001";
    request.ttl_ms = 2000;
    request.exclusive = true;
    request.mutex_group = "base_motion";
    return request;
}

LeaseRequest visionLease()
{
    LeaseRequest request;
    request.capability_id = "vision.object_detection";
    request.provider_id = "vision_mock@rk3588-01";
    request.skill_instance_id = "sk-observe-1";
    request.exclusive = false;
    return request;
}

}  // namespace

TEST(ProviderManager, ListSeedProviders)
{
    TestEnv env;
    const auto items = env.manager.listProviders(std::nullopt, std::nullopt, std::nullopt);
    EXPECT_GE(items.size(), 3u);
}

TEST(ProviderManager, LeaseAndInvoke)
{
    TestEnv env;
    const auto grant = env.manager.acquireLease(navLease());
    SyncInvokeRequest invoke;
    invoke.lease_id = grant.lease_id;
    const auto result = env.manager.invokeSync(invoke);
    EXPECT_EQ(result["status"], "SUCCEEDED");
}

TEST(ProviderManager, AcP04DrainRejectsNewLease)
{
    TestEnv env;
    env.manager.drain("nav2_provider@rk3588-01");
    EXPECT_THROW(env.manager.acquireLease(navLease()), ProviderServiceError);
}

TEST(ProviderManager, MutexConflict1805)
{
    TestEnv env;
    (void)env.manager.acquireLease(navLease());
    EXPECT_THROW(env.manager.acquireLease(navLease()), ProviderServiceError);
}

TEST(ProviderManager, AcP05Calibration1807)
{
    TestEnv env;
    const auto grant = env.manager.acquireLease(visionLease());
    SyncInvokeRequest invoke;
    invoke.lease_id = grant.lease_id;
    invoke.input = {{"require_calibration", true}, {"calibration_valid", false}};
    try {
        env.manager.invokeSync(invoke);
        FAIL() << "expected E-PROV-1807";
    } catch (const ProviderServiceError& error) {
        EXPECT_EQ(error.errorCode(), "E-PROV-1807");
    }
}

TEST(ProviderManager, RemoteRequiresFallback)
{
    TestEnv env;
    nlohmann::json body = {{"provider_id", "x@y-01"},
                           {"provider_type", "remote"},
                           {"capability_ids", nlohmann::json::array({"cognition.scene_vlm"})}};
    EXPECT_THROW(env.manager.registerProvider(body), ProviderServiceError);
}

TEST(ProviderManager, BodyManifestUpsertHalDevices)
{
    TestEnv env;
    const nlohmann::json body = {
        {"body_id", "test-body"},
        {"sensors", nlohmann::json::array({{{"id", "cam_a"}, {"class", "camera"}}})},
        {"actuators", nlohmann::json::array()}};
    env.manager.upsertBodyManifest(body);
    const auto devices = env.manager.listHalDevices("test-body");
    EXPECT_EQ(devices.size(), 1u);
}