/**
 * @brief Context Manager 独立服务（时序图 01 CM）
 */
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>

#include <httplib.h>
#include <nlohmann/json.hpp>

#include "htwos/common/trace_file_sink.hpp"

namespace {

std::filesystem::path storeDir()
{
    if (const char* root = std::getenv("HTWOS_BRAIN_ROOT")) {
        return std::filesystem::path(root) / "data" / "intelligence" / "context";
    }
    return std::filesystem::current_path() / "data" / "intelligence" / "context";
}

std::filesystem::path fileFor(const std::string& task_id)
{
    return storeDir() / (task_id + ".json");
}

nlohmann::json load(const std::string& task_id)
{
    const auto path = fileFor(task_id);
    if (!std::filesystem::is_regular_file(path)) {
        return nlohmann::json::object();
    }
    std::ifstream in(path);
    return nlohmann::json::parse(in, nullptr, false);
}

void save(const std::string& task_id, const nlohmann::json& ctx)
{
    std::filesystem::create_directories(storeDir());
    std::ofstream out(fileFor(task_id));
    out << ctx.dump(2);
}

}  // namespace

int main(int argc, char** argv)
{
    htwos::common::initServiceFileLogging("context_service_cpp");

    int port = 8096;
    for (int i = 1; i < argc; ++i) {
        if (std::string("--port") == argv[i] && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        }
    }

    httplib::Server server;
    server.Get("/v1/health", [](const httplib::Request&, httplib::Response& res) {
        res.set_content(
            nlohmann::json{{"status", "ok"},
                           {"service", "context-manager"},
                           {"contract", "context@1.0.0"}}
                .dump(),
            "application/json");
    });

    server.Post("/v1/context/initialize",
                [](const httplib::Request& req, httplib::Response& res) {
                    auto body = nlohmann::json::parse(req.body, nullptr, false);
                    if (body.is_discarded()) {
                        res.status = 400;
                        return;
                    }
                    const std::string task_id = body.value("task_id", "");
                    if (task_id.empty()) {
                        res.status = 422;
                        return;
                    }
                    nlohmann::json ctx = body;
                    ctx["initialized_at_utc_ms"] =
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::system_clock::now().time_since_epoch())
                            .count();
                    save(task_id, ctx);
                    res.set_content(nlohmann::json{{"success", true}, {"context", ctx}}
                                        .dump(),
                                    "application/json");
                });

    server.Get(R"(/v1/context/([^/]+))",
               [](const httplib::Request& req, httplib::Response& res) {
                   const std::string task_id = req.matches[1].str();
                   auto ctx = load(task_id);
                   if (ctx.is_discarded() || ctx.empty()) {
                       res.status = 404;
                       return;
                   }
                   res.set_content(
                       nlohmann::json{{"success", true}, {"context", ctx}}.dump(),
                       "application/json");
               });

    server.Put(R"(/v1/context/([^/]+)/plan)",
               [](const httplib::Request& req, httplib::Response& res) {
                   const std::string task_id = req.matches[1].str();
                   auto ctx = load(task_id);
                   if (ctx.is_discarded() || ctx.empty()) {
                       res.status = 404;
                       return;
                   }
                   auto body = nlohmann::json::parse(req.body, nullptr, false);
                   ctx["task_graph"] =
                       body.value("task_graph", body.value("plan", body));
                   ctx["plan_saved_at_utc_ms"] =
                       std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::system_clock::now().time_since_epoch())
                           .count();
                   save(task_id, ctx);
                   res.set_content(nlohmann::json{{"success", true}}.dump(),
                                   "application/json");
               });

    server.Put(R"(/v1/context/([^/]+)/intent)",
               [](const httplib::Request& req, httplib::Response& res) {
                   const std::string task_id = req.matches[1].str();
                   auto ctx = load(task_id);
                   if (ctx.is_discarded() || ctx.empty()) {
                       res.status = 404;
                       return;
                   }
                   auto body = nlohmann::json::parse(req.body, nullptr, false);
                   ctx["intent"] = body.value("intent", body);
                   save(task_id, ctx);
                   res.set_content(nlohmann::json{{"success", true}}.dump(),
                                   "application/json");
               });

    std::cout << "context-manager :" << port << std::endl;
    return server.listen("0.0.0.0", port) ? 0 : 1;
}