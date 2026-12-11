#include <gtest/gtest.h>

#include "htwos/model/ai_router.hpp"
#include "htwos/model/inference_runtime.hpp"
#include "htwos/model/inference_scheduler.hpp"
#include "htwos/model/model_manager.hpp"
#include "htwos/model/registry.hpp"

TEST(ModelRegistry, requiresHashBeforeLoad)
{
    htwos::model::ModelRegistry registry;
    htwos::model::AIRouter router;
    htwos::model::InferenceScheduler scheduler;
    htwos::model::InferenceRuntime runtime(router, scheduler);
    htwos::model::ModelManager manager(registry, runtime);

    manager.registerManifest({{"model_id", "m1"},
                              {"model_contract_version", "1.0.0"}});
    std::string error;
    EXPECT_FALSE(manager.load("m1", error));
    manager.registerManifest({{"model_id", "m2"},
                              {"model_contract_version", "1.0.0"},
                              {"model_hash", "abc"}});
    EXPECT_TRUE(manager.load("m2", error));
}

TEST(InferenceRuntime, inferWhenRegistryUnreachable)
{
    htwos::model::ModelRegistry registry;
    htwos::model::AIRouter router;
    htwos::model::InferenceScheduler scheduler;
    htwos::model::InferenceRuntime runtime(router, scheduler);
    htwos::model::ModelManager manager(registry, runtime);

    manager.registerManifest(
        {{"model_id", "intent.understand.v1"},
         {"model_contract_version", "1.0.0"},
         {"model_type", "language"},
         {"model_hash", "x"}});
    std::string error;
    ASSERT_TRUE(manager.load("intent.understand.v1", error));
    manager.setRegistryReachable(false);

    htwos::model::UnifiedInferRequest req;
    req.model_id = "intent.understand.v1";
    req.caller = htwos::model::InferenceCaller::kAgent;
    req.input = {{"prompt", "导航到厨房"}};
    const auto out = manager.inferUnified(req);
    EXPECT_TRUE(out.value("success", false));
    EXPECT_TRUE(runtime.isLoaded("intent.understand.v1"));
}