#include "htwos/model/ai_router.hpp"

#include <cstdlib>

#include "htwos/model/platform_config.hpp"

namespace htwos::model {

std::string AIRouter::defaultSoc() const
{
    if (const PlatformConfig* platform =
            PlatformConfigStore::instance().active()) {
        if (!platform->platform_name.empty()) {
            return platform->platform_name;
        }
    }
    if (const char* soc = std::getenv("HTWOS_SOC")) {
        return std::string(soc);
    }
    return "rk3588";
}

NativeBackendKind AIRouter::route(const ModelManifest& manifest) const
{
    if (manifest.backend != NativeBackendKind::kStub) {
        return manifest.backend;
    }
    const std::string soc =
        manifest.target_soc.empty() ? defaultSoc() : manifest.target_soc;
    if (soc == "rdk_s100") {
        return NativeBackendKind::kOeLlmNative;
    }
    if (manifest.model_format == "rknn" || manifest.quantization == "w8a8") {
        return NativeBackendKind::kRkllmNative;
    }
    return NativeBackendKind::kStub;
}

std::string AIRouter::routeLabel(const ModelManifest& manifest) const
{
    return toString(route(manifest));
}

}  // namespace htwos::model