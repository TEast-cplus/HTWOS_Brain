/**
 * @file registry.cpp
 * @brief SkillRegistry：Manifest 校验与离线缓存
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#include "htwos/skill/registry.hpp"

#include <algorithm>
#include <fstream>
#include <regex>

#include "htwos/skill/errors.hpp"

namespace htwos::skill {

namespace {

const std::regex kSkillNameRe("^[a-z][a-z0-9_]*$");

}  // namespace

SkillRegistry::SkillRegistry(std::filesystem::path manifest_dir)
    : m_manifest_dir(std::move(manifest_dir))
{
    if (!std::filesystem::is_directory(m_manifest_dir)) {
        throw SkillServiceError(
            "E-SKILL-0501",
            "Manifest 目录不存在: " + m_manifest_dir.string());
    }
    for (const auto& entry :
         std::filesystem::directory_iterator(m_manifest_dir)) {
        if (".json" != entry.path().extension()) {
            continue;
        }
        std::ifstream input(entry.path());
        nlohmann::json manifest = nlohmann::json::parse(input);
        registerManifest(std::move(manifest),
                           entry.path().filename().string());
    }
}

void SkillRegistry::registerManifest(nlohmann::json manifest,
                                     const std::string& source)
{
    const auto name = manifest.value("skill_name", "");
    if (name.empty() || !std::regex_match(name, kSkillNameRe)) {
        throw SkillServiceError("E-SKILL-0501", "skill_name 非法",
                                {{"source", source}});
    }
    // AC-S-01：无 test_hooks 拒绝注册
    if (!manifest.contains("test_hooks") || manifest["test_hooks"].is_null() ||
        (manifest["test_hooks"].is_object() &&
         manifest["test_hooks"].empty())) {
        throw SkillServiceError(
            "E-SKILL-0501", "未声明 test_hooks 的技能不允许注册（AC-S-01）",
            {{"skill_name", name}, {"source", source}});
    }
    for (const char* key :
         {"input_schema", "output_schema", "permissions", "timeouts",
          "recovery"}) {
        if (!manifest.contains(key)) {
            throw SkillServiceError(
                "E-SKILL-0501",
                std::string("Manifest 缺少字段 ") + key,
                {{"skill_name", name}});
        }
    }
    const auto& recovery = manifest["recovery"];
    if (!recovery.is_array() || recovery.empty() ||
        "escalate_to_agent" != recovery.back().value("action", "")) {
        throw SkillServiceError(
            "E-SKILL-0501", "recovery 最后一步必须是 escalate_to_agent",
            {{"skill_name", name}});
    }
    m_manifests[name] = std::move(manifest);
}

std::vector<nlohmann::json> SkillRegistry::listSkills(
    const std::set<std::string>& scopes, const std::string& robot_id) const
{
    std::vector<nlohmann::json> output;
    for (const auto& item : m_manifests) {
        if (!authorized(item.second, scopes)) {
            continue;
        }
        if (!robot_id.empty() && !bodyCompatible(item.second, robot_id)) {
            continue;
        }
        output.push_back(item.second);
    }
    return output;
}

const nlohmann::json& SkillRegistry::getManifest(
    const std::string& skill_name) const
{
    const auto iter = m_manifests.find(skill_name);
    if (m_manifests.end() == iter) {
        throw SkillServiceError("E-SKILL-0404",
                                "技能 " + skill_name + " 不存在");
    }
    return iter->second;
}

void SkillRegistry::validateSchemaBasic(const nlohmann::json& schema,
                                        const nlohmann::json& value)
{
    if (!value.is_object()) {
        throw SkillServiceError("E-SKILL-0501", "input 必须是 object");
    }
    if (schema.contains("required") && schema["required"].is_array()) {
        for (const auto& required : schema["required"]) {
            const auto key = required.get<std::string>();
            if (!value.contains(key)) {
                throw SkillServiceError("E-SKILL-0501",
                                        "缺少必填字段: " + key);
            }
        }
    }
    if (schema.contains("properties") && schema["properties"].is_object()) {
        for (auto it = value.begin(); it != value.end(); ++it) {
            if (!schema["properties"].contains(it.key())) {
                continue;
            }
            const auto& prop = schema["properties"][it.key()];
            if (prop.contains("enum") && prop["enum"].is_array()) {
                bool matched = false;
                for (const auto& enum_val : prop["enum"]) {
                    if (enum_val == it.value()) {
                        matched = true;
                        break;
                    }
                }
                if (!matched) {
                    throw SkillServiceError("E-SKILL-0501",
                                            "字段枚举不匹配: " + it.key());
                }
            }
            if ("number" == prop.value("type", "") && it.value().is_number()) {
                if (prop.contains("minimum") &&
                    it.value().get<double>() <
                        prop["minimum"].get<double>()) {
                    throw SkillServiceError(
                        "E-SKILL-0501", "字段低于 minimum: " + it.key());
                }
                if (prop.contains("maximum") &&
                    it.value().get<double>() >
                        prop["maximum"].get<double>()) {
                    throw SkillServiceError(
                        "E-SKILL-0501", "字段高于 maximum: " + it.key());
                }
            }
        }
    }
}

void SkillRegistry::validateInput(const std::string& skill_name,
                                  const nlohmann::json& input) const
{
    const auto& manifest = getManifest(skill_name);
    validateSchemaBasic(manifest.at("input_schema"), input);
}

void SkillRegistry::checkPreconditions(const std::string& skill_name,
                                       const nlohmann::json& context) const
{
    const auto& manifest = getManifest(skill_name);
    if (!manifest.contains("preconditions")) {
        return;
    }
    for (const auto& cond : manifest["preconditions"]) {
        if (cond.value("optional", false)) {
            continue;
        }
        const auto id = cond.value("id", "unknown");
        const bool ok = context.value(id, cond.value("default_ok", false));
        if (!ok) {
            throw SkillServiceError("E-SKILL-0502",
                                    "前置条件不满足: " + id);
        }
    }
}

bool SkillRegistry::verifyPostconditions(
    const std::string& skill_name, const nlohmann::json& context) const
{
    const auto& manifest = getManifest(skill_name);
    if (!manifest.contains("postconditions")) {
        return true;
    }
    for (const auto& cond : manifest["postconditions"]) {
        if (cond.value("optional", false)) {
            continue;
        }
        const auto id = cond.value("id", "unknown");
        if (!context.value(id, false)) {
            return false;
        }
    }
    return true;
}

std::string SkillRegistry::pickStrategy(
    const std::string& skill_name, const std::string& prefer,
    const std::map<std::string, bool>& capabilities_ready) const
{
    const auto& manifest = getManifest(skill_name);
    std::vector<nlohmann::json> strategies;
    if (manifest.contains("execution") &&
        manifest["execution"].contains("strategies")) {
        for (const auto& strategy : manifest["execution"]["strategies"]) {
            strategies.push_back(strategy);
        }
    }
    std::sort(strategies.begin(), strategies.end(),
              [](const nlohmann::json& lhs, const nlohmann::json& rhs) {
                  return lhs.value("priority", 100) <
                         rhs.value("priority", 100);
              });
    if (!prefer.empty()) {
        for (const auto& strategy : strategies) {
            if (strategy.value("name", "") == prefer) {
                return prefer;
            }
        }
    }
    for (const auto& strategy : strategies) {
        const auto& strategy_requires =
            strategy.value("requires", nlohmann::json::object());
        const auto cap = strategy_requires.value("capability", "");
        const auto model = strategy_requires.value("model_ready", "");
        if (!cap.empty() && 0 == capabilities_ready.count(cap)) {
            continue;
        }
        if (!cap.empty() && capabilities_ready.count(cap) &&
            !capabilities_ready.at(cap)) {
            continue;
        }
        if (!model.empty() &&
            (0 == capabilities_ready.count(model) ||
             !capabilities_ready.at(model))) {
            continue;
        }
        return strategy.at("name").get<std::string>();
    }
    if (!strategies.empty()) {
        return strategies.back().at("name").get<std::string>();
    }
    throw SkillServiceError("E-SKILL-0504", "无可用执行策略");
}

bool SkillRegistry::authorized(const nlohmann::json& manifest,
                                const std::set<std::string>& scopes)
{
    std::set<std::string> perms;
    if (manifest.contains("permissions") &&
        manifest["permissions"].is_array()) {
        for (const auto& perm : manifest["permissions"]) {
            perms.insert(perm.get<std::string>());
        }
    }
    if (perms.empty()) {
        return true;
    }
    if (0 < scopes.count("dev.skill.invoke") ||
        0 < scopes.count("admin.skill.all")) {
        return true;
    }
    if (0 < scopes.count("app.skill.read")) {
        return true;
    }
    for (const auto& perm : perms) {
        if (0 < scopes.count(perm)) {
            return true;
        }
    }
    return false;
}

bool SkillRegistry::bodyCompatible(const nlohmann::json& manifest,
                                   const std::string& body_id)
{
    if (!manifest.contains("body_compatibility")) {
        return true;
    }
    const auto& body = manifest["body_compatibility"];
    if (!body.contains("body_ids") || !body["body_ids"].is_array() ||
        body["body_ids"].empty()) {
        return true;
    }
    for (const auto& id : body["body_ids"]) {
        if (id.get<std::string>() == body_id) {
            return true;
        }
    }
    return false;
}

}  // namespace htwos::skill