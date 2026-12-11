/**
 * @file test_http_api.cpp
 * @brief REST 集成测试
 * @author wangml
 * @date 2026-12-07
 */
#include <gtest/gtest.h>

#include <httplib.h>
#include <thread>

#include "htwos/provider/hal/device_manager.hpp"
#include "htwos/provider/http_server.hpp"
#include "htwos/provider/manager.hpp"

using namespace htwos::provider;

namespace {

struct TestServer {
    hal::DeviceManager hal;
    ProviderManager manager{hal};
    httplib::Server http;
    std::thread thread;
    int port = 18401;

    TestServer()
    {
        manager.seedDefaults();
        registerRoutes(http, manager);
        thread = std::thread([this] { http.listen("127.0.0.1", port); });
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }

    ~TestServer()
    {
        http.stop();
        if (thread.joinable()) {
            thread.join();
        }
    }

    httplib::Headers authHeader(const char* scope) const
    {
        return {{"X-Auth-Scope", scope}};
    }

    httplib::Client makeClient() const { return httplib::Client("127.0.0.1", port); }
};

}  // namespace

TEST(ProviderHttp, Health)
{
    TestServer server;
    const auto response = server.makeClient().Get("/v1/health");
    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 200);
    EXPECT_NE(response->body.find("provider_service"), std::string::npos);
}

TEST(ProviderHttp, ListProvidersForbidden)
{
    TestServer server;
    const auto response = server.makeClient().Get("/v1/providers");
    ASSERT_TRUE(response);
    EXPECT_EQ(response->status, 403);
}

TEST(ProviderHttp, LeaseInvokeFlow)
{
    TestServer server;
    auto client = server.makeClient();
    const std::string lease_body =
        R"({"capability_id":"navigation.goto","provider_id":"nav2_provider@rk3588-01","skill_instance_id":"sk-1"})";
    const auto lease_response = client.Post("/v1/leases", server.authHeader("dev.lease.acquire"),
                                            lease_body, "application/json");
    ASSERT_TRUE(lease_response);
    EXPECT_EQ(lease_response->status, 201);
    const auto lease_json = nlohmann::json::parse(lease_response->body);
    const std::string invoke_body =
        std::string(R"({"lease_id":")") + lease_json["lease_id"].get<std::string>() + R"("})";
    const auto invoke_response = client.Post(
        "/v1/providers/nav2_provider@rk3588-01/invoke/sync", server.authHeader("dev.lease.acquire"),
        invoke_body, "application/json");
    ASSERT_TRUE(invoke_response);
    EXPECT_EQ(invoke_response->status, 200);
    EXPECT_NE(invoke_response->body.find("SUCCEEDED"), std::string::npos);
}