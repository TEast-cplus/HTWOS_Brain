/**
 * @file action_pipeline.cpp
 */
#include "htwos/control/action_pipeline.hpp"

#include <chrono>

namespace htwos::control {

namespace {

constexpr double kMaxSpeedNormalMps = 1.5;
constexpr double kMaxSpeedLimitedMps = 0.5;
constexpr int64_t kDefaultValidityMs = 800;

nlohmann::json deny(const char* code, const char* message)
{
    return {{"allowed", false},
            {"error",
             {{"domain", "SAF"}, {"code", code}, {"message", message}}}};
}

double maxSpeedFor(SafetyState state)
{
    if (SafetyState::Limited == state) {
        return kMaxSpeedLimitedMps;
    }
    return kMaxSpeedNormalMps;
}

std::int64_t resolveNow(const ValidateOptions& options)
{
    if (options.use_now_monotonic_ns) {
        return options.now_monotonic_ns;
    }
    return steadyMonotonicNs();
}

bool isExpired(const nlohmann::json& chunk, std::int64_t now_mono_ns)
{
    if (!chunk.contains("issued_at") || !chunk["issued_at"].is_object()) {
        return false;
    }
    const auto& issued = chunk["issued_at"];
    if (!issued.contains("monotonic_ns")) {
        return false;
    }
    const std::int64_t issued_ns = issued["monotonic_ns"].get<std::int64_t>();
    const std::int64_t validity_ms =
        chunk.value("validity_duration_ms", kDefaultValidityMs);
    if (validity_ms <= 0) {
        return true;
    }
    const std::int64_t expiry_ns =
        issued_ns + validity_ms * static_cast<std::int64_t>(1'000'000);
    return now_mono_ns > expiry_ns;
}

}  // namespace

std::int64_t steadyMonotonicNs()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

nlohmann::json adaptActionProposal(const nlohmann::json& proposal,
                                   const std::int64_t now_monotonic_ns)
{
    nlohmann::json chunk = proposal;
    if (!chunk.contains("coordinate_frame")) {
        chunk["coordinate_frame"] = "base_link";
    }
    if (!chunk.contains("validity_duration_ms")) {
        chunk["validity_duration_ms"] = kDefaultValidityMs;
    }
    if (!chunk.contains("issued_at")) {
        const auto utc_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                std::chrono::system_clock::now().time_since_epoch())
                                .count();
        chunk["issued_at"] = {{"monotonic_ns", now_monotonic_ns},
                              {"utc_ns", utc_ns},
                              {"quality", "Synced"}};
    }
    return chunk;
}

nlohmann::json validateActionChunk(const nlohmann::json& chunk,
                                   const SafetyState state,
                                   const ValidateOptions& options)
{
    if (SafetyState::EmergencyStop == state) {
        return deny("E-SAF-0001", "emergency stop active");
    }
    if (!chunk.contains("coordinate_frame") ||
        !chunk["coordinate_frame"].is_string() ||
        chunk["coordinate_frame"].get<std::string>().empty()) {
        return deny("E-SAF-0006", "frame_id required");
    }
    const std::string frame = chunk["coordinate_frame"].get<std::string>();
    if ("base_link" != frame && "odom" != frame && "map" != frame) {
        return deny("E-SAF-0007", "unsupported coordinate_frame");
    }
    if (!chunk.contains("validity_duration_ms")) {
        return deny("E-SAF-0009", "validity_duration_ms required");
    }
    const std::int64_t validity = chunk["validity_duration_ms"].get<std::int64_t>();
    if (validity <= 0) {
        return deny("E-SAF-0008", "expired action chunk");
    }
    const std::int64_t now_mono = resolveNow(options);
    if (isExpired(chunk, now_mono)) {
        return deny("E-SAF-0008", "stale action chunk");
    }
    const double max_speed = maxSpeedFor(state);
    if (chunk.contains("target_state") &&
        chunk["target_state"].contains("linear_velocity_mps")) {
        const double speed =
            chunk["target_state"]["linear_velocity_mps"].get<double>();
        if (speed > max_speed) {
            return deny("E-SAF-0003", "speed limit exceeded");
        }
    }
    std::string safety_label = "normal";
    if (SafetyState::Limited == state) {
        safety_label = "limited";
    }
    return {{"allowed", true}, {"safety_state", safety_label}};
}

}  // namespace htwos::control