/**
 * @file http_server.cpp
 * @brief Skill REST 路由（§2.6）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#include "htwos/skill/http_server.hpp"

#include <httplib.h>

#include "htwos/skill/auth.hpp"
#include "htwos/skill/errors.hpp"

namespace htwos::skill {

namespace {

std::set<std::string> scopesFrom(const httplib::Request& req)
{
    const auto iter = req.headers.find("X-Auth-Scope");
    if (req.headers.end() == iter) {
        return {};
    }
    return parseScopes(iter->second);
}

void sendError(const httplib::Request&, httplib::Response& res,
               const SkillServiceError& exc)
{
    res.status = exc.httpStatus();
    res.set_content(exc.toBody().dump(), "application/json");
}

}  // namespace

void runHttpServer(SkillRegistry& registry, SkillRuntime& runtime,
                   const std::string& host, int port)
{
    httplib::Server server;

    server.Get("/v1/health", [](const httplib::Request&,
                                httplib::Response& res) {
        res.set_content(
            nlohmann::json{{"status", "ok"},
                           {"service", "skill_service"},
                           {"contract", "skill@1.0.0"}}
                .dump(),
            "application/json");
    });

    server.Get("/v1/skills", [&](const httplib::Request& req,
                                 httplib::Response& res) {
        try {
            const auto scopes = scopesFrom(req);
            requireScope(scopes, kScopeRead);
            std::string robot_id = "";
            if (req.has_param("robot_id")) {
                robot_id = req.get_param_value("robot_id");
            }
            nlohmann::json arr = nlohmann::json::array();
            for (const auto& manifest : registry.listSkills(scopes, robot_id)) {
                arr.push_back(
                    {{"skill_name", manifest["skill_name"]},
                     {"display_name",
                      manifest.value("display_name", manifest["skill_name"])},
                     {"description", manifest.value("description", "")},
                     {"contract_version",
                      manifest.value("contract_version", "1.0.0")},
                     {"permissions",
                      manifest.value("permissions", nlohmann::json::array())}});
            }
            res.set_content(arr.dump(), "application/json");
        } catch (const SkillServiceError& exc) {
            sendError(req, res, exc);
        }
    });

    server.Get(R"(/v1/skills/instances/([^/]+))",
               [&](const httplib::Request& req, httplib::Response& res) {
                   try {
                       const auto scopes = scopesFrom(req);
                       requireScope(scopes, kScopeRead);
                       const auto id = req.matches[1].str();
                       res.set_content(
                           runtime.getInstance(id).toResponse().dump(),
                           "application/json");
                   } catch (const SkillServiceError& exc) {
                       sendError(req, res, exc);
                   }
               });

    server.Post(R"(/v1/skills/instances/([^/]+)/cancel)",
                [&](const httplib::Request& req, httplib::Response& res) {
                    try {
                        const auto scopes = scopesFrom(req);
                        requireScope(scopes, kScopeControl);
                        const auto id = req.matches[1].str();
                        res.set_content(
                            runtime.cancelInstance(id).toResponse().dump(),
                            "application/json");
                    } catch (const SkillServiceError& exc) {
                        sendError(req, res, exc);
                    }
                });

    server.Post(R"(/v1/skills/([^/]+)/instances)",
                [&](const httplib::Request& req, httplib::Response& res) {
                    try {
                        const auto scopes = scopesFrom(req);
                        requireScope(scopes, kScopeInvoke);
                        const auto skill_name = req.matches[1];
                        const auto body = nlohmann::json::parse(
                            req.body.empty() ? "{}" : req.body);
                        CreateInstanceRequest request;
                        request.robot_id =
                            body.at("robot_id").get<std::string>();
                        if (body.contains("trace_id") &&
                            !body["trace_id"].is_null()) {
                            request.trace_id =
                                body["trace_id"].get<std::string>();
                        }
                        if (body.contains("task_id") &&
                            body["task_id"].is_string()) {
                            request.task_id = body["task_id"].get<std::string>();
                        }
                        request.input =
                            body.value("input", nlohmann::json::object());
                        if (body.contains("strategy") &&
                            !body["strategy"].is_null()) {
                            request.strategy =
                                body["strategy"].get<std::string>();
                        }
                        request.test_mode = body.value("test_mode", false);
                        const auto& inst =
                            runtime.createInstance(skill_name, request);
                        res.status = 202;
                        res.set_content(inst.toResponse().dump(),
                                        "application/json");
                    } catch (const nlohmann::json::exception&) {
                        SkillServiceError err("E-SKILL-0501", "请求 JSON 无效");
                        sendError(req, res, err);
                    } catch (const SkillServiceError& exc) {
                        sendError(req, res, exc);
                    }
                });

    server.Get(R"(/v1/skills/([^/]+))",
               [&](const httplib::Request& req, httplib::Response& res) {
                   try {
                       const auto scopes = scopesFrom(req);
                       requireScope(scopes, kScopeRead);
                       const auto skill_name = req.matches[1].str();
                       if ("instances" == skill_name) {
                           res.status = 404;
                           SkillServiceError err("E-SKILL-0404",
                                                 "技能 instances 不存在");
                           sendError(req, res, err);
                           return;
                       }
                       res.set_content(registry.getManifest(skill_name).dump(),
                                       "application/json");
                   } catch (const SkillServiceError& exc) {
                       sendError(req, res, exc);
                   }
               });

    server.listen(host.c_str(), port);
}

}  // namespace htwos::skill