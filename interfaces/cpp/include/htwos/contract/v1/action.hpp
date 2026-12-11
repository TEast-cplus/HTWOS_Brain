#ifndef HTWOS_CONTRACT_V1_ACTION_HPP
#define HTWOS_CONTRACT_V1_ACTION_HPP

#include "htwos/contract/v1/common.hpp"
#include "htwos/action/v1/action.pb.h"

namespace htwos::contract::v1 {

inline constexpr char kActionContract[] = "action@1.0.0";

namespace action = ::htwos::action::v1;

using ActionService = action::ActionService;
using ActionRequest = action::ActionRequest;
using ActionSession = action::ActionSession;
using SafetyState = action::SafetyState;
using SubmitActionRequest = action::SubmitActionRequest;

}  // namespace htwos::contract::v1

#endif  // HTWOS_CONTRACT_V1_ACTION_HPP