#ifndef HTWOS_GATEWAY_TASK_PROXY_CLIENT_HPP
#define HTWOS_GATEWAY_TASK_PROXY_CLIENT_HPP

#include <string>

#include "htwos/gateway/types.hpp"

namespace htwos::gateway {

struct TaskProxyResponse {
    int status{0};
    std::string body;
    std::string content_type{"application/json"};
};

/** @brief 同步 HTTP 转发（避免与 httplib Server 同进程使用 httplib Client 的不稳定组合） */
TaskProxyResponse forwardToTask(const TaskServiceEndpoint& endpoint,
                                const std::string& method,
                                const std::string& path,
                                const std::string& trace_id,
                                const std::string& request_body,
                                int read_timeout_sec);

/** @brief POST 体从磁盘流式发送，避免 httplib 聚合 body 后在同线程大块堆分配 */
TaskProxyResponse forwardToTaskWithBodyFile(const TaskServiceEndpoint& endpoint,
                                            const std::string& path,
                                            const std::string& trace_id,
                                            const char* body_file_path,
                                            std::size_t body_size,
                                            int read_timeout_sec);

}  // namespace htwos::gateway

#endif