/**
 * @file errors.hpp
 * @brief Capability 域错误码（§3.7、§0.6 ErrorCode）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#ifndef HTWOS_CAPABILITY_ERRORS_HPP_H
#define HTWOS_CAPABILITY_ERRORS_HPP_H

#include <nlohmann/json.hpp>
#include <string>

#include "htwos/capability/types.hpp"

namespace htwos::capability {

/** @brief §3.7 / §0.6 错误定义行 */
struct CapabilityErrorDef {
    int http_status;
    std::string code;
    std::string domain;
    int numeric;
    bool retryable;
    std::string default_detail;
    /** @brief 兼容旧版 HTTP 网关 error_code 字段 */
    std::string legacy_error_code;
};

const CapabilityErrorDef& lookupCapabilityError(const std::string& code);

/** @brief StoreError → E-CAP-* */
std::string storeErrorToCode(StoreError error);

const CapabilityErrorDef& lookupStoreError(StoreError error);

nlohmann::json errorBodyFromStore(StoreError error, const std::string& detail,
                                  const nlohmann::json& details = nullptr);

nlohmann::json errorBodyFromInfo(const StoreErrorInfo& info,
                                 const nlohmann::json& details = nullptr);

nlohmann::json errorBodyFromCode(const std::string& code,
                                 const std::string& detail,
                                 const nlohmann::json& details = nullptr);

} // namespace htwos::capability

#endif // HTWOS_CAPABILITY_ERRORS_HPP_H