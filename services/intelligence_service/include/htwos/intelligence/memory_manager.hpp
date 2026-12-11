#pragma once

#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

namespace htwos::intelligence {

class MemoryManager {
 public:
    explicit MemoryManager(std::filesystem::path memory_dir);

    nlohmann::json retrieveRelevant(const std::string& robot_id,
                                    const std::string& goal_text) const;

 private:
    std::filesystem::path m_memory_dir;
};

}  // namespace htwos::intelligence