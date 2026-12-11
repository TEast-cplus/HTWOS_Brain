#include "htwos/model/http_llm_client.hpp"

#include <cstdlib>

#include <httplib.h>

#include "htwos/common/trace_log.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::traceLog;

namespace htwos::model {

namespace {

struct ParsedBaseUrl {
    std::string host{"127.0.0.1"};
    int port{8000};
    std::string path_prefix;
};

ParsedBaseUrl parseBaseUrl(const std::string& base_url)
{
    ParsedBaseUrl out;
    std::string rest = base_url;
    if (rest.rfind("http://", 0) == 0) {
        rest = rest.substr(7);
    } else if (rest.rfind("https://", 0) == 0) {
        rest = rest.substr(8);
    }
    const auto slash = rest.find('/');
    const std::string host_port = slash == std::string::npos ? rest : rest.substr(0, slash);
    if (slash != std::string::npos) {
        out.path_prefix = rest.substr(slash);
        if (!out.path_prefix.empty() && out.path_prefix.back() == '/') {
            out.path_prefix.pop_back();
        }
    }
    const auto colon = host_port.find(':');
    if (colon != std::string::npos) {
        out.host = host_port.substr(0, colon);
        out.port = std::stoi(host_port.substr(colon + 1));
    } else {
        out.host = host_port;
    }
    return out;
}

std::string chatPath(const PlatformConfig& platform)
{
    std::string sub = platform.runtime_chat_path.empty()
                          ? std::string("/chat/completions")
                          : platform.runtime_chat_path;
    if (!sub.empty() && sub.front() != '/') {
        sub.insert(sub.begin(), '/');
    }
    return sub;
}

std::optional<std::string> postChat(const PlatformConfig& platform,
                                    const nlohmann::json& body)
{
    const ParsedBaseUrl endpoint = parseBaseUrl(platform.runtime_base_url);
    httplib::Client client(endpoint.host, endpoint.port);
    client.set_connection_timeout(5, 0);
    client.set_read_timeout(90, 0);
    const std::string path = endpoint.path_prefix + chatPath(platform);
    const auto response = client.Post(path.c_str(), body.dump(), "application/json");
    if (!response || response->status < 200 || response->status >= 300) {
        traceLog(LogLevel::Warn, "P05-HTTP-LLM", ChainPhase::Fail,
                 "HTTP chat/completions 失败",
                 {{"path", path},
                  {"status", std::to_string(response ? response->status : 0)}});
        return std::nullopt;
    }
    nlohmann::json parsed =
        nlohmann::json::parse(response->body, nullptr, false);
    if (parsed.is_discarded()) {
        return std::nullopt;
    }
    if (parsed.contains("choices") && parsed["choices"].is_array() &&
        !parsed["choices"].empty()) {
        const auto& choice = parsed["choices"][0];
        if (choice.contains("message") &&
            choice["message"].contains("content")) {
            return choice["message"]["content"].get<std::string>();
        }
    }
    return std::nullopt;
}

}  // namespace

bool httpInferEnabled()
{
    const char* flag = std::getenv("HTWOS_MODEL_HTTP_INFER");
    return flag && (*flag == '1' || *flag == 't' || *flag == 'T');
}

std::optional<nlohmann::json> tryHttpLlmChat(
    const PlatformConfig& platform, const nlohmann::json& messages,
    int max_tokens_override, double temperature_override)
{
    if (!platform.httpRuntime() || platform.runtime_base_url.empty()) {
        return std::nullopt;
    }
    if (!httpInferEnabled()) {
        return std::nullopt;
    }
    const int max_tokens = max_tokens_override > 0 ? max_tokens_override
                                                   : platform.max_new_tokens;
    const double temperature = temperature_override >= 0.0
                                   ? temperature_override
                                   : platform.temperature;
    traceLog(LogLevel::Info, "P05-HTTP-LLM", ChainPhase::Plan,
             "HTTP chat（model_name，非 path）",
             {{"base_url", platform.runtime_base_url},
              {"model", platform.httpModelName()}});

    nlohmann::json body = {{"model", platform.httpModelName()},
                           {"messages", messages},
                           {"max_tokens", max_tokens},
                           {"temperature", temperature},
                           {"top_p", platform.top_p}};
    const auto text = postChat(platform, body);
    if (!text) {
        return std::nullopt;
    }
    return nlohmann::json{{"engine", "http_llm"},
                          {"backend", platform.runtime_backend},
                          {"model_name", platform.httpModelName()},
                          {"semantic_text", *text}};
}

std::optional<nlohmann::json> tryHttpLlmInfer(const PlatformConfig& platform,
                                              const std::string& prompt)
{
    return tryHttpLlmChat(
        platform,
        nlohmann::json::array({{{"role", "user"}, {"content", prompt}}}));
}

}  // namespace htwos::model