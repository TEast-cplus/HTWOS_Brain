#include "htwos/model/action_output_guard.hpp"

namespace htwos::model {

namespace {

bool hasActuationHints(const nlohmann::json& output)
{
    static const char* keys[] = {"action_chunk",
                                 "joint_commands",
                                 "joint_vel",
                                 "torque_cmd",
                                 "wheel_vel",
                                 "trajectory_execute",
                                 "direct_actuator"};
    for (const char* key : keys) {
        if (output.contains(key)) {
            return true;
        }
    }
    return false;
}

}  // namespace

GuardedOutput guardModelOutput(const nlohmann::json& raw_output,
                               InferenceCaller caller)
{
    GuardedOutput result;
    result.contained_actuation_hints = hasActuationHints(raw_output);
    result.direct_actuation_allowed = false;
    if (!result.contained_actuation_hints) {
        result.output = raw_output;
        return result;
    }
    result.output = {{"candidates", raw_output},
                     {"direct_actuation", false},
                     {"validation_required", true},
                     {"validation_chain",
                      nlohmann::json::array({"task", "skill", "safety_guard"})},
                     {"caller", toString(caller)},
                     {"system0_note",
                      "System 0 安全不得依赖本模型输出；动作须经验证链路下发"}};
    return result;
}

}  // namespace htwos::model