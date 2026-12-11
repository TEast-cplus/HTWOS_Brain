/**
 * @file state_machine.cpp
 * @brief Provider 阶段迁移表实现
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1
 */
#include "htwos/provider/state_machine.hpp"

namespace htwos::provider {

bool canTransition(Phase from_phase, Phase to_phase)
{
    if (from_phase == to_phase) {
        return true;
    }
    switch (from_phase) {
    case Phase::kRegistering:
        return Phase::kActive == to_phase || Phase::kFault == to_phase;
    case Phase::kActive:
        return Phase::kDraining == to_phase || Phase::kFault == to_phase;
    case Phase::kDraining:
        return Phase::kUnloaded == to_phase || Phase::kFault == to_phase;
    case Phase::kFault:
        return Phase::kRegistering == to_phase || Phase::kUnloaded == to_phase;
    case Phase::kUnloaded:
        return Phase::kRegistering == to_phase;
    }
    return false;
}

bool acceptsNewWork(Phase phase)
{
    return Phase::kActive == phase;
}

bool acceptsInFlightWork(Phase phase)
{
    return Phase::kActive == phase || Phase::kDraining == phase;
}

}  // namespace htwos::provider