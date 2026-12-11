#ifndef HTWOS_CONTRACT_V1_EVENTS_HPP
#define HTWOS_CONTRACT_V1_EVENTS_HPP

#include "htwos/contract/v1/common.hpp"
#include "htwos/events/v1/events.pb.h"

namespace htwos::contract::v1 {

inline constexpr char kEventsContract[] = "events@1.0.0";

namespace events = ::htwos::events::v1;

using EventBusService = events::EventBusService;
using EventEnvelope = events::EventEnvelope;

}  // namespace htwos::contract::v1

#endif  // HTWOS_CONTRACT_V1_EVENTS_HPP