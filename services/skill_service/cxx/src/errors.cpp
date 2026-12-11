/**
 * @file errors.cpp
 * @brief E-SKILL 错误码查表
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.2
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#include "htwos/skill/errors.hpp"

#include <unordered_map>

namespace htwos::skill {

namespace {

const std::unordered_map<std::string, SkillErrorDef> kErrorTable = {
    {"E-SKILL-0501",
     {400, "E-SKILL-0501", "SKILL", 501, false, "输入不符合 schema"}},
    {"E-SKILL-0502",
     {409, "E-SKILL-0502", "SKILL", 502, true, "前置条件不满足"}},
    {"E-SKILL-0503",
     {503, "E-SKILL-0503", "SKILL", 503, true, "所需能力不可用"}},
    {"E-SKILL-0504",
     {503, "E-SKILL-0504", "SKILL", 504, true, "所需模型未就绪"}},
    {"E-SKILL-0505",
     {400, "E-SKILL-0505", "SKILL", 505, false, "本体不兼容该技能"}},
    {"E-SKILL-0506",
     {504, "E-SKILL-0506", "SKILL", 506, true, "Prepare 超时"}},
    {"E-SKILL-0507",
     {504, "E-SKILL-0507", "SKILL", 507, true, "执行超时"}},
    {"E-SKILL-0508",
     {409, "E-SKILL-0508", "SKILL", 508, true, "后置条件验证失败"}},
    {"E-SKILL-0509",
     {500, "E-SKILL-0509", "SKILL", 509, false, "恢复预算耗尽"}},
    {"E-SKILL-0510",
     {403, "E-SKILL-0510", "SKILL", 510, false, "被安全拒绝且不可恢复"}},
    {"E-SKILL-0511",
     {500, "E-SKILL-0511", "SKILL", 511, false, "取消清理失败"}},
    {"E-SKILL-0404",
     {404, "E-SKILL-0404", "SKILL", 404, false, "技能或实例不存在"}},
    {"E-SKILL-0403",
     {403, "E-SKILL-0403", "SKILL", 403, false, "权限不足"}},
    {"E-SKILL-0420",
     {409, "E-SKILL-0420", "SKILL", 420, false, "非法状态迁移"}},
    {"E-SKILL-0423",
     {409, "E-SKILL-0423", "SKILL", 423, false,
      "实例已在运行，拒绝重复 Start"}},
    {"E-SKILL-0520",
     {503, "E-SKILL-0520", "SKILL", 520, true, "Capability 客户端未启用"}},
    {"E-SKILL-0521",
     {503, "E-SKILL-0521", "SKILL", 521, true, "Capability 服务不可达"}},
    {"E-SKILL-0522",
     {502, "E-SKILL-0522", "SKILL", 522, true, "Capability 调用失败"}},
};

}  // namespace

const SkillErrorDef& lookupError(const std::string& code)
{
    const auto iter = kErrorTable.find(code);
    if (iter == kErrorTable.end()) {
        throw std::invalid_argument("unknown error code");
    }
    return iter->second;
}

SkillServiceError::SkillServiceError(std::string code, std::string detail,
                                     nlohmann::json payload)
    : std::runtime_error(detail.empty() ? lookupError(code).default_detail
                                        : detail),
      m_code(std::move(code)),
      m_detail(what()),
      m_payload(std::move(payload))
{
}

int SkillServiceError::httpStatus() const
{
    return lookupError(m_code).http_status;
}

nlohmann::json SkillServiceError::toBody() const
{
    const auto& def = lookupError(m_code);
    nlohmann::json body = {{"error",
                            {{"domain", def.domain},
                             {"code", def.code},
                             {"numeric", def.numeric},
                             {"retryable", def.retryable},
                             {"detail", m_detail}}}};
    if (!m_payload.is_null()) {
        for (auto it = m_payload.begin(); it != m_payload.end(); ++it) {
            body["error"][it.key()] = it.value();
        }
    }
    return body;
}

}  // namespace htwos::skill