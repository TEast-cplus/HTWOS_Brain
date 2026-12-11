#pragma once

#include <httplib.h>

#include "htwos/model/model_manager.hpp"

namespace htwos::model {

void registerRoutes(httplib::Server& server, ModelManager& manager,
                    InferenceRuntime& runtime, ModelRegistry& registry);

}  // namespace htwos::model