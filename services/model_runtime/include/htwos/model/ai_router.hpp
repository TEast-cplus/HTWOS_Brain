#pragma once

#include <string>

#include "htwos/model/types.hpp"

namespace htwos::model {

/** AI Router：按契约 backend / SOC 选择 Native Provider，不暴露 SDK */
class AIRouter {
 public:
    NativeBackendKind route(const ModelManifest& manifest) const;

    std::string routeLabel(const ModelManifest& manifest) const;

 private:
    std::string defaultSoc() const;
};

}  // namespace htwos::model