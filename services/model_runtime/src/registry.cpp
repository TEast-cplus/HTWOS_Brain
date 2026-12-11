#include "htwos/model/registry.hpp"

#include <stdexcept>

#include "htwos/model/model_contract.hpp"

namespace htwos::model {

namespace {

const char* loadStateText(ModelLoadState state)
{
    switch (state) {
    case ModelLoadState::kLoaded:
        return "loaded";
    case ModelLoadState::kLoading:
        return "loading";
    case ModelLoadState::kFailed:
        return "failed";
    default:
        return "unloaded";
    }
}

}  // namespace

void ModelRegistry::registerModel(const nlohmann::json& manifest_json)
{
    const auto validation = validateManifestForRegister(manifest_json);
    if (!validation.ok) {
        throw std::invalid_argument(validation.message);
    }
    const ModelManifest manifest = ModelManifest::fromJson(manifest_json);
    const auto struct_ok = validateManifestStruct(manifest);
    if (!struct_ok.ok) {
        throw std::invalid_argument(struct_ok.message);
    }
    std::lock_guard<std::mutex> lock(m_mutex);
    m_models[manifest.model_id] = manifest;
    m_load_state[manifest.model_id] = ModelLoadState::kUnloaded;
}

std::vector<nlohmann::json> ModelRegistry::list() const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    std::vector<nlohmann::json> rows;
    for (const auto& pair : m_models) {
        nlohmann::json row = pair.second.toJson();
        row["load_state"] = loadStateText(m_load_state.at(pair.first));
        rows.push_back(row);
    }
    return rows;
}

std::optional<ModelManifest> ModelRegistry::get(
    const std::string& model_id) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    const auto iter = m_models.find(model_id);
    if (m_models.end() == iter) {
        return std::nullopt;
    }
    return iter->second;
}

void ModelRegistry::setLoadState(const std::string& model_id,
                                 ModelLoadState state)
{
    std::lock_guard<std::mutex> lock(m_mutex);
    m_load_state[model_id] = state;
}

ModelLoadState ModelRegistry::loadState(const std::string& model_id) const
{
    std::lock_guard<std::mutex> lock(m_mutex);
    const auto iter = m_load_state.find(model_id);
    if (m_load_state.end() == iter) {
        return ModelLoadState::kUnloaded;
    }
    return iter->second;
}

}  // namespace htwos::model