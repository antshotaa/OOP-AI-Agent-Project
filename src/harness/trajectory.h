#pragma once

#include <string>
#include <vector>
#include <nlohmann/json.hpp>

struct ToolCallRecord {
    std::string toolName;
    nlohmann::json arguments = nlohmann::json::object();
    nlohmann::json result = nlohmann::json::object();
    bool success = true;

    nlohmann::json toJson() const;
};

struct Trajectory {
    std::string taskId;
    std::string prompt;
    std::string finalAnswer;
    std::vector<ToolCallRecord> toolCalls;
    nlohmann::json history = nlohmann::json::array();
    long long latencyMs = 0;
    int stepCount = 0;
    bool loopDetected = false;
    bool completed = false;
    std::string errorMessage;

    bool usedTool(const std::string& toolName) const;
    int toolCallCount() const;
    int failedToolCallCount() const;

    nlohmann::json toJson() const;
    bool saveToFile(const std::string& filePath) const;

    static Trajectory fromHistory(
        const std::string& taskId,
        const std::string& prompt,
        const std::string& finalAnswer,
        const nlohmann::json& history,
        long long latencyMs
    );
};
