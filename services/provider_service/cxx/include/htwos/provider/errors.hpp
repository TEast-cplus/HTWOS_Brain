/**
 * @file errors.hpp
 * @brief Provider / HAL 错误码与 HTTP 映射（§4.9、E-HAL）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 */
#ifndef HTWOS_PROVIDER_ERRORS_HPP_H
#define HTWOS_PROVIDER_ERRORS_HPP_H

#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>

namespace htwos::provider {

struct ProviderErrorDef {
    int http_status;
    std::string code;
    std::string domain;
    int numeric;
    bool retryable;
    std::string default_detail;
};

const ProviderErrorDef& lookupError(const std::string& code);

/**
 * @class ProviderServiceError
 * @brief 可映射为 JSON ErrorCode 的服务异常
 */
class ProviderServiceError : public std::runtime_error {
 public:
    ProviderServiceError(std::string code, std::string detail = {});

    const std::string& errorCode() const { return m_code; }
    int httpStatus() const;
    nlohmann::json toBody() const;

 private:
    std::string m_code;
    std::string m_detail;
};

}  // namespace htwos::provider

#endif  // HTWOS_PROVIDER_ERRORS_HPP_H