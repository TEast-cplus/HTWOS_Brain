/**
 * @file util.hpp
 * @brief 时间与 ID 工具
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1.1
 */
#ifndef HTWOS_CAPABILITY_UTIL_HPP_H
#define HTWOS_CAPABILITY_UTIL_HPP_H

#include <string>

namespace htwos::capability {

int parseContractMajor(const std::string& contract_version);

/** @brief 当前 UTC 时间，ISO-8601 基本格式 */
std::string iso8601UtcNow();

/** @brief 生成 invocation_id 等 UUID v4 字符串 */
std::string generateUuidV4();

} // namespace htwos::capability

#endif // HTWOS_CAPABILITY_UTIL_HPP_H