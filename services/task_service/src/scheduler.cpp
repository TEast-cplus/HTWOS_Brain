/**
 * @file scheduler.cpp
 * @brief Task 状态迁移（§1.4）；非法迁移应对 E-TASK-0420（HTTP 层）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include <sstream>

#include <nlohmann/json.hpp>

#include "htwos/common/trace_log.hpp"
#include "htwos/task_service/scheduler.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::clipLogText;
using htwos::common::traceLog;

namespace htwos::task_service {

namespace {

void initStepOutcomes(TaskRecord& task)
{
    task.step_outcomes.clear();
    task.failed_step_id.reset();
    task.failed_skill_id.reset();
    for (const auto& step : task.steps) {
        task.step_outcomes.push_back(
            {step.step_id, step.skill_id, "PENDING", std::nullopt});
    }
}

FailureInfo failureFromOrchestrator(const OrchestratorError& err)
{
    std::ostringstream detail;
    if (!err.step_id.empty()) {
        detail << "failed_step=" << err.step_id << " skill=" << err.skill_id
               << " phase=" << err.phase << " | ";
    }
    detail << (err.detail.empty() ? "execution failed" : err.detail);
    return FailureInfo{"TASK", err.code.empty() ? "E-TASK-0599" : err.code,
                       detail.str()};
}

}  // namespace

TaskScheduler::TaskScheduler(TaskStore& store, EventBus& events,
                             ITaskOrchestrator* orchestrator)
    : m_store(store),
      m_events(events),
      m_orchestrator(orchestrator ? *orchestrator
                                  : defaultOrchestratorForProcess())
{
}

void TaskScheduler::fillLinks(TaskRecord& task)
{
    const std::string base = "/v1/tasks/" + task.task_id;
    task.links.status = base;
    task.links.events = base + "/events";
    task.links.cancel = base + "/cancel";
    task.links.pause = base + "/pause";
}

void TaskScheduler::emitState(const TaskRecord& task, const char* event_type)
{
    nlohmann::json payload = {{"state", taskStateToString(task.state)},
                              {"goal", clipLogText(task.input.content, 200)},
                              {"input_type", task.input.type},
                              {"locale", task.input.locale},
                              {"channel", task.source.channel},
                              {"application", task.source.application},
                              {"user_id", task.source.user_id},
                              {"deadline_ms", task.constraints.deadline_ms},
                              {"safety_profile", task.constraints.safety_profile}};
    if (task.failure) {
        payload["failure_code"] = task.failure->code;
        payload["failure_detail"] =
            clipLogText(task.failure->detail, 120);
    }
    if (task.failed_step_id) {
        payload["failed_step_id"] = *task.failed_step_id;
    }
    if (task.failed_skill_id) {
        payload["failed_skill_id"] = *task.failed_skill_id;
    }
    m_events.emit(event_type, task.robot_id, task.task_id, task.trace_id,
                  payload);
}

bool TaskScheduler::transition(const std::string& task_id, TaskState next,
                               const std::optional<FailureInfo>& failure)
{
    auto record = m_store.get(task_id);
    if (!record) {
        return false;
    }
    TaskRecord updated = *record;
    updated.state = next;
    updated.updated_at = nowStamp();
    if (failure) {
        updated.failure = *failure;
    } else if (TaskState::FAILED != next && TaskState::REJECTED != next) {
        updated.failure = std::nullopt;
    }
    return m_store.update(updated).has_value();
}

std::optional<std::string> TaskScheduler::validateSteps(
    const TaskRecord& task) const
{
    std::unordered_map<std::string, bool> step_ids;
    for (const auto& step : task.steps) {
        step_ids[step.step_id] = true;
    }
    for (const auto& step : task.steps) {
        for (const auto& dependency : step.dependencies) {
            if (!step_ids.contains(dependency)) {
                return "unknown dependency " + dependency + " for step " +
                       step.step_id;
            }
        }
    }
    return std::nullopt;
}

TaskRecord TaskScheduler::submit(const CreateTaskRequest& request,
                                 const std::string& trace_id,
                                 const std::string& request_id)
{
    if (request.idempotency_key) {
        if (auto existing =
                m_store.findByIdempotency(request.robot_id,
                                          *request.idempotency_key)) {
            return *existing;
        }
    }

    TaskRecord task;
    task.task_id = makeTaskId();
    task.robot_id = request.robot_id;
    task.source = request.source;
    if (request.legacy_goal) {
        task.input.type = "text";
        task.input.content = *request.legacy_goal;
    } else {
        task.input = request.input;
    }
    task.constraints = request.constraints;
    task.session_id = request.session_id;
    task.priority = request.priority;
    task.idempotency_key = request.idempotency_key;
    task.trace_id = trace_id.empty() ? makeTraceId() : trace_id;
    task.request_id = request_id.empty() ? makeRequestId() : request_id;
    task.steps = request.legacy_steps;
    task.hold_after_running = request.legacy_metadata_hold;
    task.created_at = nowStamp();
    task.updated_at = task.created_at;
    task.state = TaskState::CREATED;
    fillLinks(task);

    auto reject = [&](const char* code, const char* message) {
        task.state = TaskState::REJECTED;
        task.failure = FailureInfo{"TASK", code, message};
        m_store.insert(task);
        emitState(task, "task.failed");
        return task;
    };

    if (task.robot_id.empty() || task.input.content.empty()) {
        return reject("E-TASK-0001", "robot_id or input required");
    }

    if ("normal" != request.constraints.safety_profile &&
        "conservative" != request.constraints.safety_profile &&
        "maintenance" != request.constraints.safety_profile &&
        "industrial" != request.constraints.safety_profile) {
        return reject("E-TASK-0022", "invalid safety_profile");
    }

    constexpr std::int32_t kMinDeadlineMs = 1000;
    constexpr std::int32_t kMaxDeadlineMs = 3'600'000;
    if (request.constraints.deadline_ms < kMinDeadlineMs ||
        request.constraints.deadline_ms > kMaxDeadlineMs) {
        return reject("E-TASK-0021", "deadline_ms out of range");
    }

    m_store.insert(task);
    emitState(task, "task.created");
    traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Entry, "任务接入（CreateTask）",
             {{"trace_id", task.trace_id},
              {"task_id", task.task_id},
              {"robot_id", task.robot_id},
              {"goal", clipLogText(task.input.content, 200)},
              {"channel", task.source.channel},
              {"application", task.source.application},
              {"user_id", task.source.user_id},
              {"locale", task.input.locale},
              {"deadline_ms", std::to_string(task.constraints.deadline_ms)},
              {"safety_profile", task.constraints.safety_profile},
              {"idempotency_key",
               request.idempotency_key
                   ? clipLogText(*request.idempotency_key, 64)
                   : std::string("-")}});

    if (request.idempotency_key) {
        m_store.bindIdempotency(request.robot_id, *request.idempotency_key,
                                task.task_id);
    }

    const std::string task_id = task.task_id;

    if (request.dry_run) {
        transition(task_id, TaskState::VALIDATING);
        return *m_store.get(task_id);
    }

    transition(task_id, TaskState::VALIDATING);
    if (auto step_error = validateSteps(*m_store.get(task_id))) {
        transition(task_id, TaskState::REJECTED,
                   FailureInfo{"TASK", "E-TASK-0030", *step_error});
        emitState(*m_store.get(task_id), "task.failed");
        return *m_store.get(task_id);
    }

    transition(task_id, TaskState::ACCEPTED);

    const auto current = m_store.get(task_id);
    if (!current) {
        return task;
    }

    if (current->steps.empty()) {
        transition(task_id, TaskState::UNDERSTANDING);
        transition(task_id, TaskState::PLANNING);
        if (tryAutoPlan(task_id)) {
            const auto planned = m_store.get(task_id);
            if (planned && TaskState::PLANNING != planned->state) {
                advanceExecution(task_id);
            }
        }
        return *m_store.get(task_id);
    }

    transition(task_id, TaskState::PLANNING);
    m_retry_remaining[task_id] = current->constraints.max_retry;
    transition(task_id, TaskState::READY);
    advanceExecution(task_id);
    return *m_store.get(task_id);
}

std::optional<TaskRecord> TaskScheduler::attachPlan(
    const std::string& task_id,
    const std::string& plan_id,
    const std::vector<TaskStep>& steps)
{
    auto record = m_store.get(task_id);
    if (!record) {
        return std::nullopt;
    }
    if (TaskState::PLANNING != record->state &&
        TaskState::UNDERSTANDING != record->state) {
        return record;
    }
    (void)plan_id;
    TaskRecord updated = *record;
    updated.plan_version += 1;
    updated.steps = steps;
    initStepOutcomes(updated);
    m_store.update(updated);
    if (auto step_error = validateSteps(updated)) {
        transition(task_id, TaskState::REJECTED,
                   FailureInfo{"TASK", "E-TASK-0030", *step_error});
        emitState(*m_store.get(task_id), "task.failed");
        return m_store.get(task_id);
    }
    m_retry_remaining[task_id] = updated.constraints.max_retry;
    transition(task_id, TaskState::READY);
    advanceExecution(task_id);
    return m_store.get(task_id);
}

void TaskScheduler::advanceExecution(const std::string& task_id)
{
    auto record = m_store.get(task_id);
    if (!record || TaskState::READY != record->state) {
        return;
    }
    const auto active_iter = m_active_by_robot.find(record->robot_id);
    if (m_active_by_robot.end() != active_iter &&
        active_iter->second != task_id) {
        return;
    }
    m_active_by_robot[record->robot_id] = task_id;
    transition(task_id, TaskState::RUNNING);
    emitState(*m_store.get(task_id), "task.started");
    traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Schedule,
             "任务进入运行并准备执行链",
             {{"trace_id", m_store.get(task_id)->trace_id},
              {"task_id", task_id},
              {"robot_id", record->robot_id}});
    if (!m_store.get(task_id)->hold_after_running) {
        runExecutionChain(task_id);
    }
}

bool TaskScheduler::tryAutoPlan(const std::string& task_id)
{
    auto record = m_store.get(task_id);
    if (!record || TaskState::PLANNING != record->state) {
        return false;
    }
    std::vector<TaskStep> planned;
    OrchestratorError err;
    if (!m_orchestrator.fetchPlan(*record, planned, err)) {
        if (err.code.empty()) {
            return false;
        }
        transition(task_id, TaskState::FAILED,
                   FailureInfo{"TASK", err.code, err.detail});
        emitState(*m_store.get(task_id), "task.failed");
        return false;
    }
    TaskRecord updated = *record;
    updated.plan_version += 1;
    updated.steps = std::move(planned);
    initStepOutcomes(updated);
    m_store.update(updated);
    if (auto step_error = validateSteps(updated)) {
        transition(task_id, TaskState::REJECTED,
                   FailureInfo{"TASK", "E-TASK-0030", *step_error});
        emitState(*m_store.get(task_id), "task.failed");
        return false;
    }
    m_retry_remaining[task_id] = updated.constraints.max_retry;
    transition(task_id, TaskState::READY);
    traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Plan,
             "自动规划完成，任务已就绪",
             {{"trace_id", updated.trace_id},
              {"task_id", task_id},
              {"robot_id", updated.robot_id},
              {"steps", std::to_string(updated.steps.size())}});
    for (const auto& step : updated.steps) {
        traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Plan,
                 "TaskGraph 步骤入图",
                 {{"trace_id", updated.trace_id},
                  {"task_id", task_id},
                  {"step_id", step.step_id},
                  {"skill_id", step.skill_id}});
    }
    return true;
}

void TaskScheduler::runExecutionChain(const std::string& task_id)
{
    auto record = m_store.get(task_id);
    if (!record || TaskState::RUNNING != record->state) {
        return;
    }
    OrchestratorError err;
    TaskRecord working = *record;
    if (working.step_outcomes.empty()) {
        initStepOutcomes(working);
    }
    if (m_orchestrator.executeSteps(working, err)) {
        m_store.update(working);
        finishSuccess(task_id);
        return;
    }
    m_store.update(working);
    if (maybeReplan(task_id, err)) {
        return;
    }
    finishFailure(task_id, err);
}

bool TaskScheduler::maybeReplan(const std::string& task_id,
                                const OrchestratorError& err)
{
    auto remaining_iter = m_retry_remaining.find(task_id);
    if (m_retry_remaining.end() == remaining_iter ||
        remaining_iter->second <= 0) {
        return false;
    }
    --remaining_iter->second;
    transition(task_id, TaskState::REPLANNING);
    emitState(*m_store.get(task_id), "task.replanning");
    traceLog(LogLevel::Warn, "SVC-任务", ChainPhase::Schedule,
             "执行失败，进入重规划重试",
             {{"trace_id", m_store.get(task_id)->trace_id},
              {"task_id", task_id},
              {"error_code", err.code},
              {"retry_left", std::to_string(remaining_iter->second)}});

    std::optional<TaskRecord> record = m_store.get(task_id);
    if (record) {
        std::vector<TaskStep> replanned;
        OrchestratorError replan_err;
        if (m_orchestrator.requestReplan(*record, err, replanned, replan_err)) {
            TaskRecord updated = *record;
            updated.plan_version += 1;
            updated.steps = std::move(replanned);
            initStepOutcomes(updated);
            m_store.update(updated);
            if (auto step_error = validateSteps(updated)) {
                finishFailure(task_id, {"E-TASK-0030", *step_error});
                return true;
            }
            traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Plan,
                     "已采纳 Agent 重规划结果",
                     {{"task_id", task_id},
                      {"steps", std::to_string(updated.steps.size())}});
        }
    }

    transition(task_id, TaskState::READY);
    transition(task_id, TaskState::RUNNING);
    emitState(*m_store.get(task_id), "task.started");
    OrchestratorError retry_err;
    record = m_store.get(task_id);
    if (record.has_value()) {
        TaskRecord working = *record;
        if (working.step_outcomes.empty()) {
            initStepOutcomes(working);
        }
        if (m_orchestrator.executeSteps(working, retry_err)) {
            m_store.update(working);
            finishSuccess(task_id);
            return true;
        }
        m_store.update(working);
    }
    if (remaining_iter->second > 0 && maybeReplan(task_id, retry_err)) {
        return true;
    }
    finishFailure(task_id, retry_err.code.empty() ? err : retry_err);
    return true;
}

void TaskScheduler::finishFailure(const std::string& task_id,
                                  const OrchestratorError& err)
{
    transition(task_id, TaskState::FAILED, failureFromOrchestrator(err));
    emitState(*m_store.get(task_id), "task.failed");
    traceLog(LogLevel::Error, "SVC-任务", ChainPhase::Fail, "任务执行失败",
             {{"trace_id", m_store.get(task_id)->trace_id},
              {"task_id", task_id},
              {"robot_id", m_store.get(task_id)->robot_id},
              {"goal", clipLogText(m_store.get(task_id)->input.content, 200)},
              {"error_code", err.code.empty() ? "E-TASK-0599" : err.code},
              {"detail", err.detail}});
    m_retry_remaining.erase(task_id);
    const std::string robot_id = m_store.get(task_id)->robot_id;
    if (m_active_by_robot[robot_id] == task_id) {
        m_active_by_robot.erase(robot_id);
        const auto ready_list =
            m_store.list(robot_id, TaskState::READY, 1, 0).first;
        if (!ready_list.empty()) {
            advanceExecution(ready_list.front().task_id);
        }
    }
}

void TaskScheduler::finishSuccess(const std::string& task_id)
{
    if (!m_store.get(task_id)) {
        return;
    }
    transition(task_id, TaskState::SUCCEEDED);
    emitState(*m_store.get(task_id), "task.completed");
    traceLog(LogLevel::Info, "SVC-任务", ChainPhase::Exit, "任务执行成功",
             {{"trace_id", m_store.get(task_id)->trace_id},
              {"task_id", task_id},
              {"robot_id", m_store.get(task_id)->robot_id},
              {"goal", clipLogText(m_store.get(task_id)->input.content, 200)}});
    m_retry_remaining.erase(task_id);
    const std::string robot_id = m_store.get(task_id)->robot_id;
    if (m_active_by_robot[robot_id] == task_id) {
        m_active_by_robot.erase(robot_id);
        const auto ready_list =
            m_store.list(robot_id, TaskState::READY, 1, 0).first;
        if (!ready_list.empty()) {
            advanceExecution(ready_list.front().task_id);
        }
    }
}

std::optional<TaskRecord> TaskScheduler::cancel(
    const std::string& task_id,
    const std::optional<std::string>& reason)
{
    auto record = m_store.get(task_id);
    if (!record) {
        return std::nullopt;
    }
    if (!isCancelable(record->state)) {
        return record;
    }
    (void)reason;
    transition(task_id, TaskState::CANCELING);
    transition(task_id, TaskState::CANCELED);
    emitState(*m_store.get(task_id), "task.cancelled");
    const std::string robot_id = record->robot_id;
    if (m_active_by_robot[robot_id] == task_id) {
        m_active_by_robot.erase(robot_id);
        const auto ready_list =
            m_store.list(robot_id, TaskState::READY, 1, 0).first;
        if (!ready_list.empty()) {
            advanceExecution(ready_list.front().task_id);
        }
    }
    return m_store.get(task_id);
}

std::optional<TaskRecord> TaskScheduler::pause(const std::string& task_id)
{
    auto record = m_store.get(task_id);
    if (!record) {
        return std::nullopt;
    }
    if (TaskState::RUNNING != record->state) {
        return record;
    }
    transition(task_id, TaskState::PAUSED);
    return m_store.get(task_id);
}

std::optional<TaskRecord> TaskScheduler::resume(const std::string& task_id)
{
    auto record = m_store.get(task_id);
    if (!record) {
        return std::nullopt;
    }
    if (TaskState::PAUSED != record->state) {
        return record;
    }
    transition(task_id, TaskState::RUNNING);
    return m_store.get(task_id);
}

std::optional<TaskRecord> TaskScheduler::reportSafetyIncident(
    const std::string& task_id, const std::string& incident_ref,
    const std::string& reason)
{
    auto record = m_store.get(task_id);
    if (!record) {
        return std::nullopt;
    }
    if (isTerminal(record->state)) {
        return record;
    }
    FailureInfo failure;
    failure.code = "E-TASK-0500";
    const std::string summary =
        reason.empty() ? "safety incident" : reason;
    failure.detail = incident_ref.empty()
                         ? summary
                         : summary + " (incident=" + incident_ref + ")";
    transition(task_id, TaskState::INTERRUPTED, failure);
    emitState(*m_store.get(task_id), "task.safety_incident");
    const std::string robot_id = record->robot_id;
    if (m_active_by_robot[robot_id] == task_id) {
        m_active_by_robot.erase(robot_id);
    }
    return m_store.get(task_id);
}

}  // namespace htwos::task_service