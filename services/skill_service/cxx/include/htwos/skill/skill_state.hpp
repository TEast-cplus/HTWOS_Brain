/**
 * @file skill_state.hpp
 * @brief Skill 十四态状态机（契约 §2.4）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#ifndef HTWOS_SKILL_SKILL_STATE_HPP_H
#define HTWOS_SKILL_SKILL_STATE_HPP_H

#include <string_view>

#include "htwos/skill/errors.hpp"

namespace htwos::skill {

/** @brief 技能实例生命周期状态（与 JSON 枚举全大写蛇形一致） */
enum class SkillState {
    DISCOVERED,
    SELECTED,
    VALIDATING,
    READY,
    SCHEDULED,
    STARTING,
    RUNNING,
    WAITING,
    RECOVERING,
    CANCELING,
    SUCCEEDED,
    FAILED,
    CANCELED,
    REJECTED,
};

std::string_view toString(SkillState state);
SkillState parseState(std::string_view name);
bool isTerminal(SkillState state);
void assertTransition(SkillState current, SkillState target);

}  // namespace htwos::skill

#endif  // HTWOS_SKILL_SKILL_STATE_HPP_H