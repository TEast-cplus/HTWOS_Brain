#include "htwos/gateway/task_proxy_client.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include <algorithm>
#include <vector>

extern "C" {
extern char** environ;
}

namespace htwos::gateway {

namespace {

void setSocketTimeouts(int fd, int read_timeout_sec)
{
    timeval tv{};
    tv.tv_sec = read_timeout_sec;
    tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
}

TaskProxyResponse parseHttpResponse(const std::string& raw)
{
    TaskProxyResponse out;
    const auto header_end = raw.find("\r\n\r\n");
    if (std::string::npos == header_end) {
        out.status = 502;
        out.body = R"({"success":false,"error":{"code":"E-GW-1002","message":"bad upstream response"}})";
        return out;
    }
    const std::string headers = raw.substr(0, header_end);
    out.body = raw.substr(header_end + 4);

    const auto status_line_end = headers.find("\r\n");
    const std::string status_line = headers.substr(0, status_line_end);
    if (status_line.size() > 12) {
        out.status = std::atoi(status_line.substr(9, 3).c_str());
    }
    const auto ct = headers.find("Content-Type:");
    if (std::string::npos != ct) {
        auto line_end = headers.find("\r\n", ct);
        std::string line = headers.substr(
            ct + 13, (std::string::npos == line_end ? headers.size()
                                                     : line_end) -
                         (ct + 13));
        while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) {
            line.erase(line.begin());
        }
        if (!line.empty()) {
            out.content_type = line;
        }
    }
    return out;
}

bool writeAll(int fd, const void* data, std::size_t len)
{
    const char* ptr = static_cast<const char*>(data);
    while (len > 0) {
        const ssize_t n = write(fd, ptr, len);
        if (n <= 0) {
            return false;
        }
        ptr += static_cast<std::size_t>(n);
        len -= static_cast<std::size_t>(n);
    }
    return true;
}

bool readAll(int fd, void* data, std::size_t len)
{
    char* ptr = static_cast<char*>(data);
    while (len > 0) {
        const ssize_t n = read(fd, ptr, len);
        if (n <= 0) {
            return false;
        }
        ptr += static_cast<std::size_t>(n);
        len -= static_cast<std::size_t>(n);
    }
    return true;
}

bool writeString(int fd, const std::string& value)
{
    const auto size = static_cast<std::uint32_t>(value.size());
    return writeAll(fd, &size, sizeof(size)) &&
           writeAll(fd, value.data(), value.size());
}

bool readString(int fd, std::string& value)
{
    std::uint32_t size = 0;
    if (!readAll(fd, &size, sizeof(size))) {
        return false;
    }
    if (size > 16 * 1024 * 1024) {
        return false;
    }
    value.resize(size);
    return readAll(fd, value.data(), value.size());
}

TaskProxyResponse forwardToTaskInProcess(const TaskServiceEndpoint& endpoint,
                                         const std::string& method,
                                         const std::string& path,
                                         const std::string& trace_id,
                                         const std::string& request_body,
                                         int read_timeout_sec)
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        throw std::runtime_error("socket failed");
    }
    setSocketTimeouts(fd, read_timeout_sec);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(endpoint.port));
    if (inet_pton(AF_INET, endpoint.host.c_str(), &addr.sin_addr) <= 0) {
        close(fd);
        throw std::runtime_error("invalid task host: " + endpoint.host);
    }
    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        close(fd);
        throw std::runtime_error(std::string("connect failed: ") +
                                 std::strerror(errno));
    }

    const std::string& payload = request_body;

    std::string request;
    request.reserve(192 + payload.size());
    request.append(method);
    request.append(" ");
    request.append(path);
    request.append(" HTTP/1.1\r\nHost: ");
    request.append(endpoint.host);
    request.append(":");
    request.append(std::to_string(endpoint.port));
    request.append("\r\nConnection: close\r\nAccept: application/json\r\n");
    if (!trace_id.empty()) {
        request.append("X-Trace-Id: ");
        request.append(trace_id);
        request.append("\r\n");
    }
    if ("POST" == method) {
        request.append("Content-Type: application/json\r\nContent-Length: ");
        request.append(std::to_string(payload.size()));
        request.append("\r\n");
    }
    request.append("\r\n");
    if ("POST" == method) {
        request.append(payload);
    }
    if (send(fd, request.data(), request.size(), 0) < 0) {
        close(fd);
        throw std::runtime_error("send failed");
    }

    constexpr std::size_t kMaxUpstreamBody = 8 * 1024 * 1024;
    std::string response;
    response.reserve(4096);
    char buffer[8192];
    for (;;) {
        const ssize_t n = recv(fd, buffer, sizeof(buffer), 0);
        if (n > 0) {
            const std::size_t chunk = static_cast<std::size_t>(n);
            if (response.size() + chunk > kMaxUpstreamBody) {
                close(fd);
                TaskProxyResponse out;
                out.status = 502;
                out.body =
                    R"({"success":false,"error":{"code":"E-GW-1003","message":"upstream response too large"}})";
                return out;
            }
            response.append(buffer, chunk);
        } else if (0 == n) {
            break;
        } else if (EINTR == errno) {
            continue;
        } else {
            break;
        }
    }
    close(fd);

    if (response.empty()) {
        TaskProxyResponse out;
        out.status = 503;
        out.body =
            R"({"success":false,"error":{"code":"E-GW-1001","message":"empty upstream response"}})";
        return out;
    }
    return parseHttpResponse(response);
}

bool streamFileToSocket(int sock_fd, const char* path, std::size_t size)
{
    const int fd = open(path, O_RDONLY);
    if (fd < 0) {
        return false;
    }
    std::size_t remaining = size;
    char buffer[8192];
    while (remaining > 0) {
        const std::size_t chunk =
            std::min(remaining, static_cast<std::size_t>(sizeof(buffer)));
        const ssize_t n = read(fd, buffer, chunk);
        if (n <= 0) {
            close(fd);
            return false;
        }
        const std::size_t got = static_cast<std::size_t>(n);
        if (!writeAll(sock_fd, buffer, got)) {
            close(fd);
            return false;
        }
        remaining -= got;
    }
    close(fd);
    return true;
}

TaskProxyResponse forwardToTaskWithBodyFileImpl(
    const TaskServiceEndpoint& endpoint,
    const std::string& path,
    const std::string& trace_id,
    const char* body_file_path,
    const std::size_t body_size,
    const int read_timeout_sec)
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        throw std::runtime_error("socket failed");
    }
    setSocketTimeouts(fd, read_timeout_sec);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(endpoint.port));
    if (inet_pton(AF_INET, endpoint.host.c_str(), &addr.sin_addr) <= 0) {
        close(fd);
        throw std::runtime_error("invalid task host: " + endpoint.host);
    }
    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        close(fd);
        throw std::runtime_error(std::string("connect failed: ") +
                                 std::strerror(errno));
    }

    std::string header;
    header.reserve(256);
    header.append("POST ");
    header.append(path);
    header.append(" HTTP/1.1\r\nHost: ");
    header.append(endpoint.host);
    header.append(":");
    header.append(std::to_string(endpoint.port));
    header.append("\r\nConnection: close\r\nAccept: application/json\r\n");
    if (!trace_id.empty()) {
        header.append("X-Trace-Id: ");
        header.append(trace_id);
        header.append("\r\n");
    }
    header.append("Content-Type: application/json\r\nContent-Length: ");
    header.append(std::to_string(body_size));
    header.append("\r\n\r\n");

    if (!writeAll(fd, header.data(), header.size()) ||
        !streamFileToSocket(fd, body_file_path, body_size)) {
        close(fd);
        throw std::runtime_error("send body to task failed");
    }

    constexpr std::size_t kMaxUpstreamBody = 8 * 1024 * 1024;
    std::string response;
    response.reserve(4096);
    char buffer[8192];
    for (;;) {
        const ssize_t n = recv(fd, buffer, sizeof(buffer), 0);
        if (n > 0) {
            const std::size_t chunk = static_cast<std::size_t>(n);
            if (response.size() + chunk > kMaxUpstreamBody) {
                close(fd);
                TaskProxyResponse out;
                out.status = 502;
                out.body =
                    R"({"success":false,"error":{"code":"E-GW-1003","message":"upstream response too large"}})";
                return out;
            }
            response.append(buffer, chunk);
        } else if (0 == n) {
            break;
        } else if (EINTR == errno) {
            continue;
        } else {
            break;
        }
    }
    close(fd);

    if (response.empty()) {
        TaskProxyResponse out;
        out.status = 503;
        out.body =
            R"({"success":false,"error":{"code":"E-GW-1001","message":"empty upstream response"}})";
        return out;
    }
    return parseHttpResponse(response);
}

TaskProxyResponse forwardToTaskViaCurl(const TaskServiceEndpoint& endpoint,
                                       const std::string& method,
                                       const std::string& path,
                                       const std::string& trace_id,
                                       const std::string& request_body,
                                       int read_timeout_sec)
{
    char body_tpl[] = "/tmp/htwos_gw_body_XXXXXX";
    bool body_tmp = false;
    if ("POST" == method) {
        const int body_fd = mkstemp(body_tpl);
        if (body_fd < 0) {
            throw std::runtime_error("mkstemp failed");
        }
        if (!request_body.empty() &&
            !writeAll(body_fd, request_body.data(), request_body.size())) {
            close(body_fd);
            unlink(body_tpl);
            throw std::runtime_error("write temp body failed");
        }
        close(body_fd);
        body_tmp = true;
    }

    int pipefd[2];
    if (pipe(pipefd) != 0) {
        if (body_tmp) {
            unlink(body_tpl);
        }
        throw std::runtime_error("pipe failed");
    }

    const std::string url = "http://" + endpoint.host + ":" +
                            std::to_string(endpoint.port) + path;
    const std::string trace_header = "X-Trace-Id: " + trace_id;
    const std::string data_arg = std::string("@") + body_tpl;

    posix_spawn_file_actions_t actions{};
    if (posix_spawn_file_actions_init(&actions) != 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        if (body_tmp) {
            unlink(body_tpl);
        }
        throw std::runtime_error("posix_spawn_file_actions_init failed");
    }
    posix_spawn_file_actions_addclose(&actions, pipefd[0]);
    posix_spawn_file_actions_adddup2(&actions, pipefd[1], STDOUT_FILENO);
    posix_spawn_file_actions_addclose(&actions, pipefd[1]);

    std::vector<std::string> arg_storage;
    arg_storage.reserve(16);
    arg_storage.push_back("curl");
    arg_storage.push_back("-sS");
    arg_storage.push_back("-m");
    arg_storage.push_back(std::to_string(std::max(read_timeout_sec, 5)));
    arg_storage.push_back("-X");
    arg_storage.push_back(method);
    if ("POST" == method) {
        arg_storage.push_back("-H");
        arg_storage.push_back("Content-Type: application/json");
        if (!trace_id.empty()) {
            arg_storage.push_back("-H");
            arg_storage.push_back(trace_header);
        }
        arg_storage.push_back("--data-binary");
        arg_storage.push_back(data_arg);
    } else if (!trace_id.empty()) {
        arg_storage.push_back("-H");
        arg_storage.push_back(trace_header);
    }
    arg_storage.push_back("-w");
    arg_storage.push_back("\n%{http_code}");
    arg_storage.push_back(url);

    std::vector<char*> argv;
    argv.reserve(arg_storage.size() + 1);
    for (auto& arg : arg_storage) {
        argv.push_back(arg.data());
    }
    argv.push_back(nullptr);

    pid_t child = 0;
    const int spawn_rc = posix_spawnp(
        &child, "curl", &actions, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&actions);
    if (spawn_rc != 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        if (body_tmp) {
            unlink(body_tpl);
        }
        throw std::runtime_error(std::string("posix_spawn curl failed: ") +
                                 std::strerror(spawn_rc));
    }

    close(pipefd[1]);
    std::string captured;
    char buffer[4096];
    for (;;) {
        const ssize_t n = read(pipefd[0], buffer, sizeof(buffer));
        if (n > 0) {
            captured.append(buffer, static_cast<std::size_t>(n));
        } else {
            break;
        }
    }
    close(pipefd[0]);
    waitpid(child, nullptr, 0);
    if (body_tmp) {
        unlink(body_tpl);
    }

    const auto last_nl = captured.rfind('\n');
    if (std::string::npos == last_nl || last_nl + 1 >= captured.size()) {
        throw std::runtime_error("curl proxy response malformed");
    }
    TaskProxyResponse out;
    out.status = std::atoi(captured.substr(last_nl + 1).c_str());
    out.body = captured.substr(0, last_nl);
    out.content_type = "application/json";
    return out;
}

}  // namespace

TaskProxyResponse forwardToTask(const TaskServiceEndpoint& endpoint,
                                const std::string& method,
                                const std::string& path,
                                const std::string& trace_id,
                                const std::string& request_body,
                                int read_timeout_sec)
{
    const bool force_curl = nullptr != std::getenv("HTWOS_GATEWAY_PROXY_CURL");
    const bool get_inprocess =
        nullptr != std::getenv("HTWOS_GATEWAY_GET_INPROCESS");
    // GET 默认 curl 子进程：同线程 socket 在 httplib worker 下会导致进程退出（见 gateway.log）
    if (force_curl || ("GET" == method && !get_inprocess)) {
        return forwardToTaskViaCurl(endpoint, method, path, trace_id,
                                    request_body, read_timeout_sec);
    }
    return forwardToTaskInProcess(endpoint, method, path, trace_id,
                                  request_body, read_timeout_sec);
}

TaskProxyResponse forwardToTaskWithBodyFile(const TaskServiceEndpoint& endpoint,
                                            const std::string& path,
                                            const std::string& trace_id,
                                            const char* body_file_path,
                                            const std::size_t body_size,
                                            const int read_timeout_sec)
{
    return forwardToTaskWithBodyFileImpl(endpoint, path, trace_id,
                                         body_file_path, body_size,
                                         read_timeout_sec);
}

}  // namespace htwos::gateway