/**
 * @file iskill.hpp
 * @brief 进程内 Skill 插件 ABI 骨架（契约 §2.3 ISkill）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#ifndef HTWOS_SKILL_ISKILL_HPP_H
#define HTWOS_SKILL_ISKILL_HPP_H

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

#include "htwos/skill/skill_state.hpp"

namespace htwos::skill {

enum class Outcome : std::uint8_t {
    OK,
    RETRY,
    RECOVER,
    ESCALATE,
    FAIL,
};

struct ProgressUpdate {
    double progress = 0.0;
    std::string message;
};

/**
 * @class ISkill
 * @brief VLA/传统路线共用的 Tick 驱动接口（铁律 R3）
 */
class ISkill {
 public:
    virtual ~ISkill() = default;

    virtual void configure(const nlohmann::json& cfg,
                           const nlohmann::json& body_manifest) = 0;
    virtual void validate(const nlohmann::json& input) = 0;

    virtual void prepare(const nlohmann::json& world_snapshot) = 0;
    virtual Outcome tick(const nlohmann::json& observation,
                         const nlohmann::json& action_feedback) = 0;
    virtual Outcome verify(const nlohmann::json& world_snapshot) = 0;

    virtual void cancel(const std::string& reason) = 0;
    virtual void pause(const std::string& hint) = 0;
    virtual void resume() = 0;
    virtual void teardown() = 0;

    virtual SkillState status() const = 0;
    virtual void emitProgress(const ProgressUpdate& update) = 0;
};

}  // namespace htwos::skill

#endif  // HTWOS_SKILL_ISKILL_HPP_H