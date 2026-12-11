#include "htwos/model/native_provider.hpp"

#include <memory>
#include <unordered_set>

#include "htwos/common/trace_log.hpp"
#include "htwos/model/platform_config.hpp"

#if !defined(HTWOS_MODEL_RUNTIME_MODULE)
#include "htwos/model/http_llm_client.hpp"
#endif

#if defined(HTWOS_MODEL_RUNTIME_MODULE)
#include "htwos/model/model_provider.hpp"
#include "htwos/model/providers/oellm/oellm_provider.hpp"
#include "htwos/model/providers/rkllm/rkllm_provider.hpp"
#endif

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::clipLogText;
using htwos::common::traceLog;

namespace htwos::model {

namespace {

const PlatformConfig* activePlatform()
{
    return PlatformConfigStore::instance().active();
}

#if !defined(HTWOS_MODEL_RUNTIME_MODULE)

nlohmann::json inferWithOptionalHttp(const std::string& engine_stub,
                                     const ModelManifest& manifest,
                                     const nlohmann::json& input,
                                     const char* log_module)
{
    const std::string prompt = input.value("prompt", input.dump());
    if (const PlatformConfig* platform = activePlatform()) {
        if (auto http_out = tryHttpLlmInfer(*platform, prompt)) {
            return *http_out;
        }
    }
    traceLog(LogLevel::Info, log_module, ChainPhase::Plan, "Native 桩推理",
             {{"model_id", manifest.model_id},
              {"goal", clipLogText(prompt, 80)}});
    return {{"engine", engine_stub},
            {"semantic_text", prompt},
            {"used_artifact_path", false}};
}
#endif

class StubNativeProvider final : public INativeModelProvider {
 public:
    std::string providerName() const override { return "StubNativeProvider"; }

    bool load(const ModelManifest& manifest, std::string&) override
    {
        m_loaded.insert(manifest.model_id);
        return true;
    }

    void unload(const std::string& model_id) override { m_loaded.erase(model_id); }

    nlohmann::json infer(const ModelManifest& manifest,
                         const nlohmann::json& input,
                         std::string& error) override
    {
        if (!m_loaded.count(manifest.model_id)) {
            error = "stub: model not loaded";
            return {};
        }
#if defined(HTWOS_MODEL_RUNTIME_MODULE)
        const std::string prompt = input.value("prompt", input.dump());
        traceLog(LogLevel::Info, "P05-Stub", ChainPhase::Plan, "Stub 推理",
                 {{"model_id", manifest.model_id},
                  {"goal", clipLogText(prompt, 80)}});
        return {{"engine", "stub"},
                {"semantic_text", prompt},
                {"used_artifact_path", false}};
#else
        return inferWithOptionalHttp("stub", manifest, input, "P05-Stub");
#endif
    }

 private:
    std::unordered_set<std::string> m_loaded;
};

#if defined(HTWOS_MODEL_RUNTIME_MODULE)

nlohmann::json fromInferOutput(const InferOutput& out, std::string& error)
{
    if (!out.ok) {
        error = out.error;
        return {};
    }
    return out.body;
}

class RkllmNativeProvider final : public INativeModelProvider {
 public:
    std::string providerName() const override { return "RKLLM_HttpProvider"; }

    bool load(const ModelManifest& manifest, std::string& error) override
    {
        if (!manifest.target_soc.empty() && manifest.target_soc != "rk3588") {
            error = "RKLLM backend expects target_soc=rk3588";
            return false;
        }
        const PlatformConfig* platform = activePlatform();
        if (!platform) {
            error = "platform config not loaded";
            return false;
        }
        if (!m_impl.load(*platform, error)) {
            return false;
        }
        m_loaded.insert(manifest.model_id);
        traceLog(LogLevel::Info, "P05-RKLLM", ChainPhase::Entry,
                 "RKLLM HTTP Provider 已就绪（path 仅本地登记）",
                 {{"model_id", manifest.model_id},
                  {"artifact_path",
                   platform->model_artifact_path.empty() ? std::string("-")
                                                         : platform->model_artifact_path}});
        return true;
    }

    void unload(const std::string& model_id) override
    {
        m_loaded.erase(model_id);
        if (m_loaded.empty()) {
            m_impl.unload();
        }
    }

    nlohmann::json infer(const ModelManifest& manifest,
                         const nlohmann::json& input,
                         std::string& error) override
    {
        if (!m_loaded.count(manifest.model_id)) {
            error = "RKLLM runtime: model not loaded";
            return {};
        }
        InferInput req;
        req.payload = input;
        return fromInferOutput(m_impl.infer(req), error);
    }

 private:
    HttpRkllmProvider m_impl;
    std::unordered_set<std::string> m_loaded;
};

class OeLlmNativeProvider final : public INativeModelProvider {
 public:
    std::string providerName() const override { return "OE_LLM_HttpProvider"; }

    bool load(const ModelManifest& manifest, std::string& error) override
    {
        if (!manifest.target_soc.empty() && manifest.target_soc != "rdk_s100") {
            error = "OE-LLM backend expects target_soc=rdk_s100";
            return false;
        }
        const PlatformConfig* platform = activePlatform();
        if (!platform) {
            error = "platform config not loaded";
            return false;
        }
        if (!m_impl.load(*platform, error)) {
            return false;
        }
        m_loaded.insert(manifest.model_id);
        traceLog(LogLevel::Info, "P05-OE-LLM", ChainPhase::Entry,
                 "OE-LLM HTTP Provider 已就绪",
                 {{"model_id", platform->model_id},
                  {"http_model_name", platform->httpModelName()},
                  {"base_url", platform->runtime_base_url}});
        return true;
    }

    void unload(const std::string& model_id) override
    {
        m_loaded.erase(model_id);
        if (m_loaded.empty()) {
            m_impl.unload();
        }
    }

    nlohmann::json infer(const ModelManifest& manifest,
                         const nlohmann::json& input,
                         std::string& error) override
    {
        if (!m_loaded.count(manifest.model_id)) {
            error = "OE-LLM runtime: model not loaded";
            return {};
        }
        InferInput req;
        req.payload = input;
        return fromInferOutput(m_impl.infer(req), error);
    }

 private:
    HttpOellmProvider m_impl;
    std::unordered_set<std::string> m_loaded;
};

#else

class RkllmNativeProvider final : public INativeModelProvider {
 public:
    std::string providerName() const override { return "RKLLM_NativeProvider"; }

    bool load(const ModelManifest& manifest, std::string& error) override
    {
        if (!manifest.target_soc.empty() && manifest.target_soc != "rk3588") {
            error = "RKLLM backend expects target_soc=rk3588";
            return false;
        }
        m_loaded.insert(manifest.model_id);
        return true;
    }

    void unload(const std::string& model_id) override { m_loaded.erase(model_id); }

    nlohmann::json infer(const ModelManifest& manifest,
                         const nlohmann::json& input,
                         std::string& error) override
    {
        if (!m_loaded.count(manifest.model_id)) {
            error = "RKLLM runtime: model not loaded";
            return {};
        }
        auto out = inferWithOptionalHttp("rkllm_runtime_stub", manifest, input,
                                         "P05-RKLLM");
        out["quantization"] =
            manifest.quantization.empty() ? "w8a8" : manifest.quantization;
        return out;
    }

 private:
    std::unordered_set<std::string> m_loaded;
};

class OeLlmNativeProvider final : public INativeModelProvider {
 public:
    std::string providerName() const override { return "OE_LLM_NativeProvider"; }

    bool load(const ModelManifest& manifest, std::string& error) override
    {
        if (!manifest.target_soc.empty() && manifest.target_soc != "rdk_s100") {
            error = "OE-LLM backend expects target_soc=rdk_s100";
            return false;
        }
        m_loaded.insert(manifest.model_id);
        return true;
    }

    void unload(const std::string& model_id) override { m_loaded.erase(model_id); }

    nlohmann::json infer(const ModelManifest& manifest,
                         const nlohmann::json& input,
                         std::string& error) override
    {
        if (!m_loaded.count(manifest.model_id)) {
            error = "OE-LLM runtime: model not loaded";
            return {};
        }
        auto out = inferWithOptionalHttp("oe_llm_runtime_stub", manifest, input,
                                         "P05-OE-LLM");
        out["model_pack"] = "official";
        return out;
    }

 private:
    std::unordered_set<std::string> m_loaded;
};

#endif

}  // namespace

std::unique_ptr<INativeModelProvider> createNativeProvider(
    NativeBackendKind kind)
{
    switch (kind) {
    case NativeBackendKind::kRkllmNative:
        return std::make_unique<RkllmNativeProvider>();
    case NativeBackendKind::kOeLlmNative:
        return std::make_unique<OeLlmNativeProvider>();
    default:
        return std::make_unique<StubNativeProvider>();
    }
}

}  // namespace htwos::model