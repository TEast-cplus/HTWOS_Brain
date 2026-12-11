#include <cstdlib>
#include <filesystem>
#include <iostream>

#include <httplib.h>

#include "htwos/common/trace_file_sink.hpp"
#include "htwos/platform/http_server.hpp"
#include "htwos/platform/process_registry.hpp"
#include "htwos/platform/types.hpp"

namespace {

std::filesystem::path defaultManifestDir()
{
    if (const char* env = std::getenv("HTWOS_PROCESSES_DIR")) {
        return env;
    }
    const auto cwd = std::filesystem::current_path();
    auto candidate = cwd / ".." / ".." / "processes";
    if (std::filesystem::is_directory(candidate)) {
        return std::filesystem::weakly_canonical(candidate);
    }
    return cwd / "processes";
}

}  // namespace

int main(int argc, char** argv)
{
    htwos::common::initServiceFileLogging("platform_service_cpp");

    int port = 8090;
    auto manifest_dir = defaultManifestDir();
    for (int i = 1; i < argc; ++i) {
        if (std::string("--port") == argv[i] && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        } else if (std::string("--processes-dir") == argv[i] && i + 1 < argc) {
            manifest_dir = argv[++i];
        }
    }

    htwos::platform::ProcessRegistry registry(manifest_dir);
    httplib::Server server;
    htwos::platform::registerRoutes(server, registry);
    std::cout << htwos::platform::kServiceName << " :" << port
              << " manifests=" << manifest_dir << std::endl;
    if (!server.listen("0.0.0.0", port)) {
        return 1;
    }
    return 0;
}