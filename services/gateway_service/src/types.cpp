/**
 * @file types.cpp
 * @brief gateway 配置默认值
 */
#include "htwos/gateway/types.hpp"

#include <cstdlib>

namespace htwos::gateway {

std::string defaultTaskBaseUrl()
{
    if (const char* env = std::getenv("TASK_SERVICE_BASE_URL")) {
        return env;
    }
    return "http://127.0.0.1:8089";
}

TaskServiceEndpoint parseTaskServiceEndpoint(const std::string& base_url)
{
    TaskServiceEndpoint endpoint;
    const std::string scheme_marker = "://";
    std::size_t host_start = 0;
    if (const std::size_t scheme = base_url.find(scheme_marker);
        std::string::npos != scheme) {
        host_start = scheme + scheme_marker.size();
    }
    std::size_t host_end = base_url.size();
    if (const std::size_t path = base_url.find('/', host_start);
        std::string::npos != path) {
        host_end = path;
    }
    const std::string host_port =
        base_url.substr(host_start, host_end - host_start);
    if (const std::size_t colon = host_port.rfind(':');
        std::string::npos != colon) {
        endpoint.host = host_port.substr(0, colon);
        endpoint.port = std::atoi(host_port.substr(colon + 1).c_str());
    } else {
        endpoint.host = host_port.empty() ? "127.0.0.1" : host_port;
    }
    if (endpoint.port <= 0) {
        endpoint.port = 8089;
    }
    return endpoint;
}

}  // namespace htwos::gateway