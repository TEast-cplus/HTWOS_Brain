#include "htwos/intelligence/model_client.hpp"

#include <cstdlib>

#include <httplib.h>

namespace htwos::intelligence {

namespace {

std::string envOr(const char* name, const char* fallback)
{
    const char* value = std::getenv(name);
    return (value && *value) ? std::string(value) : std::string(fallback);
}

}  // namespace

ModelClient::ModelClient(ModelClientConfig config) : m_config(std::move(config))
{
    if (m_config.base_url.empty()) {
        m_config.base_url = envOr("HTWOS_MODEL_URL", "http://127.0.0.1:8092");
    }
    if (m_config.intent_model_id == "intent.understand.v1") {
        const char* explicit_model = std::getenv("HTWOS_INTENT_MODEL");
        if (explicit_model && *explicit_model) {
            m_config.intent_model_id = explicit_model;
        } else if (std::getenv("HTWOS_INTENT_USE_LLM")) {
            m_config.intent_model_id = "intent.llm.v1";
        }
    }
}

nlohmann::json ModelClient::intentUnderstanding(
    const std::string& goal_text, const nlohmann::json& context) const
{
    httplib::Client client(m_config.base_url);
    client.set_connection_timeout(m_config.timeout_sec, 0);
    client.set_read_timeout(m_config.timeout_sec, 0);

    client.Post(("/v1/models/" + m_config.intent_model_id + "/load").c_str(),
                "{}", "application/json");

    nlohmann::json body = {{"prompt", goal_text},
                           {"context", context},
                           {"task", "intent_understanding"}};
    const auto response = client.Post(
        ("/v1/models/" + m_config.intent_model_id + "/infer").c_str(),
        body.dump(), "application/json");
    if (!response || response->status < 200 || response->status >= 300) {
        return {{"success", false},
                {"fallback", true},
                {"intent_tags", nlohmann::json::array()},
                {"semantic_goal", goal_text}};
    }
    nlohmann::json parsed =
        nlohmann::json::parse(response->body, nullptr, false);
    if (parsed.is_discarded() || !parsed.value("success", false)) {
        return {{"success", false},
                {"fallback", true},
                {"intent_tags", nlohmann::json::array()},
                {"semantic_goal", goal_text}};
    }

    const nlohmann::json output = parsed.value("output", nlohmann::json::object());
    nlohmann::json tags = output.value("intent_tags", nlohmann::json::array());
    if (!tags.is_array() || tags.empty()) {
        return {{"success", false},
                {"fallback", true},
                {"intent_tags", nlohmann::json::array()},
                {"semantic_goal", goal_text},
                {"model_output", output}};
    }

    return {{"success", true},
            {"fallback", false},
            {"intent_tags", tags},
            {"semantic_goal", output.value("semantic_goal", goal_text)},
            {"entities", output.value("entities", nlohmann::json::array())},
            {"tag_scores", output.value("tag_scores", nlohmann::json::object())},
            {"confidence", output.value("confidence", 0.0)},
            {"plan_steps", output.value("plan_steps", nlohmann::json::array())},
            {"parsed", output.value("parsed", nlohmann::json::object())},
            {"target", output.value("target", std::string{})},
            {"location", output.value("location", std::string{})},
            {"model_output", output},
            {"engine", output.value("engine", "intent_v1")}};
}

}  // namespace htwos::intelligence