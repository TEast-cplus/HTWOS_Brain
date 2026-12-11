#include "htwos/intelligence/skill_validator.hpp"

#include <cstdlib>
#include <unordered_map>

#include <httplib.h>

namespace htwos::intelligence {

SkillValidator::SkillValidator(SkillValidatorConfig config)
    : m_config(std::move(config))
{
    if (const char* url = std::getenv("HTWOS_SKILL_URL")) {
        m_config.skill_base = url;
    }
}

bool SkillValidator::validatePlanSkills(const std::string& robot_id,
                                        const std::vector<PlanStep>& steps,
                                        std::string& error_detail) const
{
    httplib::Client client(m_config.skill_base);
    client.set_read_timeout(m_config.timeout_sec, 0);
    httplib::Headers headers = {{"X-Auth-Scope", m_config.auth_scope}};

    const auto list_resp = client.Get(
        ("/v1/skills?robot_id=" + robot_id).c_str(), headers);
    if (!list_resp || list_resp->status < 200 || list_resp->status >= 300) {
        error_detail = "Skill Registry 不可达";
        return false;
    }
    nlohmann::json list =
        nlohmann::json::parse(list_resp->body, nullptr, false);
    if (list.is_discarded()) {
        error_detail = "Skill 列表解析失败";
        return false;
    }
    std::unordered_map<std::string, bool> available;
    if (list.contains("skills") && list["skills"].is_array()) {
        for (const auto& row : list["skills"]) {
            available[row.value("name", "")] = true;
        }
    }

    for (const auto& step : steps) {
        if (!available.contains(step.skill_id)) {
            const auto manifest_resp = client.Get(
                ("/v1/skills/" + step.skill_id).c_str(), headers);
            if (!manifest_resp || manifest_resp->status < 200 ||
                manifest_resp->status >= 300) {
                error_detail = "技能不可用: " + step.skill_id;
                return false;
            }
        }
    }
    return true;
}

}  // namespace htwos::intelligence