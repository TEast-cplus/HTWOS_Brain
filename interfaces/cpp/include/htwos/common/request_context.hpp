/**
 * @file request_context.hpp
 * @brief 公共请求上下文 — 转发至 Protobuf 权威类型（htwos.common.v1.RequestContext）
 *
 * 勿在本文件或业务模块中重新定义 RequestContext 字段。
 * @see htwos/contract/v1/common.hpp
 */
#ifndef HTWOS_COMMON_REQUEST_CONTEXT_HPP
#define HTWOS_COMMON_REQUEST_CONTEXT_HPP

#include "htwos/contract/v1/common.hpp"

namespace htwos::common {

using RequestContext = contract::v1::RequestContext;

inline constexpr char kDefaultSchemaVersion[] = "1.0.0";

}  // namespace htwos::common

#endif  // HTWOS_COMMON_REQUEST_CONTEXT_HPP