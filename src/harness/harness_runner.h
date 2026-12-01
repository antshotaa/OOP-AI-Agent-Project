#pragma once

#include "environment.h"
#include "evaluator.h"
#include "trajectory.h"

#include <map>

struct BenchmarkTask {
    std::string id;
    std::string instruction;
    std::string description;
    std::string difficulty;
    std::string evalType;
    int maxSteps;
    nlohmann::json criteria;
    std::map<std::string, std::string> fixtures;
};

std::vector<BenchmarkTask> loadTasks(const std::filesystem::path& path);

class HarnessRunner {
public:
    HarnessRunner(LLMClient& client, const SkillLoader& skills, std::string systemPrompt,
                  std::string model, ToolSettings settings, LoopThresholds thresholds = {});

    nlohmann::json runBatch(const std::vector<BenchmarkTask>& tasks, const std::filesystem::path& output);

private:
    LLMClient& client_;
    const SkillLoader& skills_;
    std::string systemPrompt_;
    std::string model_;
    ToolSettings settings_;
    LoopThresholds thresholds_;
    std::map<std::string, std::unique_ptr<Evaluator>> evaluators_;
};
