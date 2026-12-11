/**
 * @file test_http_api.cpp
 * @brief HTTP 集成测试
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include <doctest/doctest.h>

#include <httplib.h>
#include <thread>

#include "htwos/capability/http_server.hpp"
#include "htwos/capability/store.hpp"

using namespace htwos::capability;

namespace {

struct TestServer {
    CapabilityStore store;
    httplib::Server http;
    std::thread thread;
    int port = 18077;

    TestServer()
    {
        registerRoutes(http, store);
        thread = std::thread([this] { http.listen("127.0.0.1", port); });
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

    ~TestServer()
    {
        http.stop();
        if (thread.joinable()) {
            thread.join();
        }
    }

    httplib::Client client() const
    {
        return httplib::Client("127.0.0.1", port);
    }
};

} // namespace

TEST_CASE("GET /v1/health contract field")
{
    TestServer server;
    const auto response = server.client().Get("/v1/health");
    REQUIRE(response);
    CHECK(200 == response->status);
    CHECK(std::string::npos != response->body.find("capability@1.0.0"));
    CHECK(std::string::npos !=
          response->body.find("\"capability_count\":12"));
}

TEST_CASE("invoke navigation.goto")
{
    TestServer server;
    const std::string body = R"({"caller_id":"skill.executor","input":{}})";
    const auto response = server.client().Post(
        "/v1/capabilities/navigation.goto/invoke", body, "application/json");
    REQUIRE(response);
    CHECK(200 == response->status);
    CHECK(std::string::npos != response->body.find("\"provider_id\""));
}

TEST_CASE("route success")
{
    TestServer server;
    const auto response = server.client().Post(
        "/v1/capabilities/vision.object_detection/route",
        R"({"caller_id":"skill.executor"})", "application/json");
    REQUIRE(response);
    CHECK(200 == response->status);
    CHECK(std::string::npos != response->body.find("\"routable\":true"));
}

TEST_CASE("permission denied returns E-CAP-1004")
{
    TestServer server;
    const auto response = server.client().Post(
        "/v1/capabilities/navigation.goto/invoke",
        R"({"caller_id":"guest","input":{}})", "application/json");
    REQUIRE(response);
    CHECK(403 == response->status);
    CHECK(std::string::npos != response->body.find("E-CAP-1004"));
}

TEST_CASE("unhealthy provider")
{
    TestServer server;
    auto cli = server.client();
    cli.Post("/v1/capabilities/navigation.goto/health",
             R"({"health_ok":false})", "application/json");
    const auto response = cli.Post(
        "/v1/capabilities/navigation.goto/invoke",
        R"({"caller_id":"skill.executor","input":{}})", "application/json");
    REQUIRE(response);
    CHECK(503 == response->status);
}