#ifndef HTWOS_CONTRACT_V1_EMBODIED_HPP
#define HTWOS_CONTRACT_V1_EMBODIED_HPP

#include "htwos/contract/v1/common.hpp"
#include "htwos/embodied/v1/embodied.pb.h"

namespace htwos::contract::v1 {

inline constexpr char kEmbodiedContract[] = "embodied@1.0.0";

namespace embodied = ::htwos::embodied::v1;

using EmbodiedExecutionService = embodied::EmbodiedExecutionService;
using WorldStateSnapshot = embodied::WorldStateSnapshot;
using BehaviorGoal = embodied::BehaviorGoal;

}  // namespace htwos::contract::v1

#endif  // HTWOS_CONTRACT_V1_EMBODIED_HPP