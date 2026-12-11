#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "htwos/model/platform_config.hpp"

namespace htwos::model {

bool httpInferEnabled();

/**
 * OpenAI 兼容 HTTP 推理；仅使用 model_name / 采样参数，不传 model.path。
 */
std::optional<nlohmann::json> tryHttpLlmInfer(const PlatformConfig& platform,
                                              const std::string& prompt);

std::optional<nlohmann::json> tryHttpLlmChat(
    const PlatformConfig& platform, const nlohmann::json& messages,
    int max_tokens_override = -1, double temperature_override = -1.0);

}  // namespace htwos::model