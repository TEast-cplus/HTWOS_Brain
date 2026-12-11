/**
 * @file test_state_machine.cpp
 * @brief Skill 状态机单元测试
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include <gtest/gtest.h>

#include "htwos/skill/errors.hpp"
#include "htwos/skill/skill_state.hpp"

using htwos::skill::SkillServiceError;
using htwos::skill::SkillState;
using htwos::skill::assertTransition;
using htwos::skill::isTerminal;
using htwos::skill::toString;

TEST(SkillStateMachine, TerminalHasNoOutgoing)
{
    EXPECT_TRUE(isTerminal(SkillState::SUCCEEDED));
    EXPECT_THROW(assertTransition(SkillState::SUCCEEDED, SkillState::RUNNING),
                 SkillServiceError);
}

TEST(SkillStateMachine, ValidPathToRunning)
{
    auto state = SkillState::SELECTED;
    assertTransition(state, SkillState::VALIDATING);
    state = SkillState::VALIDATING;
    assertTransition(state, SkillState::READY);
    state = SkillState::READY;
    assertTransition(state, SkillState::SCHEDULED);
    state = SkillState::SCHEDULED;
    assertTransition(state, SkillState::STARTING);
    state = SkillState::STARTING;
    assertTransition(state, SkillState::RUNNING);
    EXPECT_EQ(toString(state), "RUNNING");
}