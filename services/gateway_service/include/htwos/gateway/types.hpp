/**
 * @file types.hpp
 * @brief robot-gateway（P01）常量与配置
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v1.0
 */
#ifndef HTWOS_GATEWAY_TYPES_HPP
#define HTWOS_GATEWAY_TYPES_HPP

#include <string>

namespace htwos::gateway {

inline constexpr char kServiceName[] = "robot-gateway";
inline constexpr char kServiceVersion[] = "1.0.6-cpp";
inline constexpr char kContractId[] = "gateway@1.0.0";

/** @brief 下游 Task 服务基址，可由环境变量 TASK_SERVICE_BASE_URL 覆盖 */
std::string defaultTaskBaseUrl();

struct TaskServiceEndpoint {
    std::string host{"127.0.0.1"};
    int port{8089};
};

/** @brief 解析 `http://host:port` 供 httplib::Client(host, port) 使用 */
TaskServiceEndpoint parseTaskServiceEndpoint(const std::string& base_url);

}  // namespace htwos::gateway

#endif  // HTWOS_GATEWAY_TYPES_HPP