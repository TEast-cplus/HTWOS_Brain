#ifndef HTWOS_CONTRACT_V1_DEVICE_HPP
#define HTWOS_CONTRACT_V1_DEVICE_HPP

#include "htwos/contract/v1/common.hpp"
#include "htwos/device/v1/device.pb.h"

namespace htwos::contract::v1 {

inline constexpr char kDeviceContract[] = "device@1.0.0";

namespace device = ::htwos::device::v1;

using DeviceService = device::DeviceService;
using DeviceInfo = device::DeviceInfo;
using ApplyActuatorOutputRequest = device::ApplyActuatorOutputRequest;

}  // namespace htwos::contract::v1

#endif  // HTWOS_CONTRACT_V1_DEVICE_HPP