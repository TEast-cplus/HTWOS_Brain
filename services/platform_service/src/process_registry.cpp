#include "htwos/platform/process_registry.hpp"

#include <fstream>

namespace htwos::platform {

ProcessRegistry::ProcessRegistry(std::filesystem::path manifests_dir)
{
    if (!std::filesystem::is_directory(manifests_dir)) {
        return;
    }
    for (const auto& entry :
         std::filesystem::directory_iterator(manifests_dir)) {
        if (!entry.is_regular_file()) {
            continue;
        }
        if (entry.path().extension() != ".json") {
            continue;
        }
        std::ifstream input(entry.path());
        if (!input) {
            continue;
        }
        nlohmann::json manifest = nlohmann::json::parse(input, nullptr, false);
        if (manifest.is_discarded() || !manifest.contains("process_id")) {
            continue;
        }
        m_manifests.push_back(std::move(manifest));
    }
}

std::vector<nlohmann::json> ProcessRegistry::listManifests() const
{
    return m_manifests;
}

std::optional<nlohmann::json> ProcessRegistry::findById(
    const std::string& process_id) const
{
    for (const auto& item : m_manifests) {
        if (item.value("process_id", "") == process_id) {
            return item;
        }
    }
    return std::nullopt;
}

}  // namespace htwos::platform