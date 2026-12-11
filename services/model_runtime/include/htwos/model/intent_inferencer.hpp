#ifndef HTWOS_MODEL_INTENT_INFERENCER_HPP
#define HTWOS_MODEL_INTENT_INFERENCER_HPP

#include <string>

#include <nlohmann/json.hpp>

namespace htwos::model {

class IntentInferencer {
 public:
    static nlohmann::json infer(const std::string& model_id,
                                const nlohmann::json& input);

    static nlohmann::json inferRule(const std::string& model_id,
                                    const std::string& prompt);

 private:
    static const nlohmann::json& weights();
};

}  // namespace htwos::model

#endif