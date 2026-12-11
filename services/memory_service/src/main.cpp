/**
 * @brief Memory Manager 独立服务（时序图 01 MM）
 */
#include <filesystem>
#include <fstream>
#include <iostream>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "htwos/common/trace_file_sink.hpp"

namespace {

std::filesystem::path memoryDir()
{
    if (const char* root = std::getenv("HTWOS_BRAIN_ROOT")) {
        return std::filesystem::path(root) / "data" / "intelligence" / "memory";
    }
    return std::filesystem::current_path() / "data" / "intelligence" / "memory";
}

nlohmann::json retrieve(const std::string& robot_id, const std::string& goal)
{
    const auto path = memoryDir() / (robot_id + ".json");
    nlohmann::json hits = nlohmann::json::array();
    if (!std::filesystem::is_regular_file(path)) {
        return {{"robot_id", robot_id}, {"entries", hits}, {"matched", 0}};
    }
    std::ifstream in(path);
    const auto store = nlohmann::json::parse(in, nullptr, false);
    if (!store.is_object() || !store.contains("entries")) {
        return {{"robot_id", robot_id}, {"entries", hits}, {"matched", 0}};
    }
    for (const auto& entry : store["entries"]) {
        const auto keywords = entry.value("keywords", std::string{});
        bool match = keywords.empty();
        if (!match) {
            for (const auto& token :
                 {"导航", "nav", "抓取", "grasp", "厨房", "厨房", "杯", "桌"}) {
                if (goal.find(token) != std::string::npos &&
                    keywords.find(token) != std::string::npos) {
                    match = true;
                    break;
                }
            }
            if (!match && goal.size() > 4) {
                match = true;
            }
        }
        if (match) {
            hits.push_back(entry);
        }
    }
    return {{"robot_id", robot_id},
            {"entries", hits},
            {"matched", hits.size()},
            {"default_constraints",
             store.value("default_constraints", nlohmann::json::object())}};
}

}  // namespace

int main(int argc, char** argv)
{
    htwos::common::initServiceFileLogging("memory_service_cpp");

    int port = 8094;
    for (int i = 1; i < argc; ++i) {
        if (std::string("--port") == argv[i] && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        }
    }

    httplib::Server server;
    server.Get("/v1/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(
            nlohmann::json{{"status", "ok"},
                           {"service", "memory-manager"},
                           {"contract", "memory@1.0.0"}}
                .dump(),
            "application/json");
    });

    auto doRetrieve = [](const nlohmann::json& body, httplib::Response& res) {
        const std::string robot_id = body.value("robot_id", "");
        const std::string goal = body.value("goal", "");
        if (robot_id.empty()) {
            res.status = 422;
            return;
        }
        res.set_content(retrieve(robot_id, goal).dump(), "application/json");
    };

    server.Get("/v1/memory/retrieve",
               [&](const httplib::Request& req, httplib::Response& res) {
                   doRetrieve({{"robot_id", req.get_param_value("robot_id")},
                               {"goal", req.get_param_value("goal")}},
                              res);
               });

    server.Post("/v1/memory/retrieve",
                [&](const httplib::Request& req, httplib::Response& res) {
                    auto body = nlohmann::json::parse(req.body, nullptr, false);
                    if (body.is_discarded()) {
                        res.status = 400;
                        return;
                    }
                    doRetrieve(body, res);
                });

    std::cout << "memory-manager :" << port << std::endl;
    return server.listen("0.0.0.0", port) ? 0 : 1;
}