#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

#include "htwos/model/types.hpp"

namespace htwos::model {

/** 统一 Model Contract 校验（MODEL-012 子集） */
struct ContractValidation {
    bool ok{true};
    std::string code;
    std::string message;
};

ContractValidation validateManifestForRegister(const nlohmann::json& body);

ContractValidation validateManifestStruct(const ModelManifest& manifest);

/** 加载前：须有 model_hash，禁止上层传入厂商私有字段 */
ContractValidation validateLoadable(const ModelManifest& manifest);

}  // namespace htwos::model