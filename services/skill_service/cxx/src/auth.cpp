/**
 * @file auth.cpp
 * @brief X-Auth-Scope 解析实现
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#include "htwos/skill/auth.hpp"

#include <sstream>

#include "htwos/skill/errors.hpp"

namespace htwos::skill {

std::set<std::string> parseScopes(const std::string& header_value)
{
    std::set<std::string> scopes;
    std::stringstream stream(header_value);
    std::string part = "";
    while (std::getline(stream, part, ',')) {
        const auto start = part.find_first_not_of(' ');
        if (start == std::string::npos) {
            continue;
        }
        const auto end = part.find_last_not_of(' ');
        scopes.insert(part.substr(start, end - start + 1));
    }
    return scopes;
}

void requireScope(const std::set<std::string>& scopes, const char* required)
{
    if (0 == scopes.count(required)) {
        throw SkillServiceError("E-SKILL-0403",
                                std::string("缺少权限 ") + required);
    }
}

}  // namespace htwos::skill