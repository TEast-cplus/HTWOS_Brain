/**
 * @file errors.hpp
 * @brief Skill 域错误码与 HTTP 映射（契约 §2.8、§0.6）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 *
 * | Date       | Author  | Description              |
 * |------------|---------|--------------------------|
 * | 2026-12-07 | wangml  | 初始实现                 |
 * | 2026-12-07 | wangml  | 对齐 hantewin 命名/注释 |
 */
#ifndef HTWOS_SKILL_ERRORS_HPP_H
#define HTWOS_SKILL_ERRORS_HPP_H

#include <stdexcept>
#include <string>

#include <nlohmann/json.hpp>

namespace htwos::skill {

/** @brief 错误码元数据，对应 contract::ErrorCode */
struct SkillErrorDef {
    int http_status = 0;
    std::string code;
    std::string domain;
    int numeric = 0;
    bool retryable = false;
    std::string default_detail;
};

const SkillErrorDef& lookupError(const std::string& code);

/**
 * @class SkillServiceError
 * @brief 可序列化为 JSON 的管理面异常
 */
class SkillServiceError : public std::runtime_error {
 public:
    SkillServiceError(std::string code, std::string detail = {},
                       nlohmann::json payload = nullptr);

    const std::string& errorCode() const { return m_code; }
    int httpStatus() const;
    nlohmann::json toBody() const;

 private:
    std::string m_code;
    std::string m_detail;
    nlohmann::json m_payload;
};

}  // namespace htwos::skill

#endif  // HTWOS_SKILL_ERRORS_HPP_H