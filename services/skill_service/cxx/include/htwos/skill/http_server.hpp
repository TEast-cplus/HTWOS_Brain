/**
 * @file http_server.hpp
 * @brief Skill REST 管理面（契约 §2.6）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#ifndef HTWOS_SKILL_HTTP_SERVER_HPP_H
#define HTWOS_SKILL_HTTP_SERVER_HPP_H

#include <string>

#include "htwos/skill/registry.hpp"
#include "htwos/skill/runtime.hpp"

namespace htwos::skill {

void runHttpServer(SkillRegistry& registry, SkillRuntime& runtime,
                   const std::string& host, int port);

}  // namespace htwos::skill

#endif  // HTWOS_SKILL_HTTP_SERVER_HPP_H