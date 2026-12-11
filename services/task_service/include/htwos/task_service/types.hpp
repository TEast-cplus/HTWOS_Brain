/**
 * @file types.hpp
 * @brief Task 契约领域类型（§1.2～§1.3，htwos::contract 字段同名）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#ifndef HTWOS_TASK_SERVICE_TYPES_HPP_H
#define HTWOS_TASK_SERVICE_TYPES_HPP_H

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace htwos::task_service {

/**
 * @brief 契约 §1.3 权威态（扩展态 + proto `TASK_STATE_INTERRUPTED`）
 */
enum class TaskState {
    CREATED,
    VALIDATING,
    ACCEPTED,
    UNDERSTANDING,
    PLANNING,
    READY,
    RUNNING,
    PAUSED,
    REPLANNING,
    CANCELING,
    SUCCEEDED,
    FAILED,
    CANCELED,
    REJECTED,
    INTERRUPTED,
};

/**
 * @brief §0.5 时钟质量，影响跨板位姿是否可用
 */
enum class ClockQuality : std::uint8_t {
    Unknown = 0,
    FreeRun = 1,
    Synced = 2,
    PtpLocked = 3,
};

/** @brief §0.3 双时间戳 */
struct Stamp {
    std::int64_t monotonic_ns{0};
    std::int64_t utc_ns{0};
    ClockQuality quality{ClockQuality::FreeRun};
};

/** @brief Task Graph 节点（Skill 层输入，MVP 仅 skill_id + 依赖） */
struct TaskStep {
    std::string step_id;
    std::string skill_id;
    std::vector<std::string> dependencies;
};

/** @brief 任务来源（§1.2 SourceInfo） */
struct SourceInfo {
    std::string channel{"app"};
    std::string application;
    std::string user_id;
    std::vector<std::string> auth_scope;
};

/** @brief 原始目标（§1.2 TaskInput） */
struct TaskInput {
    std::string type{"text"};
    std::string content;
    std::string locale{"zh-CN"};
};

/** @brief 时限与安全档位（§1.2 Constraints） */
struct Constraints {
    std::int32_t deadline_ms{60'000};
    std::int32_t max_retry{2};
    std::string safety_profile{"normal"};
    bool allow_cloud{true};
};

/** @brief REST 自描述链接（§1.5 links） */
struct TaskLinks {
    std::string status;
    std::string events;
    std::string cancel;
    std::string pause;
};

/** @brief §0.6 错误语义落库 */
struct FailureInfo {
    std::string domain{"TASK"};
    std::string code;
    std::string detail;
};

/** @brief 单步运行时结果（Task 执行面更新，随 GET /v1/tasks 暴露） */
struct StepOutcome {
    std::string step_id;
    std::string skill_id;
    /** PENDING | RUNNING | SUCCEEDED | FAILED | SKIPPED */
    std::string state{"PENDING"};
    std::optional<FailureInfo> failure;
};

/** @brief Task Service 内存事实源记录 */
struct TaskRecord {
    std::string task_id;
    std::string robot_id;
    SourceInfo source;
    TaskInput input;
    Constraints constraints;
    std::optional<std::string> session_id;
    std::int32_t priority{100};
    std::optional<std::string> idempotency_key;
    std::string trace_id;
    std::string request_id;
    TaskState state{TaskState::CREATED};
    std::int32_t plan_version{0};
    std::vector<TaskStep> steps;
    std::vector<StepOutcome> step_outcomes;
    std::optional<std::string> failed_step_id;
    std::optional<std::string> failed_skill_id;
    bool hold_after_running{false}; // 测试钩子：RUNNING 后不自动 SUCCEEDED
    bool recovering{false};
    Stamp created_at;
    Stamp updated_at;
    std::optional<FailureInfo> failure;
    TaskLinks links;
};

/** @brief 创建任务入参（契约 JSON + Legacy 字段） */
struct CreateTaskRequest {
    std::string robot_id;
    SourceInfo source;
    TaskInput input;
    Constraints constraints;
    std::optional<std::string> session_id;
    std::int32_t priority{100};
    std::optional<std::string> idempotency_key;
    std::optional<std::string> legacy_goal;
    std::vector<TaskStep> legacy_steps;
    bool dry_run{false};
    bool legacy_metadata_hold{false};
};

std::string taskStateToString(TaskState state);
std::optional<TaskState> taskStateFromString(const std::string& name);

/** @brief Python MVP HTTP 别名（COMPLETED→SUCCEEDED） */
std::string legacyStatusAlias(TaskState state);

bool isTerminal(TaskState state);
bool isCancelable(TaskState state);

std::string makeTaskId();
std::string makeTraceId();
std::string makeRequestId();
Stamp nowStamp();

}  // namespace htwos::task_service

#endif  // HTWOS_TASK_SERVICE_TYPES_HPP_H