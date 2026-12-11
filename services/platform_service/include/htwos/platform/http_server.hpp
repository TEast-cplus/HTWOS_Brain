#ifndef HTWOS_PLATFORM_HTTP_SERVER_HPP
#define HTWOS_PLATFORM_HTTP_SERVER_HPP

#include <httplib.h>

#include "htwos/platform/process_registry.hpp"

namespace htwos::platform {

void registerRoutes(httplib::Server& server, ProcessRegistry& registry);

}  // namespace htwos::platform

#endif