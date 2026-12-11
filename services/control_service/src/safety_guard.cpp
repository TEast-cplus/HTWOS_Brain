#include "htwos/control/safety_guard.hpp"

namespace htwos::control {

SafetyState safetyStateFromString(const std::string& text)
{
    if ("emergency_stop" == text) {
        return SafetyState::EmergencyStop;
    }
    if ("limited" == text) {
        return SafetyState::Limited;
    }
    return SafetyState::Normal;
}

}  // namespace htwos::control