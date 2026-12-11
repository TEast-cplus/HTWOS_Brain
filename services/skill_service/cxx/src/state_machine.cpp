/**
 * @file state_machine.cpp
 * @brief Skill 十四态迁移表（契约 §2.4）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#include "htwos/skill/skill_state.hpp"

#include <string>
#include <unordered_map>
#include <unordered_set>

namespace htwos::skill {

namespace {

const std::unordered_map<SkillState, std::unordered_set<SkillState>>
    kTransitions = {
        {SkillState::DISCOVERED, {SkillState::SELECTED}},
        {SkillState::SELECTED, {SkillState::VALIDATING}},
        {SkillState::VALIDATING,
         {SkillState::READY, SkillState::REJECTED}},
        {SkillState::READY, {SkillState::SCHEDULED}},
        {SkillState::SCHEDULED,
         {SkillState::STARTING, SkillState::REJECTED}},
        {SkillState::STARTING, {SkillState::RUNNING, SkillState::FAILED}},
        {SkillState::RUNNING,
         {SkillState::WAITING, SkillState::RECOVERING, SkillState::SUCCEEDED,
          SkillState::CANCELING, SkillState::FAILED}},
        {SkillState::WAITING,
         {SkillState::RUNNING, SkillState::RECOVERING,
          SkillState::CANCELING}},
        {SkillState::RECOVERING,
         {SkillState::RUNNING, SkillState::FAILED}},
        {SkillState::CANCELING,
         {SkillState::CANCELED, SkillState::FAILED}},
};

}  // namespace

std::string_view toString(SkillState state)
{
    switch (state) {
    case SkillState::DISCOVERED:
        return "DISCOVERED";
    case SkillState::SELECTED:
        return "SELECTED";
    case SkillState::VALIDATING:
        return "VALIDATING";
    case SkillState::READY:
        return "READY";
    case SkillState::SCHEDULED:
        return "SCHEDULED";
    case SkillState::STARTING:
        return "STARTING";
    case SkillState::RUNNING:
        return "RUNNING";
    case SkillState::WAITING:
        return "WAITING";
    case SkillState::RECOVERING:
        return "RECOVERING";
    case SkillState::CANCELING:
        return "CANCELING";
    case SkillState::SUCCEEDED:
        return "SUCCEEDED";
    case SkillState::FAILED:
        return "FAILED";
    case SkillState::CANCELED:
        return "CANCELED";
    case SkillState::REJECTED:
        return "REJECTED";
    }
    return "UNKNOWN";
}

SkillState parseState(std::string_view name)
{
    for (int i = 0; i <= static_cast<int>(SkillState::REJECTED); ++i) {
        const auto state = static_cast<SkillState>(i);
        if (toString(state) == name) {
            return state;
        }
    }
    throw SkillServiceError("E-SKILL-0420",
                            std::string("未知状态: ") + std::string(name));
}

bool isTerminal(SkillState state)
{
    return SkillState::SUCCEEDED == state || SkillState::FAILED == state ||
           SkillState::CANCELED == state || SkillState::REJECTED == state;
}

void assertTransition(SkillState current, SkillState target)
{
    if (isTerminal(current)) {
        throw SkillServiceError(
            "E-SKILL-0420",
            std::string("终态 ") + std::string(toString(current)) + " 不允许迁移");
    }
    const auto iter = kTransitions.find(current);
    if (kTransitions.end() == iter || 0 == iter->second.count(target)) {
        throw SkillServiceError(
            "E-SKILL-0420",
            std::string("非法迁移 ") + std::string(toString(current)) +
                " -> " + std::string(toString(target)));
    }
}

}  // namespace htwos::skill