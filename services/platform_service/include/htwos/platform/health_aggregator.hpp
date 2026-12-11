#ifndef HTWOS_PLATFORM_HEALTH_AGGREGATOR_HPP
#define HTWOS_PLATFORM_HEALTH_AGGREGATOR_HPP

#include <nlohmann/json.hpp>

#include "htwos/platform/process_registry.hpp"

namespace htwos::platform {

nlohmann::json probeAllProcesses(const ProcessRegistry& registry);

nlohmann::json systemMetricsSnapshot();

}  // namespace htwos::platform

#endif