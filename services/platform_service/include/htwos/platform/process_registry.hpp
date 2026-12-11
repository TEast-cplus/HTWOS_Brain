/**
 * @file process_registry.hpp
 * @brief Process Manifest 加载（§15.1）
 */
#ifndef HTWOS_PLATFORM_PROCESS_REGISTRY_HPP
#define HTWOS_PLATFORM_PROCESS_REGISTRY_HPP

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace htwos::platform {

class ProcessRegistry {
public:
    explicit ProcessRegistry(std::filesystem::path manifests_dir);

    std::vector<nlohmann::json> listManifests() const;

    std::optional<nlohmann::json> findById(const std::string& process_id) const;

private:
    std::vector<nlohmann::json> m_manifests;
};

}  // namespace htwos::platform

#endif