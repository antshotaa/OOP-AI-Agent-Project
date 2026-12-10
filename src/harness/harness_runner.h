#pragma once

#include "evaluator.h"
#include "trajectory.h"
#include "../agent/agent_loop.h"
#include "../agent/skill_loader.h"
#include "../client/llm_client.h"
#include "../tools/tool_registry.h"

#include <iosfwd>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

struct TaskRunReport {
    BenchmarkTask task;
    Trajectory trajectory;
    EvalResult evaluation;

    nlohmann::json toJson() const;
};

struct BenchmarkSummary {
    int totalTasks = 0;
    int passedTasks = 0;
    int failedTasks = 0;
    double passRate = 0.0;
    double averageScore = 0.0;
    double averageLatencyMs = 0.0;
    std::vector<TaskRunReport> reports;

    nlohmann::json toJson() const;
    bool saveReport(const std::string& filePath) const;
    void printSummary(std::ostream& os) const;
};

class HarnessRunner {
private:
    LLMClient& _client;
    ToolRegistry& _registry;
    SkillLoader& _skillLoader;
    std::string _systemPrompt;
    int _maxSteps;

public:
    HarnessRunner(
        LLMClient& client,
        ToolRegistry& registry,
        SkillLoader& skillLoader,
        std::string systemPrompt,
        int maxSteps = 5
    );

    std::vector<BenchmarkTask> loadTasks(const std::string& tasksJsonPath) const;

    TaskRunReport runTask(
        const BenchmarkTask& task,
        const Evaluator& evaluator
    );

    BenchmarkSummary runAll(
        const std::vector<BenchmarkTask>& tasks,
        const Evaluator& evaluator,
        const std::string& trajectoryDir = ""
    );
};
