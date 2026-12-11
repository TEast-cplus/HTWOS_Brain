#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "htwos/intelligence/types.hpp"

namespace htwos::intelligence {

struct SkillValidatorConfig {
    std::string skill_base{"http://127.0.0.1:8301"};
    std::string auth_scope{"app.skill.read"};
    int timeout_sec{8};
};

class SkillValidator {
 public:
    explicit SkillValidator(SkillValidatorConfig config);

    bool validatePlanSkills(const std::string& robot_id,
                            const std::vector<PlanStep>& steps,
                            std::string& error_detail) const;

 private:
    SkillValidatorConfig m_config;
};

}  // namespace htwos::intelligence