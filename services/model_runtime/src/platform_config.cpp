#include "htwos/model/platform_config.hpp"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>

#include "htwos/common/trace_log.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::traceLog;

namespace htwos::model {

namespace {

std::string trim(std::string_view text)
{
    std::size_t start = 0;
    while (start < text.size() &&
           std::isspace(static_cast<unsigned char>(text[start]))) {
        ++start;
    }
    std::size_t end = text.size();
    while (end > start &&
           std::isspace(static_cast<unsigned char>(text[end - 1]))) {
        --end;
    }
    return std::string(text.substr(start, end - start));
}

bool parseBool(std::string_view text)
{
    const std::string lower = trim(text);
    return lower == "true" || lower == "1" || lower == "yes";
}

std::string parseScalar(std::string_view text)
{
    std::string value = trim(text);
    if (value.size() >= 2 && '"' == value.front() && '"' == value.back()) {
        return value.substr(1, value.size() - 2);
    }
    if (value.size() >= 2 && '\'' == value.front() && '\'' == value.back()) {
        return value.substr(1, value.size() - 2);
    }
    return value;
}

}  // namespace

std::string PlatformConfig::httpModelName() const
{
    if (!runtime_model_name.empty()) {
        return runtime_model_name;
    }
    return model_id;
}

std::filesystem::path resolvePlatformConfigPath()
{
    if (const char* explicit_path = std::getenv("HTWOS_PLATFORM_CONFIG")) {
        if (*explicit_path) {
            return std::filesystem::path(explicit_path);
        }
    }
    std::string soc = "rk3588";
    if (const char* env_soc = std::getenv("HTWOS_SOC")) {
        if (*env_soc) {
            soc = env_soc;
        }
    }
    if (const char* root = std::getenv("HTWOS_BRAIN_ROOT")) {
        return std::filesystem::path(root) / "config" / (soc + ".yaml");
    }
    return std::filesystem::path("config") / (soc + ".yaml");
}

PlatformConfigStore& PlatformConfigStore::instance()
{
    static PlatformConfigStore store;
    return store;
}

bool PlatformConfigStore::loadFromFile(const std::filesystem::path& yaml_path,
                                       std::string& error)
{
    std::ifstream in(yaml_path);
    if (!in) {
        error = "cannot open platform config: " + yaml_path.string();
        return false;
    }
    PlatformConfig cfg;
    std::string section;
    std::string line;
    while (std::getline(in, line)) {
        const auto hash = line.find('#');
        if (hash != std::string::npos) {
            line = line.substr(0, hash);
        }
        line = trim(line);
        if (line.empty()) {
            continue;
        }
        if (!line.empty() && line.back() == ':' && line.find(' ') == std::string::npos) {
            section = line.substr(0, line.size() - 1);
            continue;
        }
        const auto colon = line.find(':');
        if (colon == std::string::npos) {
            continue;
        }
        const std::string key = trim(line.substr(0, colon));
        const std::string value = parseScalar(line.substr(colon + 1));
        if (section == "platform") {
            if (key == "name") {
                cfg.platform_name = value;
            } else if (key == "architecture") {
                cfg.architecture = value;
            } else if (key == "os") {
                cfg.os = value;
            }
        } else if (section == "model") {
            if (key == "id") {
                cfg.model_id = value;
            } else if (key == "family") {
                cfg.model_family = value;
            } else if (key == "path") {
                cfg.model_artifact_path = value;
            }
        } else if (section == "runtime") {
            if (key == "backend") {
                cfg.runtime_backend = value;
            } else if (key == "mode") {
                cfg.runtime_mode = value;
            } else if (key == "base_url") {
                cfg.runtime_base_url = value;
            } else if (key == "model_name") {
                cfg.runtime_model_name = value;
            } else if (key == "chat_path") {
                cfg.runtime_chat_path = value;
            }
        } else if (section == "intent") {
            if (key == "use_llm") {
                cfg.intent_use_llm = parseBool(value);
            } else if (key == "model_id") {
                cfg.intent_model_id = value;
            }
        } else if (section == "inference") {
            if (key == "context_length") {
                cfg.context_length = std::stoi(value);
            } else if (key == "max_new_tokens") {
                cfg.max_new_tokens = std::stoi(value);
            } else if (key == "concurrency") {
                cfg.concurrency = std::stoi(value);
            } else if (key == "temperature") {
                cfg.temperature = std::stod(value);
            } else if (key == "top_p") {
                cfg.top_p = std::stod(value);
            } else if (key == "enable_thinking") {
                cfg.enable_thinking = parseBool(value);
            }
        }
    }
    if (cfg.platform_name.empty()) {
        error = "platform.name missing in " + yaml_path.string();
        return false;
    }
    m_active = cfg;
    traceLog(LogLevel::Info, "P05-Platform", ChainPhase::Entry, "已加载平台配置",
             {{"platform", cfg.platform_name},
              {"backend", cfg.runtime_backend},
              {"runtime_mode", cfg.runtime_mode},
              {"model_id", cfg.model_id},
              {"http_model", cfg.httpModelName()},
              {"artifact_path", cfg.model_artifact_path.empty() ? std::string("-")
                                                              : cfg.model_artifact_path}});
    return true;
}

bool PlatformConfigStore::loadActive(std::string& error)
{
    return loadFromFile(resolvePlatformConfigPath(), error);
}

}  // namespace htwos::model