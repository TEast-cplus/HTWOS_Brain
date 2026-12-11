/**
 * @file test_store.cpp
 * @brief CapabilityStore 单元测试
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include "htwos/capability/store.hpp"

using namespace htwos::capability;

TEST_CASE("frozen list has 12 capabilities")
{
    CapabilityStore store;
    CHECK(12 == store.capabilityCount());
}

TEST_CASE("domain filter navigation")
{
    CapabilityStore store;
    const auto items =
        store.listCapabilities("navigation", std::nullopt, std::nullopt,
                               std::nullopt, std::nullopt, false, false);
    REQUIRE(1 == static_cast<int>(items.size()));
    CHECK("navigation.goto" == items[0].capability_id);
}

TEST_CASE("invoke permission E-CAP-1004")
{
    CapabilityStore store;
    InvokeRequest request;
    request.caller_id = "guest.client";
    request.input_json = "{}";
    auto [record, error] = store.invoke("navigation.goto", request);
    CHECK(!record.has_value());
    REQUIRE(error.has_value());
    CHECK("E-CAP-1004" == error->cap_error_code);
}

TEST_CASE("register incompatible contract AC-C-01")
{
    CapabilityStore store;
    CapabilityManifest manifest;
    manifest.capability_id = "custom.probe";
    manifest.name = "probe";
    manifest.contract_version = "2.0.0";
    manifest.provider_id = "probe@rk3588-01";
    manifest.permissions = {"sensor.read"};
    const auto saved = store.registerCapability(manifest);
    CHECK(!saved.routable);
    CHECK(saved.route_block_code.has_value());
    CHECK("E-CAP-1001" == *saved.route_block_code);
}