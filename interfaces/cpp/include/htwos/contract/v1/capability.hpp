#ifndef HTWOS_CONTRACT_V1_CAPABILITY_HPP
#define HTWOS_CONTRACT_V1_CAPABILITY_HPP

#include "htwos/contract/v1/common.hpp"
#include "htwos/capability/v1/capability.pb.h"

namespace htwos::contract::v1 {

inline constexpr char kCapabilityContract[] = "capability@1.0.0";

namespace capability = ::htwos::capability::v1;

using CapabilityService = capability::CapabilityService;
using CapabilityContract = capability::CapabilityContract;
using InvokeCapabilityRequest = capability::InvokeCapabilityRequest;
using CapabilityInvocation = capability::CapabilityInvocation;

}  // namespace htwos::contract::v1

#endif  // HTWOS_CONTRACT_V1_CAPABILITY_HPP