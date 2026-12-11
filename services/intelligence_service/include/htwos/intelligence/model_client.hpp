#pragma once

#include <string>

#include <nlohmann/json.hpp>

namespace htwos::intelligence {

struct ModelClientConfig {
    std::string base_url{"http://127.0.0.1:8092"};
    std::string intent_model_id{"intent.understand.v1"};
    int timeout_sec{8};
};

class ModelClient {
 public:
    explicit ModelClient(ModelClientConfig config);

    nlohmann::json intentUnderstanding(const std::string& goal_text,
                                       const nlohmann::json& context) const;

 private:
    ModelClientConfig m_config;
};

}  // namespace htwos::intelligence