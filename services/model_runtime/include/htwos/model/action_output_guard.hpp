#pragma once

#include <nlohmann/json.hpp>

#include "htwos/model/types.hpp"

namespace htwos::model {

/**
 * 模型输出不得直驱执行器；动作类字段须标记为候选，由 Task / Skill / Safety Guard 校验。
 * System 0 不得依赖 LLM 输出。
 */
struct GuardedOutput {
    nlohmann::json output;
    bool contained_actuation_hints{false};
    bool direct_actuation_allowed{false};
};

GuardedOutput guardModelOutput(const nlohmann::json& raw_output,
                               InferenceCaller caller);

}  // namespace htwos::model