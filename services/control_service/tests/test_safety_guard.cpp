#include <gtest/gtest.h>

#include "htwos/control/action_pipeline.hpp"

TEST(SafetyGuard, rejectsOverspeed)
{
    nlohmann::json chunk = {
        {"coordinate_frame", "base_link"},
        {"validity_duration_ms", 500},
        {"issued_at", {{"monotonic_ns", 1'000'000'000LL}}},
        {"target_state", {{"linear_velocity_mps", 3.0}}}};
    ValidateOptions options;
    options.now_monotonic_ns = 1'100'000'000LL;
    options.use_now_monotonic_ns = true;
    const auto verdict = htwos::control::validateActionChunk(
        chunk, htwos::control::SafetyState::Normal, options);
    EXPECT_FALSE(verdict["allowed"].get<bool>());
    EXPECT_EQ("E-SAF-0003",
                verdict["error"]["code"].get<std::string>());
}

TEST(SafetyGuard, rejectsWhenEstop)
{
    nlohmann::json chunk = {{"coordinate_frame", "base_link"},
                            {"validity_duration_ms", 500},
                            {"issued_at", {{"monotonic_ns", 0}}}};
    const auto verdict = htwos::control::validateActionChunk(
        chunk, htwos::control::SafetyState::EmergencyStop);
    EXPECT_FALSE(verdict["allowed"].get<bool>());
}

TEST(ActionPipeline, rejectsStaleChunk)
{
    nlohmann::json chunk = {
        {"coordinate_frame", "base_link"},
        {"validity_duration_ms", 100},
        {"issued_at", {{"monotonic_ns", 1'000'000'000LL}}}};
    ValidateOptions options;
    options.now_monotonic_ns = 1'200'000'000LL;
    options.use_now_monotonic_ns = true;
    const auto verdict = htwos::control::validateActionChunk(
        chunk, htwos::control::SafetyState::Normal, options);
    EXPECT_FALSE(verdict["allowed"].get<bool>());
    EXPECT_EQ("E-SAF-0008",
                verdict["error"]["code"].get<std::string>());
}

TEST(ActionPipeline, limitedModeLowerSpeedCap)
{
    nlohmann::json chunk = {
        {"coordinate_frame", "base_link"},
        {"validity_duration_ms", 500},
        {"issued_at", {{"monotonic_ns", 0}}},
        {"target_state", {{"linear_velocity_mps", 1.0}}}};
    const auto verdict = htwos::control::validateActionChunk(
        chunk, htwos::control::SafetyState::Limited);
    EXPECT_FALSE(verdict["allowed"].get<bool>());
}

TEST(ActionPipeline, adaptFillsIssuedAt)
{
    const auto now = htwos::control::steadyMonotonicNs();
    nlohmann::json proposal = {{"target_state", {{"linear_velocity_mps", 0.0}}}};
    const auto chunk = htwos::control::adaptActionProposal(proposal, now);
    EXPECT_TRUE(chunk.contains("issued_at"));
    EXPECT_TRUE(chunk.contains("coordinate_frame"));
    ValidateOptions options;
    options.now_monotonic_ns = now;
    options.use_now_monotonic_ns = true;
    const auto verdict = htwos::control::validateActionChunk(
        chunk, htwos::control::SafetyState::Normal, options);
    EXPECT_TRUE(verdict["allowed"].get<bool>());
}