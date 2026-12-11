#include <iostream>

#include <httplib.h>

#include "htwos/common/trace_file_sink.hpp"
#include "htwos/model/ai_router.hpp"
#include "htwos/model/http_server.hpp"
#include "htwos/model/inference_scheduler.hpp"
#include "htwos/model/inference_runtime.hpp"
#include "htwos/model/model_manager.hpp"
#include "htwos/model/platform_config.hpp"
#include "htwos/model/registry.hpp"

namespace {

void seedModels(htwos::model::ModelManager& manager)
{
    auto reg = [&](nlohmann::json manifest) {
        manager.registerManifest(std::move(manifest));
    };
    reg({{"model_id", "intent.understand.v1"},
         {"model_version", "1.0.0"},
         {"model_contract_version", "1.0.0"},
         {"model_type", "intent"},
         {"model_format", "rules"},
         {"model_hash", "sha256:demo-intent"},
         {"backend", "stub"},
         {"target_soc", "rk3588"},
         {"io_contract",
          {{"input", nlohmann::json::array({"prompt", "context"})},
           {"output",
            nlohmann::json::array({"intent_tags", "semantic_goal", "plan_steps"})}}}});
    reg({{"model_id", "intent.llm.v1"},
         {"model_version", "1.0.0"},
         {"model_contract_version", "1.0.0"},
         {"model_type", "intent"},
         {"model_format", "http_llm"},
         {"model_hash", "sha256:intent-llm-proxy"},
         {"backend", "http"},
         {"target_soc", "rdk_s100"},
         {"io_contract",
          {{"input", nlohmann::json::array({"prompt", "context", "task"})},
           {"output",
            nlohmann::json::array({"intent_tags", "plan_steps", "parsed"})}}}});
    reg({{"model_id", "yolo.detect.v1"},
         {"model_version", "1.0.0"},
         {"model_contract_version", "1.0.0"},
         {"model_type", "detection"},
         {"model_format", "rknn"},
         {"model_hash", "sha256:demo-yolo"},
         {"backend", "rkllm_native"},
         {"target_soc", "rk3588"},
         {"quantization", "w8a8"}});
    reg({{"model_id", "vla.policy.v1"},
         {"model_version", "1.0.0"},
         {"model_contract_version", "1.0.0"},
         {"model_type", "vla"},
         {"model_format", "rkllm"},
         {"model_hash", "sha256:demo-vla"},
         {"backend", "rkllm_native"},
         {"target_soc", "rk3588"},
         {"quantization", "w8a8"}});
    reg({{"model_id", "vlm.scene.v1"},
         {"model_version", "1.0.0"},
         {"model_contract_version", "1.0.0"},
         {"model_type", "vlm"},
         {"model_format", "rkllm"},
         {"model_hash", "sha256:demo-vlm"},
         {"backend", "rkllm_native"},
         {"target_soc", "rk3588"},
         {"quantization", "w8a8"}});
    reg({{"model_id", "vlm.scene.s100"},
         {"model_version", "1.0.0"},
         {"model_contract_version", "1.0.0"},
         {"model_type", "vlm"},
         {"model_format", "oe_llm"},
         {"model_hash", "sha256:demo-vlm-s100"},
         {"backend", "oe_llm_native"},
         {"target_soc", "rdk_s100"},
         {"quantization", "official"}});

    std::string err;
    manager.load("intent.understand.v1", err);
    manager.load("intent.llm.v1", err);
}

}  // namespace

int main(int argc, char** argv)
{
    htwos::common::initServiceFileLogging("model_runtime_cpp");

    int port = 8092;
    for (int i = 1; i < argc; ++i) {
        if (std::string("--port") == argv[i] && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        }
    }

    std::string platform_error;
    if (!htwos::model::PlatformConfigStore::instance().loadActive(
            platform_error)) {
        std::cerr << "platform config: " << platform_error
                  << " (continue with defaults)\n";
    }

    int max_concurrent = 2;
    if (const htwos::model::PlatformConfig* platform =
            htwos::model::PlatformConfigStore::instance().active()) {
        if (platform->concurrency > 0) {
            max_concurrent = platform->concurrency;
        }
    }

    htwos::model::ModelRegistry registry;
    htwos::model::AIRouter router;
    htwos::model::InferenceScheduler scheduler(max_concurrent);
    htwos::model::InferenceRuntime runtime(router, scheduler);
    htwos::model::ModelManager manager(registry, runtime);

    seedModels(manager);

    httplib::Server server;
    htwos::model::registerRoutes(server, manager, runtime, registry);
    std::cout << "model-runtime (P05) registry+runtime :" << port << std::endl;
    return server.listen("0.0.0.0", port) ? 0 : 1;
}