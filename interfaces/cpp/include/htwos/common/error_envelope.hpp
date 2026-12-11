/**
 * @file error_envelope.hpp
 * @brief 统一错误响应语义（HTW-ROS-STD-001 §3.2 API-008）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v1.0
 */
#ifndef HTWOS_COMMON_ERROR_ENVELOPE_HPP
#define HTWOS_COMMON_ERROR_ENVELOPE_HPP

#include <string>

namespace htwos::common {

/** @brief 错误域标识，与各领域 error_code 组合供机器解析 */
enum class ErrorDomain {
    Task,
    Skill,
    Capability,
    Model,
    Safety,
    Platform,
    Gateway,
    Data,
};

const char* toString(ErrorDomain domain);

}  // namespace htwos::common

#endif  // HTWOS_COMMON_ERROR_ENVELOPE_HPP