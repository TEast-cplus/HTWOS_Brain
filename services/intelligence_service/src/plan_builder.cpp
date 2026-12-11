#include "htwos/intelligence/plan_builder.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>

#include "htwos/common/trace_log.hpp"

using htwos::common::ChainPhase;
using htwos::common::LogLevel;
using htwos::common::clipLogText;
using htwos::common::traceLog;

namespace htwos::intelligence {

namespace {

std::string flattenGoal(const nlohmann::json& input)
{
    if (input.contains("content")) {
        if (input["content"].is_string()) {
            return input["content"].get<std::string>();
        }
        return input["content"].dump();
    }
    return {};
}

bool intentHas(const nlohmann::json& intent, const char* tag)
{
    if (!intent.contains("intent_tags")) {
        return false;
    }
    for (const auto& t : intent["intent_tags"]) {
        if (t.get<std::string>() == tag) {
            return true;
        }
    }
    return false;
}

nlohmann::json planStepsFromIntent(const nlohmann::json& intent)
{
    if (intent.contains("plan_steps") && intent["plan_steps"].is_array() &&
        !intent["plan_steps"].empty()) {
        return intent["plan_steps"];
    }
    const nlohmann::json model_out =
        intent.value("model_output", nlohmann::json::object());
    if (model_out.contains("plan_steps") && model_out["plan_steps"].is_array() &&
        !model_out["plan_steps"].empty()) {
        return model_out["plan_steps"];
    }
    return nlohmann::json::array();
}

int embodiedSkillRank(const std::string& skill_id)
{
    if (skill_id == "observe_scene") {
        return 0;
    }
    if (skill_id == "navigate_to") {
        return 1;
    }
    if (skill_id == "recognize_target") {
        return 2;
    }
    if (skill_id == "grasp_object") {
        return 3;
    }
    if (skill_id == "place_object") {
        return 4;
    }
    return 5;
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

bool goalHasManipOrPlaceCue(const std::string& goal)
{
    return goal.find("拿") != std::string::npos ||
           goal.find("取") != std::string::npos ||
           goal.find("抓") != std::string::npos ||
           goal.find("放到") != std::string::npos ||
           goal.find("放置") != std::string::npos ||
           goal.find("杯") != std::string::npos ||
           goal.find("瓶") != std::string::npos;
}

bool goalImpliesNavigateOnly(const std::string& goal,
                             const nlohmann::json& intent)
{
    if (goalHasManipOrPlaceCue(goal)) {
        return false;
    }
    if (goal.find("放到") != std::string::npos ||
        goal.find("放置") != std::string::npos ||
        goal.find("摆在") != std::string::npos ||
        goal.find("搁到") != std::string::npos) {
        return false;
    }
    if (goal.find("导航") != std::string::npos ||
        goal.find("带我去") != std::string::npos ||
        goal.find("带我到") != std::string::npos ||
        (goal.find("去") != std::string::npos &&
         goal.find("放到") == std::string::npos)) {
        return true;
    }
    const auto primary = intent.value("primary_intent", std::string{});
    if (primary == "pick" || primary == "place" || primary == "grasp") {
        return false;
    }
    if (intent.contains("parsed") && intent["parsed"].is_object()) {
        const auto parsed_primary =
            intent["parsed"].value("primary_intent", std::string{});
        if (parsed_primary == "pick" || parsed_primary == "place" ||
            parsed_primary == "grasp") {
            return false;
        }
    }
    if (primary == "navigate") {
        return true;
    }
    if (intent.contains("parsed") && intent["parsed"].is_object()) {
        const auto parsed_primary =
            intent["parsed"].value("primary_intent", std::string{});
        if (parsed_primary == "navigate") {
            return true;
        }
    }
    return intentHas(intent, "navigate");
}

bool goalImpliesPick(const std::string& goal, const nlohmann::json& intent)
{
    if (goalImpliesNavigateOnly(goal, intent)) {
        return false;
    }
    if (goal.find("拿") != std::string::npos ||
        goal.find("取") != std::string::npos ||
        goal.find("抓取") != std::string::npos ||
        goal.find("给我") != std::string::npos) {
        return true;
    }
    const auto primary = intent.value("primary_intent", std::string{});
    if (primary == "pick" || primary == "grasp") {
        return true;
    }
    if (intent.contains("parsed") && intent["parsed"].is_object()) {
        const auto parsed_primary =
            intent["parsed"].value("primary_intent", std::string{});
        if (parsed_primary == "pick" || parsed_primary == "grasp") {
            return true;
        }
    }
    return intentHas(intent, "grasp");
}

bool goalImpliesPlace(const std::string& goal, const nlohmann::json& intent)
{
    if (goal.find("放到") != std::string::npos ||
        goal.find("放置") != std::string::npos ||
        goal.find("摆在") != std::string::npos ||
        goal.find("搁到") != std::string::npos) {
        return true;
    }
    const auto primary = intent.value("primary_intent", std::string{});
    if (primary == "place") {
        return true;
    }
    if (intent.contains("parsed") && intent["parsed"].is_object()) {
        const auto parsed_primary =
            intent["parsed"].value("primary_intent", std::string{});
        if (parsed_primary == "place") {
            return true;
        }
    }
    return intentHas(intent, "place");
}

std::string inferPlaceSurfaceFromGoal(const std::string& goal,
                                      const std::string& location)
{
    if (goal.find("柜台") != std::string::npos ||
        goal.find("台面") != std::string::npos) {
        if (goal.find("厨房") != std::string::npos || location == "厨房") {
            return "厨房柜台";
        }
        return location.empty() ? std::string("柜台") : location + "柜台";
    }
    if (goal.find("厨房") != std::string::npos || location == "厨房") {
        return "厨房柜台";
    }
    if (!location.empty()) {
        return location + "放置区";
    }
    return "目标放置面";
}

bool goalImpliesReturnToUser(const std::string& goal, bool pick_chain)
{
    if (goal.find("给我") != std::string::npos ||
        goal.find("送我") != std::string::npos ||
        goal.find("交给我") != std::string::npos ||
        goal.find("我的位置") != std::string::npos ||
        goal.find("回到我这") != std::string::npos) {
        return true;
    }
    return goal.find("拿") != std::string::npos ||
           goal.find("取") != std::string::npos;
}

std::string inferTargetFromGoal(const std::string& goal,
                                const nlohmann::json& intent)
{
    if (intent.contains("target") && intent["target"].is_string()) {
        const auto t = intent["target"].get<std::string>();
        if (!t.empty()) {
            return t;
        }
    }
    if (intent.contains("parsed") && intent["parsed"].is_object()) {
        const auto t = intent["parsed"].value("target", std::string{});
        if (!t.empty()) {
            return t;
        }
    }
    if (goal.find("水杯") != std::string::npos) {
        return "水杯";
    }
    if (goal.find("杯") != std::string::npos) {
        return "杯子";
    }
    if (goal.find("瓶") != std::string::npos) {
        return "瓶子";
    }
    return "目标物体";
}

std::string inferLocationFromGoal(const std::string& goal,
                                  const nlohmann::json& intent)
{
    if (intent.contains("location") && intent["location"].is_string()) {
        const auto loc = intent["location"].get<std::string>();
        if (!loc.empty()) {
            return loc;
        }
    }
    if (intent.contains("parsed") && intent["parsed"].is_object()) {
        const auto loc = intent["parsed"].value("location", std::string{});
        if (!loc.empty()) {
            return loc;
        }
    }
    if (goal.find("厨房") != std::string::npos) {
        return "厨房";
    }
    if (goal.find("展厅") != std::string::npos) {
        return "展厅";
    }
    if (goal.find("客厅") != std::string::npos) {
        return "客厅";
    }
    const auto to_pos = goal.find("去");
    const auto dao_pos = goal.find("到");
    std::size_t start = std::string::npos;
    if (to_pos != std::string::npos) {
        start = to_pos + 3 /* UTF-8 去 is 3 bytes */;
    } else if (dao_pos != std::string::npos) {
        start = dao_pos + 3;
    }
    if (start != std::string::npos && start < goal.size()) {
        std::string tail = trimAscii(goal.substr(start));
        const auto cut = tail.find_first_of("。，,. ");
        if (cut != std::string::npos) {
            tail = tail.substr(0, cut);
        }
        if (tail.size() >= 2 && tail.size() <= 24) {
            return tail;
        }
    }
    return "目标区域";
}

int countSkillInSteps(const nlohmann::json& steps, const char* skill_id)
{
    if (!steps.is_array()) {
        return 0;
    }
    int count = 0;
    for (const auto& step : steps) {
        if (step.is_object() && step.value("skill_id", std::string{}) == skill_id) {
            ++count;
        }
    }
    return count;
}

bool hasSkillInSteps(const nlohmann::json& steps, const char* skill_id)
{
    return countSkillInSteps(steps, skill_id) > 0;
}

struct EnrichResult {
    nlohmann::json steps;
    bool rebuilt{false};
};

EnrichResult normalizeNavigateOnlyPlan(const std::string& goal,
                                       const nlohmann::json& intent,
                                       const nlohmann::json& steps_in)
{
    EnrichResult out;
    out.steps = steps_in;
    if (!steps_in.is_array() || !goalImpliesNavigateOnly(goal, intent)) {
        return out;
    }
    if (steps_in.size() == 1 &&
        hasSkillInSteps(steps_in, "navigate_to") &&
        !hasSkillInSteps(steps_in, "recognize_target") &&
        !hasSkillInSteps(steps_in, "grasp_object") &&
        !hasSkillInSteps(steps_in, "place_object")) {
        return out;
    }
    const std::string location = inferLocationFromGoal(goal, intent);
    nlohmann::json chain = nlohmann::json::array();
    chain.push_back({{"step_id", "s1"},
                     {"skill_id", "navigate_to"},
                     {"note", "导航至" + location}});
    out.steps = std::move(chain);
    out.rebuilt = true;
    return out;
}

EnrichResult enrichIncompleteFetchPlan(const std::string& goal,
                                       const nlohmann::json& intent,
                                       const nlohmann::json& steps_in)
{
    EnrichResult out;
    out.steps = steps_in;
    if (!steps_in.is_array()) {
        return out;
    }
    if (goalImpliesNavigateOnly(goal, intent)) {
        return out;
    }
    const bool pick_chain = goalImpliesPick(goal, intent);
    if (!pick_chain) {
        return out;
    }
    const bool needs_return = goalImpliesReturnToUser(goal, pick_chain);
    const bool has_recognize = hasSkillInSteps(steps_in, "recognize_target");
    const bool has_grasp = hasSkillInSteps(steps_in, "grasp_object");
    const int nav_count = countSkillInSteps(steps_in, "navigate_to");
    const bool incomplete =
        !has_recognize || !has_grasp ||
        (needs_return && nav_count < 2);
    if (!incomplete) {
        return out;
    }

    const std::string target = inferTargetFromGoal(goal, intent);
    const std::string location = inferLocationFromGoal(goal, intent);
    nlohmann::json chain = nlohmann::json::array();
    chain.push_back({{"step_id", "s_nav_site"},
                     {"skill_id", "navigate_to"},
                     {"note", "导航至" + location}});
    chain.push_back({{"step_id", "s_recognize"},
                     {"skill_id", "recognize_target"},
                     {"note", "识别" + target}});
    chain.push_back({{"step_id", "s_grasp"},
                     {"skill_id", "grasp_object"},
                     {"note", "抓取" + target}});
    if (needs_return) {
        chain.push_back({{"step_id", "s_nav_return"},
                         {"skill_id", "navigate_to"},
                         {"note", "导航至用户位置"}});
    }
    out.steps = std::move(chain);
    out.rebuilt = true;
    return out;
}

EnrichResult enrichIncompletePlacePlan(const std::string& goal,
                                       const nlohmann::json& intent,
                                       const nlohmann::json& steps_in)
{
    EnrichResult out;
    out.steps = steps_in;
    if (!steps_in.is_array()) {
        return out;
    }
    if (!goalImpliesPlace(goal, intent) ||
        goalImpliesNavigateOnly(goal, intent)) {
        return out;
    }
    const bool has_recognize = hasSkillInSteps(steps_in, "recognize_target");
    const bool has_grasp = hasSkillInSteps(steps_in, "grasp_object");
    const bool has_navigate = hasSkillInSteps(steps_in, "navigate_to");
    const bool has_place = hasSkillInSteps(steps_in, "place_object");
    const bool incomplete =
        !has_recognize || !has_grasp || !has_navigate || !has_place ||
        steps_in.size() < 4;
    if (!incomplete) {
        return out;
    }

    const std::string target = inferTargetFromGoal(goal, intent);
    const std::string location = inferLocationFromGoal(goal, intent);
    const std::string surface = inferPlaceSurfaceFromGoal(goal, location);
    nlohmann::json chain = nlohmann::json::array();
    chain.push_back({{"step_id", "s_recognize"},
                     {"skill_id", "recognize_target"},
                     {"note", "识别" + target}});
    chain.push_back({{"step_id", "s_grasp"},
                     {"skill_id", "grasp_object"},
                     {"note", "抓取" + target}});
    chain.push_back({{"step_id", "s_nav_kitchen"},
                     {"skill_id", "navigate_to"},
                     {"note", "导航至" + location}});
    chain.push_back({{"step_id", "s_place"},
                     {"skill_id", "place_object"},
                     {"note", "放置到" + surface}});
    out.steps = std::move(chain);
    out.rebuilt = true;
    return out;
}

EnrichResult enrichLlmPlanSteps(const std::string& goal,
                                const nlohmann::json& intent,
                                const nlohmann::json& steps_in)
{
    EnrichResult nav_only =
        normalizeNavigateOnlyPlan(goal, intent, steps_in);
    if (nav_only.rebuilt) {
        return nav_only;
    }
    if (goalImpliesNavigateOnly(goal, intent)) {
        return nav_only;
    }
    EnrichResult fetch =
        enrichIncompleteFetchPlan(goal, intent, steps_in);
    if (fetch.rebuilt) {
        return fetch;
    }
    return enrichIncompletePlacePlan(goal, intent, steps_in);
}

nlohmann::json reorderEmbodiedPlanSteps(const nlohmann::json& llm_steps)
{
    if (!llm_steps.is_array() || llm_steps.size() <= 1) {
        return llm_steps;
    }
    if (countSkillInSteps(llm_steps, "navigate_to") > 1) {
        return llm_steps;
    }
    if (hasSkillInSteps(llm_steps, "place_object") &&
        hasSkillInSteps(llm_steps, "grasp_object")) {
        return llm_steps;
    }
    std::vector<nlohmann::json> rows;
    for (const auto& step : llm_steps) {
        if (step.is_object()) {
            rows.push_back(step);
        }
    }
    std::stable_sort(rows.begin(), rows.end(),
                     [](const nlohmann::json& a, const nlohmann::json& b) {
                         return embodiedSkillRank(a.value("skill_id", "")) <
                                embodiedSkillRank(b.value("skill_id", ""));
                     });
    nlohmann::json ordered = nlohmann::json::array();
    for (const auto& row : rows) {
        ordered.push_back(row);
    }
    return ordered;
}

bool graphFromLlmPlanSteps(const std::string& goal, const nlohmann::json& intent,
                           const nlohmann::json& llm_steps_in, TaskGraph& graph,
                           std::string& rationale_out)
{
    const auto enriched = enrichLlmPlanSteps(
        goal, intent, expandCompositePlanSteps(llm_steps_in));
    nlohmann::json llm_steps = enriched.steps;
    if (!enriched.rebuilt) {
        llm_steps = reorderEmbodiedPlanSteps(llm_steps);
    }
    if (!llm_steps.is_array() || llm_steps.empty()) {
        return false;
    }
    std::string prev;
    std::ostringstream rationale;
    rationale << "llm_plan_steps=" << llm_steps.size();
    if (enriched.rebuilt) {
        if (goalImpliesNavigateOnly(goal, intent)) {
            rationale << ";navigate_only";
        } else if (goalImpliesPlace(goal, intent) &&
                   !goalImpliesPick(goal, intent)) {
            rationale << ";expanded_place_chain";
        } else {
            rationale << ";expanded_fetch_chain";
        }
    } else {
        rationale << ";reordered_embodied";
    }
    bool has_observe = false;
    bool has_navigate = false;
    for (const auto& step : llm_steps) {
        const auto skill = step.value("skill_id", std::string{});
        if (skill == "observe_scene") {
            has_observe = true;
        }
        if (skill == "navigate_to") {
            has_navigate = true;
        }
    }
    if (!enriched.rebuilt && !has_observe && has_navigate &&
        !goalImpliesNavigateOnly(goal, intent)) {
        graph.steps.push_back({"s_observe", "observe_scene", {}});
        prev = "s_observe";
        rationale << ";prepended_observe_before_nav";
    }
    std::size_t idx = 0;
    for (const auto& step : llm_steps) {
        std::string skill_id = step.value("skill_id", std::string{});
        if (skill_id.empty()) {
            continue;
        }
        std::string step_id = step.value("step_id", std::string{});
        if (step_id.empty()) {
            step_id = "s_llm_" + std::to_string(++idx);
        }
        std::vector<std::string> deps;
        if (step.contains("dependencies") && step["dependencies"].is_array()) {
            for (const auto& d : step["dependencies"]) {
                deps.push_back(d.get<std::string>());
            }
        } else if (!prev.empty()) {
            deps.push_back(prev);
        }
        graph.steps.push_back({step_id, skill_id, deps});
        rationale << ";" << step_id << ":" << skill_id;
        prev = step_id;
    }
    rationale_out = rationale.str();
    return !graph.steps.empty();
}

}  // namespace

TaskGraph generateTaskGraph(const PlanningInput& input,
                            std::uint64_t graph_revision)
{
    const std::string goal = input.goal_text;

    TaskGraph graph;
    graph.task_id = input.task_id;
    graph.graph_revision = graph_revision;
    std::ostringstream id;
    id << "tg-" << input.task_id << "-" << graph_revision;
    graph.graph_id = id.str();

    const auto llm_steps = planStepsFromIntent(input.intent);
    std::string llm_rationale;
    if (graphFromLlmPlanSteps(goal, input.intent, llm_steps, graph,
                              llm_rationale)) {
        graph.planner_version = "intelligence-plan@1.1.0-llm";
        graph.rationale = "goal=\"" + goal + "\"; " + llm_rationale;
        traceLog(LogLevel::Info, "P02-Planner", ChainPhase::Plan,
                 "GeneratePlan（LLM plan_steps）",
                 {{"task_id", input.task_id},
                  {"goal", clipLogText(goal, 200)},
                  {"step_count", std::to_string(graph.steps.size())},
                  {"rationale", clipLogText(graph.rationale, 160)}});
        return graph;
    }

    bool wants_nav =
        intentHas(input.intent, "navigate") || goal.find("导航") != std::string::npos ||
        goal.find("nav") != std::string::npos || goal.find("move") != std::string::npos;
    bool wants_place =
        intentHas(input.intent, "place") || goal.find("放到") != std::string::npos ||
        goal.find("放置") != std::string::npos || goal.find("place") != std::string::npos;
    bool wants_grasp =
        intentHas(input.intent, "grasp") || goal.find("抓取") != std::string::npos ||
        goal.find("grasp") != std::string::npos || goal.find("拿") != std::string::npos;
    bool wants_recognize =
        intentHas(input.intent, "detect") ||
        goal.find("识别") != std::string::npos ||
        goal.find("检测") != std::string::npos ||
        goal.find("找到") != std::string::npos ||
        goal.find("recognize") != std::string::npos ||
        goal.find("detect") != std::string::npos;

    if (wants_grasp) {
        wants_recognize = true;
    }
    if (wants_place) {
        wants_recognize = true;
        if (goal.find("厨房") != std::string::npos ||
            goal.find("房间") != std::string::npos ||
            goal.find("桌") != std::string::npos || goal.find("到") != std::string::npos) {
            wants_nav = true;
        }
    }

    if (input.memory.contains("entries") && input.memory["entries"].is_array()) {
        for (const auto& e : input.memory["entries"]) {
            const auto hint = e.value("prefer_skills", nlohmann::json::array());
            for (const auto& skill : hint) {
                const auto name = skill.get<std::string>();
                if ("navigate_to" == name) {
                    wants_nav = true;
                }
                if ("grasp_object" == name) {
                    wants_grasp = true;
                }
            }
        }
    }

    std::string prev_step;
    const auto append = [&](const std::string& step_id, const std::string& skill_id) {
        std::vector<std::string> deps;
        if (!prev_step.empty()) {
            deps.push_back(prev_step);
        }
        graph.steps.push_back({step_id, skill_id, deps});
        prev_step = step_id;
    };

    const bool only_observe =
        wants_recognize && !wants_nav && !wants_grasp && !wants_place;
    if (only_observe || wants_nav || wants_grasp || wants_place) {
        append("s_observe", "observe_scene");
    }
    if (wants_nav) {
        append("s_navigate", "navigate_to");
    }
    if (wants_recognize) {
        append("s_recognize", "recognize_target");
    }
    if (wants_grasp) {
        append("s_grasp", "grasp_object");
    }
    if (wants_place) {
        append("s_place", "place_object");
    }

    std::ostringstream rationale;
    rationale << "goal=\"" << goal << "\"; embodied_order=observe>nav>recognize>grasp>place"
              << "; recognize=" << wants_recognize << "; nav=" << wants_nav
              << "; grasp=" << wants_grasp << "; place=" << wants_place;
    if (input.intent.value("success", false)) {
        rationale << "; intent_engine=" << input.intent.value("engine", "unknown");
    }
    graph.rationale = rationale.str();
    graph.planner_version = "intelligence-plan@1.2.0-embodied";
    traceLog(LogLevel::Info, "P02-Planner", ChainPhase::Plan,
             "GeneratePlan 完成",
             {{"task_id", input.task_id},
              {"robot_id", input.robot_id},
              {"goal", clipLogText(goal, 200)},
              {"wants_recognize", wants_recognize ? "true" : "false"},
              {"wants_navigate", wants_nav ? "true" : "false"},
              {"wants_grasp", wants_grasp ? "true" : "false"},
              {"step_count", std::to_string(graph.steps.size())},
              {"rationale", clipLogText(graph.rationale, 160)}});
    return graph;
}

nlohmann::json buildLegacyPlanResponse(const nlohmann::json& body)
{
    PlanningInput input;
    input.task_id = body.value("task_id", "legacy-task");
    input.robot_id = body.value("robot_id", "robot-001");
    input.goal_text = flattenGoal(body.value("input", nlohmann::json::object()));
    if (input.goal_text.empty() && body.contains("goal")) {
        input.goal_text = body["goal"].is_string()
                              ? body["goal"].get<std::string>()
                              : body["goal"].dump();
    }
    input.context = body;
    input.intent = {{"intent_tags", nlohmann::json::array()},
                    {"success", false},
                    {"fallback", true}};
    input.memory = nlohmann::json::object();
    const auto graph = generateTaskGraph(input, 1);
    auto out = taskGraphToJson(graph);
    out["success"] = true;
    out["plan_id"] = graph.graph_id;
    out["strategy_route"] =
        input.goal_text.find("抓取") != std::string::npos ? "C_wm_policy_stub"
        : input.goal_text.find("导航") != std::string::npos
            ? "B_vla_policy"
            : "A_traditional";
    out["input_echo"] = body;
    return out;
}

}  // namespace htwos::intelligence