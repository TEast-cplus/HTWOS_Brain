/**
 * @file trace_log.hpp
 * @brief HTWOS 统一链路日志（毫秒精度、中文、固定行格式）
 *
 * 行格式：
 * [时间] | 级别 | 服务 | 类别 | 阶段 | 中文摘要 | 键值对...
 *
 * 类别：HTTP请求 / HTTP响应 / 内部（见 LogCategory）
 *
 * 示例：
 * [2026-12-08 08:41:23.456] | INFO | P01网关 | 入口 | 收到创建任务请求 |
 * trace_id=trace-it14 robot_id=r-gw-e2e
 */
#ifndef HTWOS_COMMON_TRACE_LOG_HPP_H
#define HTWOS_COMMON_TRACE_LOG_HPP_H

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <clocale>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "htwos/common/trace_file_sink.hpp"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace htwos::common {

/** @brief 日志级别 */
enum class LogLevel : std::uint8_t {
    Debug = 0,
    Info = 1,
    Warn = 2,
    Error = 3,
};

/** @brief 日志类别：区分 HTTP 入站、HTTP 出站与进程内逻辑 */
enum class LogCategory : std::uint8_t {
    HttpRequest = 0,
    HttpResponse = 1,
    Internal = 2,
};

/** @brief 主链路阶段（中文输出） */
enum class ChainPhase : std::uint8_t {
    Entry,
    Plan,
    Schedule,
    Skill,
    Capability,
    Safety,
    Exit,
    Fail,
};

inline std::string_view levelText(LogLevel level)
{
    switch (level) {
    case LogLevel::Debug:
        return "DEBUG";
    case LogLevel::Info:
        return "INFO";
    case LogLevel::Warn:
        return "WARN";
    case LogLevel::Error:
        return "ERROR";
    }
    return "INFO";
}

inline std::string_view categoryTextCn(LogCategory category)
{
    switch (category) {
    case LogCategory::HttpRequest:
        return "HTTP请求";
    case LogCategory::HttpResponse:
        return "HTTP响应";
    case LogCategory::Internal:
        return "内部";
    }
    return "内部";
}

inline std::string_view phaseTextCn(ChainPhase phase)
{
    switch (phase) {
    case ChainPhase::Entry:
        return "入口";
    case ChainPhase::Plan:
        return "规划";
    case ChainPhase::Schedule:
        return "调度";
    case ChainPhase::Skill:
        return "技能";
    case ChainPhase::Capability:
        return "能力";
    case ChainPhase::Safety:
        return "安全";
    case ChainPhase::Exit:
        return "出口";
    case ChainPhase::Fail:
        return "失败";
    }
    return "未知";
}

inline LogLevel logLevelFromEnv()
{
    const char* value = std::getenv("HTWOS_LOG_LEVEL");
    if (!value || !*value) {
        return LogLevel::Info;
    }
    const std::string text(value);
    if ("DEBUG" == text || "debug" == text) {
        return LogLevel::Debug;
    }
    if ("WARN" == text || "warn" == text) {
        return LogLevel::Warn;
    }
    if ("ERROR" == text || "error" == text) {
        return LogLevel::Error;
    }
    return LogLevel::Info;
}

inline bool shouldLog(LogLevel level)
{
    static const LogLevel kMin = logLevelFromEnv();
    return static_cast<int>(level) >= static_cast<int>(kMin);
}

inline std::string formatLocalTimeMs()
{
    using clock = std::chrono::system_clock;
    const auto now = clock::now();
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        now.time_since_epoch()) %
                    1000;
    const std::time_t sec = clock::to_time_t(now);
    std::tm local_tm{};
#if defined(_WIN32)
    localtime_s(&local_tm, &sec);
#else
    localtime_r(&sec, &local_tm);
#endif
    std::ostringstream oss;
    oss << std::put_time(&local_tm, "%Y-%m-%d %H:%M:%S") << '.'
        << std::setw(3) << std::setfill('0') << ms.count();
    return oss.str();
}

using LogField = std::pair<std::string, std::string>;

/** @brief 空字符串在日志中显示为 "-"，避免 key= 悬空 */
inline std::string logDisplayValue(std::string_view text)
{
    return text.empty() ? std::string("-") : std::string(text);
}

/** @brief 将可空 C 字符串转为 string_view（nullptr 视为空，不构造非法 view） */
inline std::string_view logCStringView(const char* text)
{
    return text ? std::string_view(text) : std::string_view{};
}

/** @brief 日志用短文本：去控制符、过长截断（任务目标/用户输入等） */
inline std::string clipLogText(std::string_view text,
                                std::size_t max_len = 160)
{
    if (text.empty()) {
        return "-";
    }
    std::string out;
    out.reserve(std::min(text.size(), max_len) + 4);
    for (const char raw : text) {
        if (out.size() >= max_len) {
            out.append("...");
            break;
        }
        const auto c = static_cast<unsigned char>(raw);
        if ('\n' == raw || '\r' == raw || '\t' == raw) {
            out.push_back(' ');
        } else if (c >= 32) {
            out.push_back(raw);
        }
    }
    return out.empty() ? std::string("-") : out;
}

/** @brief 构造键值字段，键/值为空时分别用 ? / - 占位 */
inline LogField makeLogField(std::string_view key, std::string_view value)
{
    return {logDisplayValue(key.empty() ? std::string_view("?") : key),
            logDisplayValue(value)};
}

/** @brief 同一 HTTP 事务的请求/响应日志关联 ID */
inline std::string makeLogSeq()
{
    static std::atomic<std::uint64_t> counter{0};
    return "log-" + std::to_string(++counter);
}

inline bool stderrIsInteractive()
{
#if defined(_WIN32)
    return _isatty(_fileno(stderr)) != 0;
#else
    return isatty(fileno(stderr)) != 0;
#endif
}

/**
 * @brief 一次性配置：Windows 控制台 UTF-8；Linux 尽量使用 UTF-8 locale
 */
inline void ensureLogOutputEncoding()
{
    static std::once_flag once;
    std::call_once(once, []() {
#if defined(_WIN32)
        if (stderrIsInteractive()) {
            SetConsoleOutputCP(CP_UTF8);
            SetConsoleCP(CP_UTF8);
        }
#else
        if (!std::setlocale(LC_CTYPE, "C.UTF-8")) {
            (void)std::setlocale(LC_CTYPE, "en_US.UTF-8");
        }
#endif
    });
}

/** @brief 以 UTF-8 原始字节写 stderr，避免 iostream 在 Windows 下按 ANSI 转码导致乱码 */
inline void writeLogLineUtf8(const std::string& line)
{
    ensureLogOutputEncoding();
    if (!line.empty()) {
        std::fwrite(line.data(), 1, line.size(), stderr);
    }
    const char newline = '\n';
    std::fwrite(&newline, 1, 1, stderr);
    std::fflush(stderr);
    TraceFileSink::instance().writeLine(line);
}

inline void appendFields(std::ostream& os, const std::vector<LogField>& fields)
{
    bool first = true;
    for (const auto& field : fields) {
        if (field.first.empty()) {
            continue;
        }
        if (first) {
            os << " | ";
            first = false;
        } else {
            os << ' ';
        }
        os << field.first << '='
           << (field.second.empty() ? "-" : field.second);
    }
}

/**
 * @brief 输出一行链路日志（线程安全，写入 stderr）
 */
inline void traceLog(LogLevel level, std::string_view service_cn,
                     ChainPhase phase, std::string_view message_cn,
                     const std::vector<LogField>& fields = {},
                     LogCategory category = LogCategory::Internal)
{
    if (!shouldLog(level)) {
        return;
    }
    static std::mutex mutex;
    std::lock_guard lock(mutex);
    std::ostringstream line;
    line << '[' << formatLocalTimeMs() << "] | " << levelText(level) << " | "
         << logDisplayValue(service_cn) << " | " << categoryTextCn(category)
         << " | " << phaseTextCn(phase) << " | "
         << logDisplayValue(message_cn);
    appendFields(line, fields);
    writeLogLineUtf8(line.str());
}

}  // namespace htwos::common

#endif  // HTWOS_COMMON_TRACE_LOG_HPP_H