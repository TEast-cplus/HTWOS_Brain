/**
 * @file auth.hpp
 * @brief X-Auth-Scope 解析（契约 §2.6、§7.3 权限矩阵）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#ifndef HTWOS_SKILL_AUTH_HPP_H
#define HTWOS_SKILL_AUTH_HPP_H

#include <set>
#include <string>

namespace htwos::skill {

inline const char* const kScopeRead = "app.skill.read";
inline const char* const kScopeInvoke = "dev.skill.invoke";
inline const char* const kScopeControl = "app.skill.control";

std::set<std::string> parseScopes(const std::string& header_value);
void requireScope(const std::set<std::string>& scopes, const char* required);

}  // namespace htwos::skill

#endif  // HTWOS_SKILL_AUTH_HPP_H