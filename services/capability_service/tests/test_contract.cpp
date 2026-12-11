/**
 * @file test_contract.cpp
 * @brief §3.5 / §3.8 契约验收相关测试
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include <doctest/doctest.h>

#include "htwos/capability/router.hpp"
#include "htwos/capability/seed_data.hpp"
#include "htwos/capability/store.hpp"

using namespace htwos::capability;

TEST_CASE("AC-C frozen capability ids present")
{
    const auto manifests = defaultCapabilityManifests();
    REQUIRE(12 == static_cast<int>(manifests.size()));
    bool found_nav = false;
    for (const auto& manifest : manifests) {
        if ("navigation.goto" == manifest.capability_id) {
            found_nav = true;
            CHECK(CallMode::kAsyncHandle == manifest.call_mode);
            CHECK(QosClass::kFast == manifest.qos_class);
        }
    }
    CHECK(found_nav);
}

TEST_CASE("AC-C-04 routing steps order")
{
    CapabilityManifest manifest = defaultCapabilityManifests().front();
    RouteRequest request;
    request.caller_id = "skill.executor";
    request.caller_permissions =
        CapabilityStore::permissionsForCaller("skill.executor");
    const RouteResult result = routeCapability(manifest, request);
    REQUIRE(result.routable);
    REQUIRE(result.steps_passed.size() >= 6);
    CHECK("contract_version" == result.steps_passed[0]);
}

TEST_CASE("AC-C-03 rt_control without arm.lease blocked")
{
    CapabilityManifest manifest;
    for (const auto& item : defaultCapabilityManifests()) {
        if ("motion.execute_trajectory" == item.capability_id) {
            manifest = item;
            break;
        }
    }
    RouteRequest request;
    request.caller_permissions = {"sensor.read"};
    const RouteResult result = routeCapability(manifest, request);
    CHECK(!result.routable);
    CHECK(result.block_code.has_value());
    CHECK("E-CAP-1004" == *result.block_code);
}