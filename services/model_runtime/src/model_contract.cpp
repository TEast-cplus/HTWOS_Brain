#include "htwos/model/model_contract.hpp"

namespace htwos::model {

ContractValidation validateManifestForRegister(const nlohmann::json& body)
{
    if (!body.contains("model_id") || !body["model_id"].is_string() ||
        body["model_id"].get<std::string>().empty()) {
        return {false, "E-MDL-0001", "model_id required"};
    }
    for (const char* vendor_key :
         {"rkllm_handle", "oe_llm_session", "rknn_context", "vendor_sdk"}) {
        if (body.contains(vendor_key)) {
            return {false, "E-MDL-0010",
                    std::string("manifest must not contain vendor field ") +
                        vendor_key};
        }
    }
    return {true, {}, {}};
}

ContractValidation validateManifestStruct(const ModelManifest& manifest)
{
    if (manifest.model_id.empty()) {
        return {false, "E-MDL-0001", "model_id required"};
    }
  if (manifest.model_contract_version.empty()) {
        return {false, "E-MDL-0002", "model_contract_version required"};
    }
    return {true, {}, {}};
}

ContractValidation validateLoadable(const ModelManifest& manifest)
{
    const auto base = validateManifestStruct(manifest);
    if (!base.ok) {
        return base;
    }
    if (manifest.model_hash.empty()) {
        return {false, "E-MDL-0100", "model_hash required before load"};
    }
    return {true, {}, {}};
}

}  // namespace htwos::model