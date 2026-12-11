#pragma once

#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

#include "htwos/intelligence/types.hpp"

namespace htwos::intelligence {

class ContextManager {
 public:
    explicit ContextManager(std::filesystem::path store_dir);

    nlohmann::json initializeContext(const std::string& task_id,
                                     const StartAgentRequest& request,
                                     const nlohmann::json& memory_slice);

    void savePlan(const std::string& task_id, const nlohmann::json& task_graph);

    void saveIntent(const std::string& task_id, const nlohmann::json& intent);

    nlohmann::json loadContext(const std::string& task_id) const;

 private:
    std::filesystem::path m_store_dir;
};

}  // namespace htwos::intelligence