#pragma once

#include <memory>
#include <string>

#include <nlohmann/json.hpp>

#include "htwos/model/types.hpp"

namespace htwos::model {

/** 芯片 Native Runtime 抽象；实现类内部才可链接 RKLLM / OE-LLM，业务层只见契约 JSON */
class INativeModelProvider {
 public:
    virtual ~INativeModelProvider() = default;

    virtual std::string providerName() const = 0;

    virtual bool load(const ModelManifest& manifest, std::string& error) = 0;

    virtual void unload(const std::string& model_id) = 0;

    virtual nlohmann::json infer(const ModelManifest& manifest,
                                 const nlohmann::json& input,
                                 std::string& error) = 0;
};

std::unique_ptr<INativeModelProvider> createNativeProvider(NativeBackendKind kind);

}  // namespace htwos::model