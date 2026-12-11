/**
 * @file seed_data.hpp
 * @brief MVP 内置能力种子（与 Python 版一致）
 * @author wangml
 * @date 2026-12-07
 * @version 2026-12-07_v0.1.1
 */
#ifndef HTWOS_CAPABILITY_SEED_DATA_HPP_H
#define HTWOS_CAPABILITY_SEED_DATA_HPP_H

#include <vector>

#include "htwos/capability/types.hpp"

namespace htwos::capability {

std::vector<CapabilityManifest> defaultCapabilityManifests();

} // namespace htwos::capability

#endif // HTWOS_CAPABILITY_SEED_DATA_HPP_H