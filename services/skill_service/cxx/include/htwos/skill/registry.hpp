/**
 * @file registry.hpp
 * @brief Skill Manifest 本地注册表（控制面缓存，AC-S-02）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#ifndef HTWOS_SKILL_REGISTRY_HPP_H
#define HTWOS_SKILL_REGISTRY_HPP_H

#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace htwos::skill {

/**
 * @class SkillRegistry
 * @brief 启动加载 Manifest；执行期不访问外部 Registry
 */
class SkillRegistry {
 public:
    explicit SkillRegistry(std::filesystem::path manifest_dir);

    std::vector<nlohmann::json> listSkills(
        const std::set<std::string>& scopes,
        const std::string& robot_id = {}) const;
    const nlohmann::json& getManifest(const std::string& skill_name) const;
    void validateInput(const std::string& skill_name,
                       const nlohmann::json& input) const;
    void checkPreconditions(const std::string& skill_name,
                            const nlohmann::json& context) const;
    bool verifyPostconditions(const std::string& skill_name,
                              const nlohmann::json& context) const;
    std::string pickStrategy(
        const std::string& skill_name, const std::string& prefer,
        const std::map<std::string, bool>& capabilities_ready) const;

 private:
    void registerManifest(nlohmann::json manifest, const std::string& source);
    static bool authorized(const nlohmann::json& manifest,
                           const std::set<std::string>& scopes);
    static bool bodyCompatible(const nlohmann::json& manifest,
                               const std::string& body_id);
    static void validateSchemaBasic(const nlohmann::json& schema,
                                    const nlohmann::json& value);

    std::filesystem::path m_manifest_dir;
    std::map<std::string, nlohmann::json> m_manifests;
};

}  // namespace htwos::skill

#endif  // HTWOS_SKILL_REGISTRY_HPP_H