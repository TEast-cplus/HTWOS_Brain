/**
 * @file util.cpp
 * @brief 时间与 UUID 工具实现
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1.1
 */
#include "htwos/capability/util.hpp"

#include <chrono>
#include <iomanip>
#include <random>
#include <sstream>

#include "htwos/capability/types.hpp"

namespace htwos::capability {

std::string toString(CapabilityStatus value)
{
    switch (value) {
    case CapabilityStatus::kRegistered:
        return "REGISTERED";
    case CapabilityStatus::kActive:
        return "ACTIVE";
    case CapabilityStatus::kDegraded:
        return "DEGRADED";
    case CapabilityStatus::kUnavailable:
        return "UNAVAILABLE";
    }
    return "UNKNOWN";
}

std::string toString(InvocationStatus value)
{
    switch (value) {
    case InvocationStatus::kPending:
        return "PENDING";
    case InvocationStatus::kRunning:
        return "RUNNING";
    case InvocationStatus::kSucceeded:
        return "SUCCEEDED";
    case InvocationStatus::kFailed:
        return "FAILED";
    case InvocationStatus::kCancelled:
        return "CANCELLED";
    }
    return "UNKNOWN";
}

std::string toString(RiskLevel value)
{
    switch (value) {
    case RiskLevel::kLow:
        return "LOW";
    case RiskLevel::kMedium:
        return "MEDIUM";
    case RiskLevel::kHigh:
        return "HIGH";
    case RiskLevel::kCritical:
        return "CRITICAL";
    }
    return "LOW";
}

std::string toString(CapabilityLevel value)
{
    return (CapabilityLevel::kFull == value) ? "FULL" : "DEGRADED";
}

std::string toString(CallMode value)
{
    switch (value) {
    case CallMode::kSync:
        return "sync";
    case CallMode::kAsyncHandle:
        return "async_handle";
    case CallMode::kStream:
        return "stream";
    }
    return "sync";
}

std::string toString(QosClass value)
{
    switch (value) {
    case QosClass::kRtControl:
        return "rt_control";
    case QosClass::kFast:
        return "fast";
    case QosClass::kCognitive:
        return "cognitive";
    case QosClass::kOffline:
        return "offline";
    }
    return "fast";
}

std::optional<CallMode> parseCallMode(const std::string& text)
{
    if ("sync" == text) {
        return CallMode::kSync;
    }
    if ("async_handle" == text) {
        return CallMode::kAsyncHandle;
    }
    if ("stream" == text) {
        return CallMode::kStream;
    }
    return std::nullopt;
}

std::optional<QosClass> parseQosClass(const std::string& text)
{
    if ("rt_control" == text) {
        return QosClass::kRtControl;
    }
    if ("fast" == text) {
        return QosClass::kFast;
    }
    if ("cognitive" == text) {
        return QosClass::kCognitive;
    }
    if ("offline" == text) {
        return QosClass::kOffline;
    }
    return std::nullopt;
}

int parseContractMajor(const std::string& contract_version)
{
    const auto dot = contract_version.find('.');
    if (std::string::npos == dot) {
        return 0;
    }
    try {
        return std::stoi(contract_version.substr(0, dot));
    } catch (...) {
        return 0;
    }
}

std::optional<CapabilityStatus> parseCapabilityStatus(const std::string& text)
{
    if ("REGISTERED" == text) {
        return CapabilityStatus::kRegistered;
    }
    if ("ACTIVE" == text) {
        return CapabilityStatus::kActive;
    }
    if ("DEGRADED" == text) {
        return CapabilityStatus::kDegraded;
    }
    if ("UNAVAILABLE" == text) {
        return CapabilityStatus::kUnavailable;
    }
    return std::nullopt;
}

std::string iso8601UtcNow()
{
    const auto now = std::chrono::system_clock::now();
    const auto time_t_now = std::chrono::system_clock::to_time_t(now);
    std::tm tm_utc{};
#if defined(_WIN32)
    gmtime_s(&tm_utc, &time_t_now);
#else
    gmtime_r(&time_t_now, &tm_utc);
#endif
    std::ostringstream oss;
    oss << std::put_time(&tm_utc, "%Y-%m-%dT%H:%M:%SZ");
    return oss.str();
}

std::string generateUuidV4()
{
    static thread_local std::mt19937_64 rng{std::random_device{}()};
    std::uniform_int_distribution<std::uint64_t> dist;
    const std::uint64_t a = dist(rng);
    const std::uint64_t b = dist(rng);
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    oss << std::setw(8) << ((a >> 32U) & 0xffffffffU) << '-';
    oss << std::setw(4) << ((a >> 16U) & 0xffffU) << '-';
    oss << std::setw(4) << (((a >> 0U) & 0x0fffU) | 0x4000U) << '-';
    oss << std::setw(4) << (((b >> 48U) & 0x3fffU) | 0x8000U) << '-';
    oss << std::setw(12) << (b & 0xffffffffffffULL);
    return oss.str();
}

} // namespace htwos::capability