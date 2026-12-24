#include "harness_runner.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <ostream>
#include <stdexcept>

namespace fs = std::filesystem;

nlohmann::json TaskRunReport::toJson() const {
    return {
        {"task", task.toJson()},
        {"trajectory", trajectory.toJson()},
        {"evaluation", evaluation.toJson()}
    };
}

nlohmann::json BenchmarkSummary::toJson() const {
    nlohmann::json reportsJson = nlohmann::json::array();
    for (const auto& report : reports) {
        reportsJson.push_back(report.toJson());
    }

    return {
        {"total_tasks", totalTasks},
        {"passed_tasks", passedTasks},
        {"failed_tasks", failedTasks},
        {"pass_rate", passRate},
        {"average_score", averageScore},
        {"average_latency_ms", averageLatencyMs},
        {"reports", reportsJson}
    };
}

bool BenchmarkSummary::saveReport(const std::string& filePath) const {
    fs::path path(filePath);
    if (path.has_parent_path()) {
        std::error_code ec;
        fs::create_directories(path.parent_path(), ec);
        if (ec) {
            return false;
        }
    }

    std::ofstream out(filePath);
    if (!out.is_open()) {
        return false;
    }

    out << toJson().dump(4) << '\n';
    return out.good();
}

void BenchmarkSummary::printSummary(std::ostream& os) const {
    os << "\n=== Evaluation Summary ===\n";
    os << "Total tasks : " << totalTasks << '\n';
    os << "Passed      : " << passedTasks << '\n';
    os << "Failed      : " << failedTasks << '\n';
    os << std::fixed << std::setprecision(1);
    os << "Pass rate   : " << (passRate * 100.0) << "%\n";
    os << std::setprecision(3);
    os << "Avg score   : " << averageScore << '\n';
    os << std::setprecision(1);
    os << "Avg latency : " << averageLatencyMs << " ms\n\n";

    for (const auto& report : reports) {
        os << (report.evaluation.passed ? "[PASS] " : "[FAIL] ")
           << report.task.id
           << " (" << report.task.category << ")"
           << " | score=" << std::setprecision(2) << report.evaluation.score
           << " | tools=" << report.trajectory.toolCallCount()
           << " | " << report.trajectory.latencyMs << " ms"
           << " | " << report.evaluation.reason << '\n';
    }
}

HarnessRunner::HarnessRunner(
    LLMClient& client,
    ToolRegistry& registry,
    SkillLoader& skillLoader,
    std::string systemPrompt,
    int maxSteps
) :
    _client(client),
    _registry(registry),
    _skillLoader(skillLoader),
    _systemPrompt(std::move(systemPrompt)),
    _maxSteps(maxSteps)
{
}

std::vector<BenchmarkTask> HarnessRunner::loadTasks(const std::string& tasksJsonPath) const {
    std::ifstream in(tasksJsonPath);
    if (!in.is_open()) {
        throw std::runtime_error("Cannot open tasks file: " + tasksJsonPath);
    }

    nlohmann::json root;
    in >> root;

    nlohmann::json taskArray;
    if (root.is_array()) {
        taskArray = root;
    } else if (root.is_object() && root.contains("tasks") && root["tasks"].is_array()) {
        taskArray = root["tasks"];
    } else {
        throw std::runtime_error("Invalid tasks JSON format: expected array or {\"tasks\": [...]}.");
    }

    std::vector<BenchmarkTask> tasks;
    tasks.reserve(taskArray.size());
    for (const auto& item : taskArray) {
        tasks.push_back(BenchmarkTask::fromJson(item));
    }
    return tasks;
}

TaskRunReport HarnessRunner::runTask(
    const BenchmarkTask& task,
    const Evaluator& evaluator
) {
    AgentLoop agent(_client, _registry, _skillLoader, _systemPrompt, _maxSteps);

    std::vector<AgentStepEvent> hookEvents;
    agent.setStepHook([&hookEvents](const AgentStepEvent& evt) {
        hookEvents.push_back(evt);
    });

    nlohmann::json history = nlohmann::json::array();
    history.push_back({
        {"role", "system"},
        {"content", _systemPrompt}
    });

    const auto startTime = std::chrono::steady_clock::now();
    std::string finalAnswer;
    try {
        finalAnswer = agent.run(history, task.prompt);
    } catch (const std::exception& e) {
        finalAnswer = std::string("Agent exception: ") + e.what();
    } catch (...) {
        finalAnswer = "Unknown exception occurred during agent execution.";
    }
    const auto endTime = std::chrono::steady_clock::now();

    const long long latencyMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        endTime - startTime
    ).count();

    Trajectory trajectory = Trajectory::fromHistory(
        task.id,
        task.prompt,
        finalAnswer,
        history,
        latencyMs
    );

    if (finalAnswer.rfind("Agent exception:", 0) == 0 ||
        finalAnswer == "Unknown exception occurred during agent execution.") {
        trajectory.completed = false;
        trajectory.errorMessage = finalAnswer;
      }
    if (!hookEvents.empty() && trajectory.stepCount == 0) {
         trajectory.stepCount = static_cast<int>(hookEvents.size());
     }
    EvalResult evaluation = evaluator.evaluate(task, trajectory);

    TaskRunReport report;
    report.task = task;
    report.trajectory = std::move(trajectory);
    report.evaluation = std::move(evaluation);
    return report;
}

BenchmarkSummary HarnessRunner::runAll(
    const std::vector<BenchmarkTask>& tasks,
    const Evaluator& evaluator,
    const std::string& trajectoryDir
) {
    BenchmarkSummary summary;
    summary.totalTasks = static_cast<int>(tasks.size());
    summary.reports.reserve(tasks.size());

    double totalScore = 0.0;
    long long totalLatencyMs = 0;

    for (const auto& task : tasks) {
        TaskRunReport report = runTask(task, evaluator);

        if (!trajectoryDir.empty()) {
            const fs::path trajPath = fs::path(trajectoryDir) / (task.id + ".json");
            report.trajectory.saveToFile(trajPath.string());
        }

        if (report.evaluation.passed) {
            ++summary.passedTasks;
        } else {
            ++summary.failedTasks;
        }

        totalScore += report.evaluation.score;
        totalLatencyMs += report.trajectory.latencyMs;
        summary.reports.push_back(std::move(report));
    }

    if (summary.totalTasks > 0) {
        summary.passRate = static_cast<double>(summary.passedTasks) /
            static_cast<double>(summary.totalTasks);
        summary.averageScore = totalScore / static_cast<double>(summary.totalTasks);
        summary.averageLatencyMs = static_cast<double>(totalLatencyMs) /
            static_cast<double>(summary.totalTasks);
    }

    return summary;
}
