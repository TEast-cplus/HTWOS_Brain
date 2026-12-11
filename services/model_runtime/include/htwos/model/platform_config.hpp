#pragma once

#include <filesystem>
#include <optional>
#include <string>

namespace htwos::model {

/** 平台 YAML（config/rk3588.yaml | rdk_s100.yaml）解析结果 */
struct PlatformConfig {
    std::string platform_name;
    std::string architecture;
    std::string os;

    std::string model_id;
    std::string model_family;
    /** 本地制品路径；HTTP 推理不使用此字段 */
    std::string model_artifact_path;

    std::string runtime_backend;
    std::string runtime_mode;
    std::string runtime_base_url;
    /** 相对 base_url path 的路径，默认 /chat/completions */
    std::string runtime_chat_path{"/chat/completions"};
    std::string runtime_model_name;

    bool intent_use_llm{false};
    std::string intent_model_id{"intent.llm.v1"};

    int context_length{1024};
    int max_new_tokens{256};
    int concurrency{1};
    double temperature{0.7};
    double top_p{0.8};
    bool enable_thinking{false};

    bool httpRuntime() const { return runtime_mode == "http"; }

    /** 推理请求使用的逻辑模型名（非 path） */
    std::string httpModelName() const;
};

class PlatformConfigStore {
 public:
    static PlatformConfigStore& instance();

    bool loadFromFile(const std::filesystem::path& yaml_path, std::string& error);

    bool loadActive(std::string& error);

    const PlatformConfig* active() const { return m_active ? &*m_active : nullptr; }

    void clear() { m_active.reset(); }

 private:
    std::optional<PlatformConfig> m_active;
};

std::filesystem::path resolvePlatformConfigPath();

}  // namespace htwos::model