#ifndef HTWOS_MODEL_REGISTRY_HPP
#define HTWOS_MODEL_REGISTRY_HPP

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <nlohmann/json.hpp>

#include "htwos/model/types.hpp"

namespace htwos::model {

/** Model Registry（管理面）：元数据与期望 load_state，不执行推理 */
class ModelRegistry {
 public:
    void registerModel(const nlohmann::json& manifest);

    std::vector<nlohmann::json> list() const;

    std::optional<ModelManifest> get(const std::string& model_id) const;

    void setLoadState(const std::string& model_id, ModelLoadState state);

    ModelLoadState loadState(const std::string& model_id) const;

 private:
    mutable std::mutex m_mutex;
    std::unordered_map<std::string, ModelManifest> m_models;
    std::unordered_map<std::string, ModelLoadState> m_load_state;
};

}  // namespace htwos::model

#endif