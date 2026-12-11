/**
 * @file test_http_api.cpp
 * @brief HTTP 路由冒烟测试
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include <chrono>
#include <memory>
#include <thread>

#include <gtest/gtest.h>
#include <httplib.h>

#include "htwos/task_service/events.hpp"
#include "htwos/task_service/http_api.hpp"
#include "htwos/task_service/orchestrator.hpp"
#include "htwos/task_service/scheduler.hpp"
#include "htwos/task_service/task_store.hpp"

using namespace htwos::task_service;

class HttpFixture : public ::testing::Test {
 protected:
    void SetUp() override
    {
        m_context = HttpContext{&m_store, &m_scheduler, &m_events};
        registerRoutes(m_server, m_context);
        m_thread = std::thread([this] { m_server.listen("127.0.0.1", 18089); });
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        m_client = std::make_unique<httplib::Client>("http://127.0.0.1:18089");
    }

    void TearDown() override
    {
        m_server.stop();
        if (m_thread.joinable()) {
            m_thread.join();
        }
    }

    StubTaskOrchestrator m_orchestrator;
    TaskStore m_store;
    EventBus m_events;
    TaskScheduler m_scheduler{m_store, m_events, &m_orchestrator};
    HttpContext m_context;
    httplib::Server m_server;
    std::thread m_thread;
    std::unique_ptr<httplib::Client> m_client;
};

TEST_F(HttpFixture, HealthAndLegacySubmit)
{
    const auto health = m_client->Get("/v1/health");
    ASSERT_TRUE(health);
    EXPECT_EQ(200, health->status);

    const char* body = R"({
    "goal": "scene_qa",
    "robot_id": "robot-001",
    "steps": [{"step_id": "s1", "skill_id": "scene.capture"}]
  })";
    const auto response = m_client->Post("/v1/tasks", body, "application/json");
    ASSERT_TRUE(response);
    EXPECT_EQ(201, response->status);
    EXPECT_NE(std::string::npos, response->body.find("COMPLETED"));
}