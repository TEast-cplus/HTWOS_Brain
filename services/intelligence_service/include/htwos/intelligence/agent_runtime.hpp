#pragma once

#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

#include <nlohmann/json.hpp>

#include "htwos/intelligence/context_manager.hpp"
#include "htwos/intelligence/memory_manager.hpp"
#include "htwos/intelligence/model_client.hpp"
#include "htwos/intelligence/skill_validator.hpp"
#include "htwos/intelligence/types.hpp"

namespace htwos::intelligence {

class AgentRuntime {
 public:
    AgentRuntime(ContextManager context, MemoryManager memory,
                 ModelClient model, SkillValidator skills);

    nlohmann::json startAgent(const StartAgentRequest& request,
                              std::string& error);

    nlohmann::json requestReplan(const std::string& agent_id,
                                 const nlohmann::json& replan_body,
                                 std::string& error);

    std::optional<nlohmann::json> getAgentStatus(
        const std::string& agent_id) const;

    bool stopAgent(const std::string& agent_id, const std::string& reason);

    std::optional<std::string> agentIdForTask(const std::string& task_id) const;

 private:
    static std::string makeAgentId(const std::string& task_id);

    ContextManager m_context;
    MemoryManager m_memory;
    ModelClient m_model;
    SkillValidator m_skills;

    mutable std::mutex m_mutex;
    std::unordered_map<std::string, AgentRecord> m_by_agent;
    std::unordered_map<std::string, std::string> m_task_to_agent;
};

AgentRuntime& defaultAgentRuntime();

}  // namespace htwos::intelligence