#ifndef HTWOS_CONTROL_HTTP_SERVER_HPP
#define HTWOS_CONTROL_HTTP_SERVER_HPP

#include <httplib.h>

namespace htwos::control {

void registerRoutes(httplib::Server& server);

}  // namespace htwos::control

#endif