/**
 * @file auth.cpp
 * @brief Scope 头解析与校验
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 */
#include "htwos/provider/auth.hpp"

#include <sstream>

#include "htwos/provider/errors.hpp"

namespace htwos::provider {

std::set<std::string> parseScopes(const std::string& header_value)
{
    std::set<std::string> scopes;
    std::stringstream stream(header_value);
    std::string part;
    while (std::getline(stream, part, ',')) {
        while (!part.empty() && ' ' == part.front()) {
            part.erase(part.begin());
        }
        while (!part.empty() && ' ' == part.back()) {
            part.pop_back();
        }
        if (!part.empty()) {
            scopes.insert(part);
        }
    }
    return scopes;
}

void requireScope(const std::set<std::string>& scopes, const char* required)
{
    if (scopes.find(required) == scopes.end()) {
        throw ProviderServiceError("E-PROV-0403");
    }
}

void requireAnyScope(const std::set<std::string>& scopes, const char* const* options,
                     int option_count)
{
    for (int idx = 0; idx < option_count; ++idx) {
        if (scopes.find(options[idx]) != scopes.end()) {
            return;
        }
    }
    throw ProviderServiceError("E-PROV-0403");
}

}  // namespace htwos::provider