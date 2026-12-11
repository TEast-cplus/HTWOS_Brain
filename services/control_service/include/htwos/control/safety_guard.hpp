/**
 * @file safety_guard.hpp
 * @brief Safety Guard（§11 SAFE-002/003/008 MVP）
 */
#ifndef HTWOS_CONTROL_SAFETY_GUARD_HPP
#define HTWOS_CONTROL_SAFETY_GUARD_HPP

#include <nlohmann/json.hpp>

namespace htwos::control {

enum class SafetyState {
    Normal,
    Limited,
    EmergencyStop,
};

SafetyState safetyStateFromString(const std::string& text);

}  // namespace htwos::control

#endif