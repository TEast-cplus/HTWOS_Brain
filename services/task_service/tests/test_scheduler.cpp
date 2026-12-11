/**
 * @file test_scheduler.cpp
 * @brief TaskScheduler 单元测试
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include <chrono>
#include <thread>

#include <gtest/gtest.h>

#include "htwos/task_service/events.hpp"
#include "htwos/task_service/orchestrator.hpp"
#include "htwos/task_service/scheduler.hpp"
#include "htwos/task_service/task_store.hpp"
#include "htwos/task_service/types.hpp"

using namespace htwos::task_service;

namespace {

CreateTaskRequest legacySubmit(bool hold_running = false)
{
    CreateTaskRequest request;
    request.robot_id = "robot-001";
    request.legacy_goal = "scene_qa";
    request.legacy_steps = {TaskStep{"s1", "scene.capture", {}}};
    request.legacy_metadata_hold = hold_running;
    request.source = {"app", "test", "u1", {}};
    request.input.content = "scene_qa";
    return request;
}

}  // namespace

TEST(TaskScheduler, SubmitCompletesWithSteps)
{
    TaskStore store;
    EventBus events;
    StubTaskOrchestrator orchestrator;
    TaskScheduler scheduler(store, events, &orchestrator);
    const auto task = scheduler.submit(legacySubmit(), "trace-1", "req-1");
    EXPECT_EQ(TaskState::SUCCEEDED, task.state);
}

TEST(TaskScheduler, RejectsBadDependency)
{
    TaskStore store;
    EventBus events;
    StubTaskOrchestrator orchestrator;
    TaskScheduler scheduler(store, events, &orchestrator);
    CreateTaskRequest request = legacySubmit();
    request.legacy_steps = {TaskStep{"s2", "scene.detect", {"missing"}}};
    const auto task = scheduler.submit(request, "t", "r");
    EXPECT_EQ(TaskState::REJECTED, task.state);
}

TEST(TaskScheduler, PlanningUntilPlanAttached)
{
    TaskStore store;
    EventBus events;
    StubTaskOrchestrator orchestrator;
    TaskScheduler scheduler(store, events, &orchestrator);
    CreateTaskRequest request;
    request.robot_id = "robot-001";
    request.legacy_goal = "goal";
    request.source = {"app", "test", "u1", {}};
    request.input.content = "goal";
    const auto task = scheduler.submit(request, "t", "r");
    EXPECT_EQ(TaskState::PLANNING, task.state);
    const auto updated = scheduler.attachPlan(
        task.task_id, "p1", {TaskStep{"s1", "voice.reply", {}}});
    ASSERT_TRUE(updated);
    EXPECT_EQ(TaskState::SUCCEEDED, updated->state);
}

TEST(TaskScheduler, CancelWhileRunning)
{
    TaskStore store;
    EventBus events;
    StubTaskOrchestrator orchestrator;
    TaskScheduler scheduler(store, events, &orchestrator);
    const auto task = scheduler.submit(legacySubmit(true), "t", "r");
    EXPECT_EQ(TaskState::RUNNING, task.state);
    const auto canceled =
        scheduler.cancel(task.task_id, std::string{"user"});
    ASSERT_TRUE(canceled);
    EXPECT_EQ(TaskState::CANCELED, canceled->state);
}

TEST(TaskScheduler, SafetyIncidentInterruptsRunningTask)
{
    TaskStore store;
    EventBus events;
    StubTaskOrchestrator orchestrator;
    TaskScheduler scheduler(store, events, &orchestrator);
    const auto task = scheduler.submit(legacySubmit(true), "t", "r");
    ASSERT_EQ(TaskState::RUNNING, task.state);
    const auto interrupted = scheduler.reportSafetyIncident(
        task.task_id, "inc-42", "hardware estop");
    ASSERT_TRUE(interrupted);
    EXPECT_EQ(TaskState::INTERRUPTED, interrupted->state);
    ASSERT_TRUE(interrupted->failure);
    EXPECT_EQ("E-TASK-0500", interrupted->failure->code);
}

TEST(TaskStore, DeadlineTimeout)
{
    TaskStore store;
    EventBus events;
    StubTaskOrchestrator orchestrator;
    TaskScheduler scheduler(store, events, &orchestrator);
    CreateTaskRequest request = legacySubmit(true);
    request.constraints.deadline_ms = 1;
    const auto task = scheduler.submit(request, "t", "r");
    ASSERT_EQ(TaskState::RUNNING, task.state);
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    const auto timed = store.applyDeadlineTimeouts();
    ASSERT_EQ(1u, timed.size());
    const auto updated = store.get(task.task_id);
    ASSERT_TRUE(updated);
    EXPECT_EQ(TaskState::FAILED, updated->state);
    ASSERT_TRUE(updated->failure);
    EXPECT_EQ("E-TASK-0402", updated->failure->code);
}