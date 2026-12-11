#ifndef HTWOS_CONTRACT_V1_COMMON_HPP
#define HTWOS_CONTRACT_V1_COMMON_HPP

#include "htwos/common/v1/common.pb.h"

namespace htwos::contract::v1 {

inline constexpr char kPackage[] = "htwos.common.v1";

namespace common = ::htwos::common::v1;

using RequestContext = common::RequestContext;
using ErrorDetail = common::ErrorDetail;
using CommandResponse = common::CommandResponse;
using DataReference = common::DataReference;
using ExecutionConstraints = common::ExecutionConstraints;
using QosProfile = common::QosProfile;
using HealthStatus = common::HealthStatus;

}  // namespace htwos::contract::v1

#endif  // HTWOS_CONTRACT_V1_COMMON_HPP