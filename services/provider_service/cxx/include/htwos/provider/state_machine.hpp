/**
 * @file state_machine.hpp
 * @brief Provider 生命周期状态机规则（§4.4）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 *
 * @copyright Copyright (c) 2026 Hantewin Technologies
 */
#ifndef HTWOS_PROVIDER_STATE_MACHINE_HPP_H
#define HTWOS_PROVIDER_STATE_MACHINE_HPP_H

#include "htwos/provider/types.hpp"

namespace htwos::provider {

bool canTransition(Phase from_phase, Phase to_phase);
bool acceptsNewWork(Phase phase);
bool acceptsInFlightWork(Phase phase);

}  // namespace htwos::provider

#endif  // HTWOS_PROVIDER_STATE_MACHINE_HPP_H