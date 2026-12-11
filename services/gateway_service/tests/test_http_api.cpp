/**
 * @file test_http_api.cpp
 * @brief Gateway 健康与错误码契约测试
 */
#include <gtest/gtest.h>
#include <httplib.h>

#include <chrono>
#include <thread>

#include <nlohmann/json.hpp>

#include "htwos/gateway/http_server.hpp"

TEST(GatewayHealth, contractFieldsPresent)
{
    const int port = 18080;
    httplib::Server server;
    htwos::gateway::registerRoutes(server, "http://127.0.0.1:9");
    std::thread worker([&]() { server.listen("127.0.0.1", port); });
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    httplib::Client client("127.0.0.1", port);
    auto response = client.Get("/v1/health");
    server.stop();
    worker.join();
    ASSERT_TRUE(response);
    EXPECT_EQ(200, response->status);
    const auto body = nlohmann::json::parse(response->body);
    EXPECT_EQ("P01", body["process_id"].get<std::string>());
    EXPECT_EQ("gateway@1.0.0", body["contract"].get<std::string>());
}