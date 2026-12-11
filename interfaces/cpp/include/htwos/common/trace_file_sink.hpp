/**
 * @file trace_file_sink.hpp
 * @brief 链路日志文件落盘：{HTWOS_brain}/logs/{服务名}/，按小时命名，500MB 轮转，保留 30 天
 */
#ifndef HTWOS_COMMON_TRACE_FILE_SINK_HPP_H
#define HTWOS_COMMON_TRACE_FILE_SINK_HPP_H

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <iomanip>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>

namespace htwos::common {

namespace detail {

inline std::uint64_t envUint64(const char* name, std::uint64_t fallback)
{
    const char* value = std::getenv(name);
    if (!value || !*value) {
        return fallback;
    }
    return std::strtoull(value, nullptr, 10);
}

inline std::filesystem::path resolveLogsRoot()
{
    if (const char* dir = std::getenv("HTWOS_LOG_DIR")) {
        if (*dir) {
            return std::filesystem::path(dir);
        }
    }
    if (const char* root = std::getenv("HTWOS_BRAIN_ROOT")) {
        if (*root) {
            return std::filesystem::path(root) / "logs";
        }
    }
    std::filesystem::path cur = std::filesystem::current_path();
    for (int depth = 0; depth < 10; ++depth) {
        const auto services = cur / "services";
        if (std::filesystem::exists(services) &&
            std::filesystem::is_directory(services)) {
            return cur / "logs";
        }
        if (!cur.has_parent_path()) {
            break;
        }
        cur = cur.parent_path();
    }
    return std::filesystem::path("logs");
}

inline std::string hourStampLocal()
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t sec = std::chrono::system_clock::to_time_t(now);
    std::tm local_tm{};
#if defined(_WIN32)
    localtime_s(&local_tm, &sec);
#else
    localtime_r(&sec, &local_tm);
#endif
    std::ostringstream oss;
    oss << std::put_time(&local_tm, "%Y%m%d-%H");
    return oss.str();
}

inline std::string sanitizeServiceDirName(std::string_view name)
{
    std::string out;
    out.reserve(name.size());
    for (const char c : name) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_' || c == '-') {
            out.push_back(c);
        } else if (c == ' ' || c == '/') {
            out.push_back('_');
        }
    }
    return out.empty() ? std::string("service") : out;
}

}  // namespace detail

class TraceFileSink {
 public:
    static TraceFileSink& instance()
    {
        static TraceFileSink sink;
        return sink;
    }

    void start(std::string_view service_name,
               const std::filesystem::path& logs_root = detail::resolveLogsRoot())
    {
        std::lock_guard lock(mutex_);
        service_name_ = detail::sanitizeServiceDirName(service_name);
        service_dir_ = logs_root / service_name_;
        max_bytes_ =
            detail::envUint64("HTWOS_LOG_MAX_MB", 500ULL) * 1024ULL * 1024ULL;
        retention_days_ = static_cast<int>(detail::envUint64("HTWOS_LOG_RETENTION_DAYS", 30));
        enabled_ = true;
        std::error_code ec;
        std::filesystem::create_directories(service_dir_, ec);
        purgeExpiredLocked();
        beginHourLocked(detail::hourStampLocal());
    }

    bool enabled() const { return enabled_; }

    void writeLine(std::string_view line)
    {
        if (!enabled_) {
            return;
        }
        std::lock_guard lock(mutex_);
        rotateIfNeededLocked();
        if (!file_) {
            openLogFileLocked();
        }
        if (!file_) {
            return;
        }
        if (!line.empty()) {
            const std::size_t n =
                std::fwrite(line.data(), 1, line.size(), file_);
            bytes_in_file_ += n;
        }
        const char newline = '\n';
        std::fwrite(&newline, 1, 1, file_);
        bytes_in_file_ += 1;
        std::fflush(file_);
        rotateIfNeededLocked();
    }

 private:
    TraceFileSink() = default;

    void closeLogFileLocked()
    {
        if (file_) {
            std::fclose(file_);
            file_ = nullptr;
        }
        bytes_in_file_ = 0;
    }

    std::filesystem::path buildLogPathLocked() const
    {
        std::ostringstream name;
        name << hour_key_ << '-' << service_name_;
        if (part_index_ > 0) {
            name << '-' << std::setw(3) << std::setfill('0') << part_index_;
        }
        name << ".log";
        return service_dir_ / name.str();
    }

    void openLogFileLocked()
    {
        bytes_in_file_ = 0;
        closeLogFileLocked();
        const auto path = buildLogPathLocked();
        file_ = std::fopen(path.string().c_str(), "ab");
    }

    void beginHourLocked(const std::string& hour_key)
    {
        hour_key_ = hour_key;
        part_index_ = 0;
        openLogFileLocked();
    }

    void rotateIfNeededLocked()
    {
        const auto current_hour = detail::hourStampLocal();
        if (hour_key_.empty() || current_hour != hour_key_) {
            purgeExpiredLocked();
            beginHourLocked(current_hour);
            return;
        }
        if (max_bytes_ > 0 && bytes_in_file_ >= max_bytes_) {
            ++part_index_;
            openLogFileLocked();
        }
    }

    void purgeExpiredLocked()
    {
        if (retention_days_ <= 0 || !std::filesystem::exists(service_dir_)) {
            return;
        }
        const auto max_age = std::chrono::hours(24 * retention_days_);
        const auto now_ft = std::filesystem::file_time_type::clock::now();
        std::error_code ec;
        for (const auto& entry :
             std::filesystem::directory_iterator(service_dir_, ec)) {
            if (ec || !entry.is_regular_file()) {
                continue;
            }
            if (entry.path().extension() != ".log") {
                continue;
            }
            const auto ftime = entry.last_write_time(ec);
            if (ec) {
                continue;
            }
            if (now_ft - ftime > max_age) {
                std::filesystem::remove(entry.path(), ec);
            }
        }
    }

    mutable std::mutex mutex_;
    bool enabled_{false};
    std::string service_name_;
    std::filesystem::path service_dir_;
    std::uint64_t max_bytes_{500ULL * 1024 * 1024};
    int retention_days_{30};
    std::FILE* file_{nullptr};
    std::string hour_key_;
    int part_index_{0};
    std::uint64_t bytes_in_file_{0};
};

/** @brief 进程启动时调用一次；目录默认为 HTWOS_brain/logs/{service_name}/ */
inline void initServiceFileLogging(std::string_view service_name)
{
    TraceFileSink::instance().start(service_name);
}

}  // namespace htwos::common

#endif  // HTWOS_COMMON_TRACE_FILE_SINK_HPP_H