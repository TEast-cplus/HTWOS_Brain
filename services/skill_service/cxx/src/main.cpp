/**
 * @file main.cpp
 * @brief skill_service 进程入口（SVC-301～310 管理面）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

#include "htwos/common/trace_file_sink.hpp"
#include "htwos/skill/capability_client.hpp"
#include "htwos/skill/http_server.hpp"
#include "htwos/skill/registry.hpp"
#include "htwos/skill/runtime.hpp"

namespace {

std::filesystem::path defaultManifestDir()
{
    if (const char* env = std::getenv("HTWOS_SKILL_MANIFEST_DIR")) {
        return std::filesystem::path(env);
    }
    if (const char* root = std::getenv("HTWOS_BRAIN_ROOT")) {
        const auto from_repo =
            std::filesystem::path(root) / "services" / "skill_service" /
            "data" / "manifests";
        if (std::filesystem::is_directory(from_repo)) {
            return std::filesystem::weakly_canonical(from_repo);
        }
    }
    const auto cwd = std::filesystem::current_path();
    const std::filesystem::path candidates[] = {
        cwd / "services" / "skill_service" / "data" / "manifests",
        cwd / "data" / "manifests",
        cwd / ".." / ".." / "data" / "manifests",
        cwd / ".." / "data" / "manifests",
    };
    for (const auto& candidate : candidates) {
        if (std::filesystem::is_directory(candidate)) {
            return std::filesystem::weakly_canonical(candidate);
        }
    }
    return cwd / "data" / "manifests";
}

}  // namespace

int main(int argc, char** argv)
{
    htwos::common::initServiceFileLogging("skill_service");

    std::string host = "0.0.0.0";
    int port = 8301;
    auto manifest_dir = defaultManifestDir();

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if ("--port" == arg && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        } else if ("--manifest-dir" == arg && i + 1 < argc) {
            manifest_dir = argv[++i];
        } else if ("--host" == arg && i + 1 < argc) {
            host = argv[++i];
        }
    }

    try {
        htwos::skill::SkillRegistry registry(manifest_dir);
        htwos::skill::SkillRuntime runtime(
            registry, htwos::skill::capabilityClientFromEnvironment());
        std::cout << "skill_service (C++) " << host << ":" << port
                  << " manifests=" << manifest_dir << std::endl;
        htwos::skill::runHttpServer(registry, runtime, host, port);
    } catch (const std::exception& ex) {
        std::cerr << "fatal: " << ex.what() << std::endl;
        return 1;
    }
    return 0;
}