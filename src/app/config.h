#pragma once

#include "agent/loop_detector.h"
#include "harness/environment.h"

struct AppConfig {
    std::string baseUrl = "http://127.0.0.1:11434";
    std::string model = "qwen2.5:3b";
    double temperature = 0;
    int maxTokens = 512;
    long timeoutSeconds = 120;
    int maxSteps = 8;
    LoopThresholds thresholds;
    ToolSettings tools;
    std::filesystem::path workspace = ".agent-workspace";
    std::filesystem::path output = ".agent-runs";
    std::filesystem::path assets = ".";

    static AppConfig fromEnvironment();
};

std::string loadSystemPrompt(const std::filesystem::path& assets);
