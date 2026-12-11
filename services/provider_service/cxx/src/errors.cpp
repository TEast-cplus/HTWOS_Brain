/**
 * @file errors.cpp
 * @brief 错误码查表与序列化
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 */
#include "htwos/provider/errors.hpp"

#include <unordered_map>

namespace htwos::provider {

namespace {

const std::unordered_map<std::string, ProviderErrorDef> kErrorTable = {
    {"E-PROV-0403", {403, "E-PROV-0403", "PROV", 403, false, "权限不足"}},
    {"E-PROV-0404", {404, "E-PROV-0404", "PROV", 404, false, "资源不存在"}},
    {"E-PROV-0420", {409, "E-PROV-0420", "PROV", 420, false, "非法生命周期迁移"}},
    {"E-PROV-0500", {400, "E-PROV-0500", "PROV", 500, false, "请求参数无效"}},
    {"E-PROV-1801", {409, "E-PROV-1801", "PROV", 1801, true, "租约失效或被回收"}},
    {"E-PROV-1802", {503, "E-PROV-1802", "PROV", 1802, true, "健康状态 degraded/unavailable"}},
    {"E-PROV-1803", {500, "E-PROV-1803", "PROV", 1803, true, "实现内部异常"}},
    {"E-PROV-1804", {501, "E-PROV-1804", "PROV", 1804, false, "该调用模式未实现"}},
    {"E-PROV-1805", {409, "E-PROV-1805", "PROV", 1805, true, "互斥资源被占用"}},
    {"E-PROV-1806", {400, "E-PROV-1806", "PROV", 1806, false, "契约校验失败（注册阶段）"}},
    {"E-PROV-1807", {412, "E-PROV-1807", "PROV", 1807, false, "标定数据缺失或过期"}},
    {"E-PROV-1808", {400, "E-PROV-1808", "PROV", 1808, false, "执行环境不匹配"}},
    {"E-HAL-3501", {404, "E-HAL-3501", "HAL", 3501, false, "设备不存在"}},
    {"E-HAL-3502", {503, "E-HAL-3502", "HAL", 3502, true, "驱动错误"}},
    {"E-HAL-3503", {400, "E-HAL-3503", "HAL", 3503, false, "通道无效"}},
};

}  // namespace

const ProviderErrorDef& lookupError(const std::string& code)
{
    const auto iter = kErrorTable.find(code);
    if (iter != kErrorTable.end()) {
        return iter->second;
    }
    static const ProviderErrorDef kUnknown = {
        500, "E-PROV-1803", "PROV", 1803, false, "未知错误"};
    return kUnknown;
}

ProviderServiceError::ProviderServiceError(std::string code, std::string detail)
    : std::runtime_error(detail.empty() ? lookupError(code).default_detail : detail),
      m_code(std::move(code)),
      m_detail(detail.empty() ? lookupError(m_code).default_detail : std::move(detail))
{
}

int ProviderServiceError::httpStatus() const
{
    return lookupError(m_code).http_status;
}

nlohmann::json ProviderServiceError::toBody() const
{
    const auto& def = lookupError(m_code);
    return {{"error",
               {{"domain", def.domain},
                {"code", def.code},
                {"numeric", def.numeric},
                {"retryable", def.retryable},
                {"detail", m_detail.empty() ? def.default_detail : m_detail}}}};
}

}  // namespace htwos::provider