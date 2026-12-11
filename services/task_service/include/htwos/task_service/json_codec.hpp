/**
 * @file json_codec.hpp
 * @brief 契约 JSON 与 Python Legacy 信封编解码
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#ifndef HTWOS_TASK_SERVICE_JSON_CODEC_HPP_H
#define HTWOS_TASK_SERVICE_JSON_CODEC_HPP_H

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "htwos/task_service/types.hpp"

namespace htwos::task_service {

struct ParsedRequest {
    CreateTaskRequest body;
    bool legacy_mode{false};
};

ParsedRequest parseCreateRequest(const nlohmann::json& body);
nlohmann::json stampToJson(const Stamp& stamp);
nlohmann::json taskToContractJson(const TaskRecord& task, bool include_detail = true);
nlohmann::json taskToLegacyJson(const TaskRecord& task);
/** @brief 从落盘契约 JSON 恢复 TaskRecord（用于重启后加载） */
std::optional<TaskRecord> taskFromContractJson(const nlohmann::json& body);
nlohmann::json errorJson(const std::string& code, const std::string& message,
                         const std::optional<std::string>& trace_id,
                         const std::optional<std::string>& request_id);

std::vector<TaskStep> parseSteps(const nlohmann::json& step_array);

}  // namespace htwos::task_service

#endif  // HTWOS_TASK_SERVICE_JSON_CODEC_HPP_H