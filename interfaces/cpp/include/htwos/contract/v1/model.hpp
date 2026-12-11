#ifndef HTWOS_CONTRACT_V1_MODEL_HPP
#define HTWOS_CONTRACT_V1_MODEL_HPP

#include "htwos/contract/v1/common.hpp"
#include "htwos/model/v1/model.pb.h"

namespace htwos::contract::v1 {

inline constexpr char kModelContract[] = "model@1.0.0";

namespace model = ::htwos::model::v1;

using ModelService = model::ModelService;
using ModelManifest = model::ModelManifest;
using InferenceRequest = model::InferenceRequest;
using InferenceResult = model::InferenceResult;

}  // namespace htwos::contract::v1

#endif  // HTWOS_CONTRACT_V1_MODEL_HPP