#include "htwos/model/intent_json_parser.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <vector>

namespace htwos::model {

namespace {

std::string mapActionToTag(const std::string& action)
{
    if (action == "navigate") {
        return "navigate";
    }
    if (action == "pick" || action == "grasp") {
        return "grasp";
    }
    if (action == "place") {
        return "place";
    }
    if (action == "observe") {
        return "observe";
    }
    return "observe";
}

void appendUniqueTag(nlohmann::json& tags, const std::string& tag)
{
    for (const auto& existing : tags) {
        if (existing.get<std::string>() == tag) {
            return;
        }
    }
    tags.push_back(tag);
}

std::string skillForAction(const std::string& action)
{
    if (action == "navigate" || action == "wait") {
        return "navigate_to";
    }
    if (action == "pick" || action == "grasp") {
        return "grasp_object";
    }
    if (action == "place") {
        return "place_object";
    }
    if (action == "observe") {
        return "observe_scene";
    }
    return {};
}

nlohmann::json synthesizePlanSteps(const nlohmann::json& parsed)
{
    nlohmann::json plan = nlohmann::json::array();
    std::size_t seq = 0;
    const auto append = [&](const std::string& skill_id,
                            const std::string& note) {
        if (skill_id.empty()) {
            return;
        }
        ++seq;
        plan.push_back({{"step_id", "s" + std::to_string(seq)},
                        {"skill_id", skill_id},
                        {"note", note}});
    };

    const std::string target = parsed.value("target", std::string{});
    const std::string location = parsed.value("location", std::string{});
    std::string primary =
        parsed.value("primary_intent", parsed.value("intent", std::string{}));

    if (parsed.contains("intents") && parsed["intents"].is_array() &&
        !parsed["intents"].empty()) {
        std::vector<nlohmann::json> intent_items;
        for (const auto& item : parsed["intents"]) {
            if (item.is_object()) {
                intent_items.push_back(item);
            }
        }
        std::stable_sort(
            intent_items.begin(), intent_items.end(),
            [](const nlohmann::json& a, const nlohmann::json& b) {
                const std::string aa = a.value("action", "");
                const std::string bb = b.value("action", "");
                const auto rank = [](const std::string& action) {
                    if (action == "observe") {
                        return 0;
                    }
                    if (action == "navigate" || action == "wait") {
                        return 1;
                    }
                    if (action == "pick" || action == "grasp") {
                        return 3;
                    }
                    if (action == "place") {
                        return 4;
                    }
                    return 5;
                };
                return rank(aa) < rank(bb);
            });
        for (const auto& item : intent_items) {
            const std::string action = item.value("action", std::string{});
            const std::string loc = item.value("location", location);
            const std::string tgt = item.value("target", target);
            if (action == "navigate" || action == "wait") {
                append("navigate_to",
                       loc.empty() ? std::string{"导航"} : "导航至" + loc);
            } else if (action == "pick" || action == "grasp") {
                if (!tgt.empty()) {
                    append("recognize_target", "识别" + tgt);
                }
                append("grasp_object", tgt.empty() ? std::string{"抓取"} : "抓取" + tgt);
            } else if (action == "place") {
                append("place_object", tgt.empty() ? std::string{"放置"} : "放置" + tgt);
            } else if (action == "observe") {
                append("observe_scene", "观察场景");
            }
        }
        if (!plan.empty()) {
            return plan;
        }
    }

    const bool wants_nav =
        primary == "navigate" || !location.empty() ||
        (!target.empty() &&
         (primary == "pick" || primary == "grasp" || primary == "unknown"));
    const bool wants_pick = primary == "pick" || primary == "grasp";

    if (wants_nav) {
        append("navigate_to",
               location.empty() ? std::string{"导航"} : "导航至" + location);
    }
    if (wants_pick && !target.empty()) {
        append("recognize_target", "识别" + target);
        append("grasp_object", "抓取" + target);
    } else if (!target.empty() && wants_nav) {
        append("recognize_target", "识别" + target);
        append("grasp_object", "抓取" + target);
    }
    return plan;
}

std::string trimAscii(const std::string& value)
{
    std::size_t begin = 0;
    while (begin < value.size() &&
           std::isspace(static_cast<unsigned char>(value[begin]))) {
        ++begin;
    }
    std::size_t end = value.size();
    while (end > begin &&
           std::isspace(static_cast<unsigned char>(value[end - 1]))) {
        --end;
    }
    return value.substr(begin, end - begin);
}

nlohmann::json expandCompositePlanSteps(const nlohmann::json& steps)
{
    if (!steps.is_array()) {
        return steps;
    }
    nlohmann::json out = nlohmann::json::array();
    std::size_t generated = 0;
    for (const auto& step : steps) {
        if (!step.is_object()) {
            continue;
        }
        const std::string skill_id = step.value("skill_id", std::string{});
        if (skill_id.find('|') == std::string::npos) {
            out.push_back(step);
            continue;
        }
        std::stringstream stream(skill_id);
        std::string part;
        while (std::getline(stream, part, '|')) {
            part = trimAscii(part);
            if (part.empty()) {
                continue;
            }
            ++generated;
            nlohmann::json row = step;
            row["skill_id"] = part;
            row["step_id"] = "s" + std::to_string(generated);
            out.push_back(std::move(row));
        }
    }
    return out;
}

nlohmann::json normalizedPlanSteps(const nlohmann::json& parsed)
{
    if (parsed.contains("plan_steps") && parsed["plan_steps"].is_array() &&
        !parsed["plan_steps"].empty()) {
        return expandCompositePlanSteps(parsed["plan_steps"]);
    }
    return synthesizePlanSteps(parsed);
}

}  // namespace

std::optional<nlohmann::json> extractJsonObject(const std::string& text)
{
    std::string trimmed = text;
    const auto fence = trimmed.find("```");
    if (fence != std::string::npos) {
        const auto start = trimmed.find('{', fence);
        const auto end = trimmed.rfind('}');
        if (start != std::string::npos && end != std::string::npos && end > start) {
            trimmed = trimmed.substr(start, end - start + 1);
        }
    } else {
        const auto start = trimmed.find('{');
        const auto end = trimmed.rfind('}');
        if (start != std::string::npos && end != std::string::npos && end > start) {
            trimmed = trimmed.substr(start, end - start + 1);
        }
    }
    nlohmann::json parsed = nlohmann::json::parse(trimmed, nullptr, false);
    if (parsed.is_discarded() || !parsed.is_object()) {
        return std::nullopt;
    }
    return parsed;
}

nlohmann::json intentOutputFromParsedLlm(const nlohmann::json& parsed,
                                         const std::string& model_id,
                                         const std::string& user_prompt)
{
    nlohmann::json tags = nlohmann::json::array();
    const std::string primary = parsed.value("primary_intent", "unknown");
    appendUniqueTag(tags, mapActionToTag(primary));

    if (parsed.contains("intents") && parsed["intents"].is_array()) {
        for (const auto& item : parsed["intents"]) {
            appendUniqueTag(tags, mapActionToTag(item.value("action", "")));
        }
    }
    if (tags.empty()) {
        tags.push_back("observe");
    }

    nlohmann::json entities = nlohmann::json::array();
    if (!parsed.value("target", std::string{}).empty()) {
        entities.push_back(
            {{"type", "object"}, {"text", parsed["target"].get<std::string>()}});
    }
    if (!parsed.value("location", std::string{}).empty()) {
        entities.push_back(
            {{"type", "location"},
             {"text", parsed["location"].get<std::string>()}});
    }

    return {{"engine", "intent_llm_v1"},
            {"model_id", model_id},
            {"semantic_goal", user_prompt},
            {"intent_tags", tags},
            {"confidence", parsed.value("confidence", 0.5)},
            {"entities", entities},
            {"parsed", parsed},
            {"plan_steps", normalizedPlanSteps(parsed)},
            {"primary_intent", primary},
            {"target", parsed.value("target", std::string{})},
            {"location", parsed.value("location", std::string{})}};
}

}  // namespace htwos::model