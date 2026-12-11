#ifndef HTWOS_CONTRACT_V1_AGENT_HPP
#define HTWOS_CONTRACT_V1_AGENT_HPP

#include "htwos/contract/v1/common.hpp"
#include "htwos/agent/v1/agent.pb.h"

namespace htwos::contract::v1 {

inline constexpr char kAgentContract[] = "agent@1.0.0";

namespace agent = ::htwos::agent::v1;

using AgentService = agent::AgentService;
using TaskGraph = agent::TaskGraph;
using PlanNode = agent::PlanNode;
using ReplanRequest = agent::ReplanRequest;
using ReplanResponse = agent::ReplanResponse;

}  // namespace htwos::contract::v1

#endif  // HTWOS_CONTRACT_V1_AGENT_HPP