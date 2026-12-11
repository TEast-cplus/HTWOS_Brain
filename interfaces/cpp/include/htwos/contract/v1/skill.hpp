#ifndef HTWOS_CONTRACT_V1_SKILL_HPP
#define HTWOS_CONTRACT_V1_SKILL_HPP

#include "htwos/contract/v1/common.hpp"
#include "htwos/skill/v1/skill.pb.h"

namespace htwos::contract::v1 {

inline constexpr char kSkillContract[] = "skill@1.0.0";

namespace skill = ::htwos::skill::v1;

using SkillService = skill::SkillService;
using SkillManifest = skill::SkillManifest;
using SkillExecution = skill::SkillExecution;
using ExecuteSkillRequest = skill::ExecuteSkillRequest;

}  // namespace htwos::contract::v1

#endif  // HTWOS_CONTRACT_V1_SKILL_HPP