/**
 * @file http_access_log.hpp
 * @brief HTTP 请求/响应分两行打日志，与「内部」处理区分
 */
#ifndef HTWOS_COMMON_HTTP_ACCESS_LOG_HPP_H
#define HTWOS_COMMON_HTTP_ACCESS_LOG_HPP_H

#include <algorithm>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <httplib.h>

#include "htwos/common/trace_log.hpp"

namespace htwos::common {

constexpr const char* kHtwosLogSeqHeader = "X-Htwos-Log-Seq";

/** @brief 日志单行内压缩空白，过长截断 */
inline std::string sanitizeLogToken(std::string_view text, std::size_t max_len = 512)
{
    if (text.empty()) {
        return "-";
    }
    std::string out;
    out.reserve(std::min(text.size(), max_len) + 3);
    for (const char raw : text) {
        if (out.size() >= max_len) {
            out.append("...");
            return out;
        }
        const auto c = static_cast<unsigned char>(raw);
        if ('\n' == raw || '\r' == raw || '\t' == raw) {
            out.push_back(' ');
        } else if (c >= 32) {
            out.push_back(raw);
        }
    }
    return out;
}

/** @brief 查询参数按 key 字典序，稳定输出 a=1&b=2 */
inline std::string formatHttpQueryParams(const httplib::Request& request)
{
    if (request.params.empty()) {
        return "-";
    }
    std::map<std::string, std::vector<std::string>> grouped;
    for (const auto& entry : request.params) {
        grouped[entry.first].push_back(entry.second);
    }
    std::ostringstream oss;
    bool first = true;
    for (const auto& group : grouped) {
        for (const auto& value : group.second) {
            if (!first) {
                oss << '&';
            }
            first = false;
            oss << group.first << '='
                << sanitizeLogToken(value, 128);
        }
    }
    const auto text = oss.str();
    return text.empty() ? std::string("-") : text;
}

inline std::string ensureHttpLogSeq(const httplib::Request& request)
{
    auto seq = request.get_header_value(kHtwosLogSeqHeader);
    if (!seq.empty()) {
        return seq;
    }
    seq = makeLogSeq();
    const_cast<httplib::Request&>(request).set_header(kHtwosLogSeqHeader, seq);
    return seq;
}

inline std::vector<LogField> httpPeerFields(const httplib::Request& request)
{
    return {{"log_seq",
             logDisplayValue(request.get_header_value(kHtwosLogSeqHeader))},
            {"client_ip",
             logDisplayValue(request.remote_addr.empty()
                                 ? std::string_view("-")
                                 : request.remote_addr)},
            {"client_port",
             request.remote_port >= 0 ? std::to_string(request.remote_port)
                                      : "-"},
            {"local_port",
             request.local_port >= 0 ? std::to_string(request.local_port)
                                     : "-"},
            {"method", logDisplayValue(request.method)},
            {"path", logDisplayValue(request.path)},
            {"query", formatHttpQueryParams(request)},
            {"trace_id",
             logDisplayValue(request.get_header_value("X-Trace-Id"))},
            {"request_id",
             logDisplayValue(request.get_header_value("X-Request-Id"))}};
}

inline void traceHttpRequest(std::string_view service_cn,
                             const httplib::Request& request,
                             const std::vector<LogField>& extra = {})
{
    const auto seq = ensureHttpLogSeq(request);
    auto fields = httpPeerFields(request);
    fields.front().second = seq;
    {
        const auto content_length = request.get_header_value("Content-Length");
        if (!content_length.empty()) {
            fields.emplace_back("body_len", content_length);
        } else if (!request.body.empty()) {
            fields.emplace_back("body_len", std::to_string(request.body.size()));
        }
        constexpr std::size_t kMaxBodyLogBytes = 4096;
        if (!request.body.empty() &&
            request.body.size() <= kMaxBodyLogBytes) {
            fields.emplace_back("body", sanitizeLogToken(request.body, 384));
        }
    }
    fields.insert(fields.end(), extra.begin(), extra.end());
    traceLog(LogLevel::Info, service_cn, ChainPhase::Entry, "入站",
             fields, LogCategory::HttpRequest);
}

inline LogLevel httpResponseLevel(int status)
{
    if (status >= 500) {
        return LogLevel::Error;
    }
    if (status >= 400) {
        return LogLevel::Warn;
    }
    return LogLevel::Info;
}

inline void traceHttpResponse(std::string_view service_cn,
                              const httplib::Request& request,
                              const httplib::Response& response,
                              const std::vector<LogField>& extra = {})
{
    auto fields = httpPeerFields(request);
    fields.emplace_back("status", std::to_string(response.status));
    fields.emplace_back("resp_len", std::to_string(response.body.size()));
    fields.insert(fields.end(), extra.begin(), extra.end());
    traceLog(httpResponseLevel(response.status), service_cn, ChainPhase::Exit,
             "出站", fields, LogCategory::HttpResponse);
}

/**
 * @brief 挂载 HTTP 日志：pre_routing 打「HTTP请求」，logger 打「HTTP响应」
 *
 * 内部业务（调度/规划等）仍用 traceLog(..., LogCategory::Internal)。
 */
inline void attachHttpAccessLogger(httplib::Server& server,
                                   std::string service_cn)
{
    server.set_pre_routing_handler(
        [service = service_cn](const httplib::Request& request,
                               httplib::Response&) {
            traceHttpRequest(service, request);
            return httplib::Server::HandlerResponse::Unhandled;
        });
    server.set_logger([service = std::move(service_cn)](
                          const httplib::Request& request,
                          const httplib::Response& response) {
        traceHttpResponse(service, request, response);
    });
}

}  // namespace htwos::common

#endif  // HTWOS_COMMON_HTTP_ACCESS_LOG_HPP_H