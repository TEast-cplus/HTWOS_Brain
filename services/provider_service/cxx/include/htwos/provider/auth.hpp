/**
 * @file auth.hpp
 * @brief X-Auth-Scope 权限解析（管理面 MVP）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 */
#ifndef HTWOS_PROVIDER_AUTH_HPP_H
#define HTWOS_PROVIDER_AUTH_HPP_H

#include <set>
#include <string>

namespace htwos::provider {

inline const char* const kScopeProviderRead[] = {
    "app.provider.read", "dev.provider.register"};
inline const char* kScopeProviderRegister = "dev.provider.register";
inline const char* kScopeProviderControl = "dev.provider.control";
inline const char* kScopeLeaseAcquire = "dev.lease.acquire";
inline const char* kScopeHalRead = "app.hal.read";
inline const char* kScopeHalAccess = "dev.hal.access";

std::set<std::string> parseScopes(const std::string& header_value);
void requireScope(const std::set<std::string>& scopes, const char* required);
void requireAnyScope(const std::set<std::string>& scopes, const char* const* options,
                     int option_count);

}  // namespace htwos::provider

#endif  // HTWOS_PROVIDER_AUTH_HPP_H