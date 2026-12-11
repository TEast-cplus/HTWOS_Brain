/**
 * @file test_state_machine.cpp
 * @brief §4.4 状态机单元测试
 * @author wangml
 * @date 2026-12-07
 */
#include <gtest/gtest.h>

#include "htwos/provider/state_machine.hpp"

using namespace htwos::provider;

TEST(ProviderStateMachine, RegisteringToActive)
{
    EXPECT_TRUE(canTransition(Phase::kRegistering, Phase::kActive));
    EXPECT_FALSE(canTransition(Phase::kRegistering, Phase::kDraining));
}

TEST(ProviderStateMachine, ActiveToDraining)
{
    EXPECT_TRUE(canTransition(Phase::kActive, Phase::kDraining));
    EXPECT_TRUE(acceptsNewWork(Phase::kActive));
    EXPECT_FALSE(acceptsNewWork(Phase::kDraining));
}

TEST(ProviderStateMachine, DrainingInFlight)
{
    EXPECT_TRUE(acceptsInFlightWork(Phase::kDraining));
    EXPECT_FALSE(acceptsNewWork(Phase::kDraining));
}