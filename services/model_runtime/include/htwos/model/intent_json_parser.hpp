#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

namespace htwos::model {

/** 从 LLM 文本（可能带 markdown 围栏）提取 JSON 对象 */
std::optional<nlohmann::json> extractJsonObject(const std::string& text);

/** 将解析后的契约 JSON 转为 P02 使用的 intent 结构（含 plan_steps） */
nlohmann::json intentOutputFromParsedLlm(const nlohmann::json& parsed,
                                         const std::string& model_id,
                                         const std::string& user_prompt);

}  // namespace htwos::model