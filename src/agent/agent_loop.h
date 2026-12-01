#pragma once

#include "client/llm_client.h"
#include "loop_detector.h"
#include "skill_loader.h"
#include "tools/tool_registry.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct Step {
    int id;
    std::string thought;
    nlohmann::json action;
    nlohmann::json toolResult;
    std::int64_t latencyMs = 0;
    std::int64_t tokens = 0;
};

struct RunResult {
    bool success;
    std::string status;
    std::string answer;
};

using StepHook = std::function<void(const Step&)>;

class AgentLoop {
public:
    AgentLoop(LLMClient& client, const ToolRegistry& registry, const SkillLoader& skills,
              std::string systemPrompt, int maxSteps = 8, LoopThresholds thresholds = {});
    virtual ~AgentLoop() = default;

    RunResult run(nlohmann::json& history, const std::string& userInput,
                  const std::vector<std::string>& images = {}, const StepHook& onStep = {});

protected:
    virtual nlohmann::json observe(const nlohmann::json& history, const nlohmann::json& tools);
    virtual nlohmann::json act(const std::string& name, nlohmann::json arguments);

private:
    LLMClient& client_;
    const ToolRegistry& registry_;
    const SkillLoader& skills_;
    std::string systemPrompt_;
    int maxSteps_;
    LoopThresholds thresholds_;
};
