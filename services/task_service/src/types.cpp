/**
 * @file types.cpp
 * @brief Task 状态字符串化与 ID 生成
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include "htwos/task_service/types.hpp"

#include <chrono>
#include <iomanip>
#include <random>
#include <sstream>

namespace htwos::task_service {

namespace {

const char* kTaskStateNames[] = {
    "CREATED",     "VALIDATING",   "ACCEPTED",    "UNDERSTANDING",
    "PLANNING",    "READY",        "RUNNING",     "PAUSED",
    "REPLANNING",  "CANCELING",    "SUCCEEDED",   "FAILED",
    "CANCELED",    "REJECTED",     "INTERRUPTED",
};

constexpr std::size_t kTaskStateCount =
    sizeof(kTaskStateNames) / sizeof(kTaskStateNames[0]);

}  // namespace

std::string taskStateToString(TaskState state)
{
    const auto index = static_cast<std::size_t>(state);
    if (index >= kTaskStateCount) {
        return "UNKNOWN";
    }
    return kTaskStateNames[index];
}

std::optional<TaskState> taskStateFromString(const std::string& name)
{
    for (std::size_t index = 0; index < kTaskStateCount; ++index) {
        if (name == kTaskStateNames[index]) {
            return static_cast<TaskState>(index);
        }
    }
    static const std::pair<const char*, TaskState> kAliases[] = {
        {"COMPLETED", TaskState::SUCCEEDED},
        {"CANCELLED", TaskState::CANCELED},
        {"TIMED_OUT", TaskState::FAILED},
        {"QUEUED", TaskState::READY},
        {"VERIFYING", TaskState::RUNNING},
        {"WAITING_USER", TaskState::PAUSED},
        {"TASK_STATE_INTERRUPTED", TaskState::INTERRUPTED},
    };
    for (const auto& alias : kAliases) {
        if (name == alias.first) {
            return alias.second;
        }
    }
    return std::nullopt;
}

std::string legacyStatusAlias(TaskState state)
{
    if (TaskState::SUCCEEDED == state) {
        return "COMPLETED";
    }
    if (TaskState::CANCELED == state) {
        return "CANCELLED";
    }
    return taskStateToString(state);
}

bool isTerminal(TaskState state)
{
    return TaskState::SUCCEEDED == state || TaskState::FAILED == state ||
           TaskState::CANCELED == state || TaskState::REJECTED == state ||
           TaskState::INTERRUPTED == state;
}

bool isCancelable(TaskState state)
{
    return TaskState::CREATED == state || TaskState::VALIDATING == state ||
           TaskState::ACCEPTED == state || TaskState::UNDERSTANDING == state ||
           TaskState::PLANNING == state || TaskState::READY == state ||
           TaskState::RUNNING == state || TaskState::PAUSED == state ||
           TaskState::REPLANNING == state;
}

static std::int64_t utcNowNs()
{
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
}

static std::int64_t monoNowNs()
{
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::nanoseconds>(now).count();
}

Stamp nowStamp()
{
    Stamp stamp;
    stamp.utc_ns = utcNowNs();
    stamp.monotonic_ns = monoNowNs();
    stamp.quality = ClockQuality::FreeRun;
    return stamp;
}

std::string makeTaskId()
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t time_value =
        std::chrono::system_clock::to_time_t(now);
    std::tm local_tm{};
#if defined(_WIN32)
    localtime_s(&local_tm, &time_value);
#else
    localtime_r(&time_value, &local_tm);
#endif
    std::ostringstream ymd;
    ymd << std::setfill('0') << std::setw(2)
        << (local_tm.tm_year + 1900) % 100 << std::setw(2)
        << local_tm.tm_mon + 1 << std::setw(2) << local_tm.tm_mday;
    thread_local std::mt19937 rng{std::random_device{}()};
    const auto random_part = rng() & 0xFFFFFF;
    std::ostringstream id_stream;
    id_stream << "t-" << ymd.str() << "-" << std::hex << std::setw(6)
              << std::setfill('0') << random_part;
    return id_stream.str();
}

std::string makeTraceId()
{
    thread_local std::mt19937 rng{std::random_device{}()};
    std::ostringstream stream;
    stream << "trace-" << std::hex << rng();
    return stream.str();
}

std::string makeRequestId()
{
    thread_local std::mt19937 rng{std::random_device{}()};
    std::ostringstream stream;
    stream << "req-" << std::hex << rng();
    return stream.str();
}

}  // namespace htwos::task_service