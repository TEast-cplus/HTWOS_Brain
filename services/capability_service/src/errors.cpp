/**
 * @file errors.cpp
 * @brief Capability 错误码查表与 JSON 序列化
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 */
#include "htwos/capability/errors.hpp"

#include <unordered_map>

namespace htwos::capability {

namespace {

const std::unordered_map<std::string, CapabilityErrorDef> kErrorTable = {
    {"E-CAP-1001",
     {400, "E-CAP-1001", "CAP", 1001, false, "契约版本不兼容",
      "CONTRACT_VERSION_MISMATCH"}},
    {"E-CAP-1002",
     {400, "E-CAP-1002", "CAP", 1002, false, "输入 Schema 不匹配",
      "INVALID_INPUT"}},
    {"E-CAP-1003",
     {503, "E-CAP-1003", "CAP", 1003, true, "无可用实现",
      "CAPABILITY_UNAVAILABLE"}},
    {"E-CAP-1004",
     {403, "E-CAP-1004", "CAP", 1004, false, "权限不足",
      "PERMISSION_DENIED"}},
    {"E-CAP-1005",
     {400, "E-CAP-1005", "CAP", 1005, false, "坐标系不满足要求",
      "FRAME_REQUIREMENT_VIOLATION"}},
    {"E-CAP-1006",
     {504, "E-CAP-1006", "CAP", 1006, true, "QoS deadline 违约",
      "DEADLINE_EXCEEDED"}},
    {"E-CAP-1007",
     {409, "E-CAP-1007", "CAP", 1007, true, "并发互斥冲突",
      "CONCURRENCY_CONFLICT"}},
    {"E-CAP-1008",
     {400, "E-CAP-1008", "CAP", 1008, false, "执行环境不匹配",
      "EXECUTION_ENV_MISMATCH"}},
    {"E-CAP-1009",
     {503, "E-CAP-1009", "CAP", 1009, true, "流中断", "STREAM_INTERRUPTED"}},
    {"E-CAP-0404",
     {404, "E-CAP-0404", "CAP", 404, false, "能力或调用不存在",
      "CAPABILITY_NOT_FOUND"}},
};

} // namespace

const CapabilityErrorDef& lookupCapabilityError(const std::string& code)
{
    const auto iterator = kErrorTable.find(code);
    if (kErrorTable.end() != iterator) {
        return iterator->second;
    }
    static const CapabilityErrorDef kUnknown = {
        500,   "E-CAP-1003",           "CAP",           1003,
        false, "未知 Capability 错误", "INTERNAL_ERROR"};
    return kUnknown;
}

std::string storeErrorToCode(StoreError error)
{
    switch (error) {
    case StoreError::kCapabilityNotFound:
    case StoreError::kInvocationNotFound:
        return "E-CAP-0404";
    case StoreError::kInvalidInput:
        return "E-CAP-1002";
    case StoreError::kPermissionDenied:
        return "E-CAP-1004";
    case StoreError::kCapabilityUnavailable:
        return "E-CAP-1003";
    case StoreError::kCapabilityUnhealthy:
        return "E-CAP-1003";
    case StoreError::kNotRoutable:
        return "E-CAP-1001";
    case StoreError::kFrameRequirement:
        return "E-CAP-1005";
    }
    return "E-CAP-1003";
}

nlohmann::json errorBodyFromInfo(const StoreErrorInfo& info,
                                 const nlohmann::json& details)
{
    if (!info.cap_error_code.empty()) {
        return errorBodyFromCode(info.cap_error_code, info.message, details);
    }
    return errorBodyFromStore(info.code, info.message, details);
}

const CapabilityErrorDef& lookupStoreError(StoreError error)
{
    return lookupCapabilityError(storeErrorToCode(error));
}

nlohmann::json errorBodyFromCode(const std::string& code,
                                 const std::string& detail,
                                 const nlohmann::json& details)
{
    const CapabilityErrorDef& def = lookupCapabilityError(code);
    const std::string detail_text =
        detail.empty() ? def.default_detail : detail;
    nlohmann::json body = {
        {"error",
         {{"domain", def.domain},
          {"code", def.code},
          {"numeric", def.numeric},
          {"retryable", def.retryable},
          {"detail", detail_text}}},
        {"error_code", def.legacy_error_code},
        {"message", detail_text},
        {"details", details.is_null() ? nullptr : details},
    };
    return body;
}

nlohmann::json errorBodyFromStore(StoreError error, const std::string& detail,
                                  const nlohmann::json& details)
{
    return errorBodyFromCode(storeErrorToCode(error), detail, details);
}

} // namespace htwos::capability