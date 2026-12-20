#pragma once

#include <functional>
#include <string>
#include <nlohmann/json.hpp>
#include "../client/llm_client.h"
#include "../tools/tool_registry.h"
#include "skill_loader.h"

using namespace std;

struct AgentStepEvent {
    int stepIndex = 0;
    string toolName;
    nlohmann::json arguments = nlohmann::json::object();
    nlohmann::json result = nlohmann::json::object();
    long long latencyMs = 0;
    bool isFinalAnswer = false;
    string finalAnswer;
};

using StepHook = std::function<void(const AgentStepEvent&)>;

class AgentLoop {
protected:
    LLMClient& _client;
    ToolRegistry& _registry;
    int _maxSteps;
    string _systemPrompt;
    SkillLoader& _skillLoader;
    StepHook _stepHook;

    // Template Method hooks: subclasses may override observe() or act().
    virtual nlohmann::json observe(const nlohmann::json& history, const nlohmann::json& tools);
    virtual nlohmann::json act(const string& toolName, nlohmann::json& arguments);

public:
    AgentLoop(
        LLMClient& client, 
        ToolRegistry& registry, 
        SkillLoader& skillLoader, 
        const string& systemPrompt, 
        int maxSteps = 5);

    virtual ~AgentLoop() = default;

    void setStepHook(StepHook hook);

    // history có vai trò giữ toàn bộ hội thoại, hàm tự thêm câu hỏi của user vào cuối
    string run(nlohmann::json& history, const string& userInput);
};