#include "htwos/model/intent_inferencer.hpp"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <filesystem>

#include "htwos/common/trace_log.hpp"
#include "htwos/model/http_llm_client.hpp"
#include "htwos/model/intent_json_parser.hpp"
#include "htwos/model/platform_config.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::traceLog;

namespace htwos::model {

namespace {

std::filesystem::path repoRoot()
{
    if (const char* root = std::getenv("HTWOS_BRAIN_ROOT")) {
        return std::filesystem::path(root);
    }
    return std::filesystem::current_path();
}

std::filesystem::path weightsPath()
{
    return repoRoot() / "data" / "models" / "intent.understand.v1.weights.json";
}

std::filesystem::path intentSystemPromptPath()
{
    return repoRoot() / "data" / "models" / "intent_parser.system.prompt";
}

std::string lowerCopy(std::string text)
{
    for (auto& c : text) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return text;
}

bool containsKw(const std::string& haystack, const std::string& kw)
{
    if (kw.empty()) {
        return false;
    }
    const std::string h = lowerCopy(haystack);
    const std::string k = lowerCopy(kw);
    return h.find(k) != std::string::npos;
}

bool envTruthy(const char* name)
{
    const char* flag = std::getenv(name);
    return flag && (*flag == '1' || *flag == 't' || *flag == 'T' || *flag == 'y' ||
                    *flag == 'Y');
}

bool shouldUseLlm(const std::string& model_id)
{
    if (model_id == "intent.llm.v1") {
        return true;
    }
    if (model_id != "intent.understand.v1") {
        return false;
    }
    if (envTruthy("HTWOS_INTENT_USE_LLM")) {
        return true;
    }
    const PlatformConfig* platform = PlatformConfigStore::instance().active();
    return platform && platform->intent_use_llm;
}

std::string readTextFile(const std::filesystem::path& path)
{
    std::ifstream in(path);
    if (!in) {
        return {};
    }
    return std::string(std::istreambuf_iterator<char>(in),
                       std::istreambuf_iterator<char>());
}

}  // namespace

const nlohmann::json& IntentInferencer::weights()
{
    static nlohmann::json cached = []() {
        const auto path = weightsPath();
        if (!std::filesystem::is_regular_file(path)) {
            return nlohmann::json::object();
        }
        std::ifstream in(path);
        return nlohmann::json::parse(in, nullptr, false);
    }();
    return cached;
}

nlohmann::json IntentInferencer::inferRule(const std::string& model_id,
                                           const std::string& prompt)
{
    const auto& w = weights();
    const auto& tag_cfg = w.value("tags", nlohmann::json::object());
    nlohmann::json scores = nlohmann::json::object();
    nlohmann::json tags = nlohmann::json::array();
    double best = 0.0;

    for (auto it = tag_cfg.begin(); it != tag_cfg.end(); ++it) {
        const std::string tag = it.key();
        double score = 0.0;
        for (const auto& kw : it.value().value("keywords", nlohmann::json::array())) {
            if (kw.is_string() && containsKw(prompt, kw.get<std::string>())) {
                score += 1.0;
            }
        }
        scores[tag] = score;
        if (score > 0.0) {
            tags.push_back(tag);
        }
        if (score > best) {
            best = score;
        }
    }
    if (tags.empty()) {
        tags.push_back("observe");
        scores["observe"] = 0.1;
    }

    nlohmann::json entities = nlohmann::json::array();
    const auto& ent_cfg = w.value("entities", nlohmann::json::object());
    for (auto it = ent_cfg.begin(); it != ent_cfg.end(); ++it) {
        for (const auto& phrase : it.value()) {
            if (phrase.is_string() && containsKw(prompt, phrase.get<std::string>())) {
                entities.push_back(
                    {{"type", it.key()}, {"text", phrase.get<std::string>()}});
            }
        }
    }

    nlohmann::json output = {{"engine", w.value("engine", "intent_v1")},
                             {"model_id", model_id},
                             {"semantic_goal", prompt},
                             {"intent_tags", tags},
                             {"tag_scores", scores},
                             {"entities", entities},
                             {"plan_steps", nlohmann::json::array()},
                             {"confidence", best > 0 ? best / (best + 0.5) : 0.2}};

    return {{"success", true}, {"model_id", model_id}, {"output", output},
            {"stats", {{"latency_ms", 1}}}};
}

nlohmann::json IntentInferencer::infer(const std::string& model_id,
                                       const nlohmann::json& input)
{
    const std::string prompt = input.value("prompt", "");
    if (prompt.empty()) {
        return {{"success", false},
                {"error", {{"code", "E-MDL-2001"}, {"message", "missing prompt"}}}};
    }

    if (!shouldUseLlm(model_id)) {
        return IntentInferencer::inferRule(model_id, prompt);
    }

    std::string platform_err;
    PlatformConfigStore::instance().loadActive(platform_err);

    const PlatformConfig* platform = PlatformConfigStore::instance().active();
    if (!httpInferEnabled()) {
        traceLog(LogLevel::Warn, "P05-Intent-LLM", ChainPhase::Fail,
                 "未开启 HTWOS_MODEL_HTTP_INFER，回退规则意图",
                 {{"model_id", model_id}});
        nlohmann::json fallback =
            IntentInferencer::inferRule("intent.understand.v1", prompt);
        if (fallback.contains("output")) {
            fallback["output"]["llm_fallback"] = true;
            fallback["output"]["llm_skip_reason"] =
                "set HTWOS_MODEL_HTTP_INFER=1 on P05 process and restart stack";
        }
        return fallback;
    }

    if (!platform || !platform->httpRuntime()) {
        traceLog(LogLevel::Warn, "P05-Intent-LLM", ChainPhase::Fail,
                 "无 HTTP 平台配置，回退规则意图",
                 {{"model_id", model_id}});
        nlohmann::json fallback =
            IntentInferencer::inferRule("intent.understand.v1", prompt);
        if (fallback.contains("output")) {
            fallback["output"]["llm_fallback"] = true;
            fallback["output"]["llm_skip_reason"] =
                "set HTWOS_PLATFORM_CONFIG=config/rdk_s100.lab.yaml on P05 and "
                "restart";
        }
        return fallback;
    }

    std::string system = readTextFile(intentSystemPromptPath());
    if (system.empty()) {
        system =
            "你是机器人任务解析器。只输出 JSON，含 primary_intent、target、location、"
            "confidence、plan_steps 数组；每步 skill_id 只能是一个技能名，禁止用 | 连接多个技能。";
    }

    const nlohmann::json messages =
        nlohmann::json::array({{{"role", "system"}, {"content", system}},
                               {{"role", "user"}, {"content", prompt}}});

    const auto http_out =
        tryHttpLlmChat(*platform, messages, 384, platform->temperature);
    if (!http_out || !http_out->contains("semantic_text")) {
        traceLog(LogLevel::Warn, "P05-Intent-LLM", ChainPhase::Fail,
                 "LLM 调用失败，回退规则意图", {{"model_id", model_id}});
        nlohmann::json fallback =
            IntentInferencer::inferRule("intent.understand.v1", prompt);
        if (fallback.contains("output")) {
            fallback["output"]["llm_fallback"] = true;
        }
        return fallback;
    }

    const std::string text = (*http_out)["semantic_text"].get<std::string>();
    const auto parsed_opt = extractJsonObject(text);
    if (!parsed_opt) {
        traceLog(LogLevel::Warn, "P05-Intent-LLM", ChainPhase::Fail,
                 "LLM 输出非 JSON，回退规则",
                 {{"snippet", text.substr(0, std::min<size_t>(80, text.size()))}});
        nlohmann::json fallback =
            IntentInferencer::inferRule("intent.understand.v1", prompt);
        if (fallback.contains("output")) {
            fallback["output"]["llm_fallback"] = true;
            fallback["output"]["raw_llm_text"] = text;
        }
        return fallback;
    }

    const std::string resolved_id =
        model_id == "intent.understand.v1" ? "intent.llm.v1" : model_id;
    nlohmann::json output =
        intentOutputFromParsedLlm(*parsed_opt, resolved_id, prompt);
    output["raw_llm_text"] = text;

    traceLog(LogLevel::Info, "P05-Intent-LLM", ChainPhase::Exit,
             "LLM 意图解析完成",
             {{"model_id", resolved_id},
              {"primary", output.value("primary_intent", "")},
              {"plan_step_count",
               std::to_string(output.value("plan_steps", nlohmann::json::array()).size())}});

    return {{"success", true},
            {"model_id", resolved_id},
            {"output", output},
            {"stats", {{"latency_ms", 0}, {"engine", "intent_llm_v1"}}}};
}

}  // namespace htwos::model