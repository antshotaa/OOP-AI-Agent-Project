#include "harness_runner.h"
#include "path_utf8.h"

#include <chrono>
#include <fstream>
#include <iostream>
#include <regex>
#include <set>
#include <stdexcept>
#include <utility>

using nlohmann::json;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

std::vector<BenchmarkTask> loadTasks(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open benchmark task file");
    const auto data = json::parse(input);
    if (!data.is_array() || data.empty()) throw std::invalid_argument("Tasks must be a nonempty JSON array");

    const std::regex idPattern("[a-z][a-z0-9_-]{0,63}");
    std::set<std::string> ids;
    std::vector<BenchmarkTask> tasks;
    for (const auto& item : data) {
        BenchmarkTask task{
            item.at("id").get<std::string>(),
            item.at("instruction").get<std::string>(),
            item.value("description", std::string{}),
            item.at("difficulty").get<std::string>(),
            item.at("eval_type").get<std::string>(),
            item.value("max_steps", 8),
            item.at("criteria"),
            item.value("fixtures", std::map<std::string, std::string>{})
        };
        if (!std::regex_match(task.id, idPattern) || !ids.insert(task.id).second) {
            throw std::invalid_argument("Invalid or duplicate task ID: " + task.id);
        }
        if (task.instruction.empty() || task.maxSteps < 1 || task.maxSteps > 100 || !task.criteria.is_object() ||
            (task.difficulty != "easy" && task.difficulty != "medium" && task.difficulty != "hard")) {
            throw std::invalid_argument("Invalid task settings: " + task.id);
        }
        tasks.push_back(std::move(task));
    }
    return tasks;
}

HarnessRunner::HarnessRunner(LLMClient& client, const SkillLoader& skills, std::string systemPrompt,
                             std::string model, ToolSettings settings, LoopThresholds thresholds)
    : client_(client), skills_(skills), systemPrompt_(std::move(systemPrompt)), model_(std::move(model)),
      settings_(std::move(settings)), thresholds_(thresholds) {
    evaluators_.emplace("keyword", std::make_unique<KeywordEvaluator>());
    evaluators_.emplace("functional", std::make_unique<FunctionalEvaluator>());
    evaluators_.emplace("vlm", std::make_unique<VLMEvaluator>(client_));
}

json HarnessRunner::runBatch(const std::vector<BenchmarkTask>& tasks, const fs::path& output) {
    if (tasks.empty()) throw std::invalid_argument("Cannot evaluate an empty task list");
    for (const auto& task : tasks) {
        if (!evaluators_.contains(task.evalType)) {
            throw std::invalid_argument("Unknown evaluator for " + task.id + ": " + task.evalType);
        }
    }
    const auto outputDir = createRunDirectory(output, "batch-");
    auto results = json::array();
    std::size_t passed = 0;
    std::map<std::string, std::pair<std::size_t, std::size_t>> difficultyTotals;

    for (const auto& task : tasks) {
        const auto start = Clock::now();
        Trajectory trajectory(task.id, model_);
        Evaluation evaluation{false, "Task did not run"};
        try {
            SandboxEnvironment env(outputDir / task.id, settings_);
            for (const auto& [path, content] : task.fixtures) {
                const auto result = env.files().writeFile(path, content);
                if (!result.success) throw std::runtime_error("Fixture " + path + ": " + result.error);
            }
            // Each task begins with a fresh conversation, filesystem and database.
            AgentLoop agent(client_, env.registry(), skills_, systemPrompt_, task.maxSteps, thresholds_);
            auto history = json::array();
            auto result = agent.run(history, task.instruction, {},
                                    [&](const Step& step) { trajectory.record(step); });
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start);
            trajectory.finish(std::move(result), elapsed.count());
            evaluation = evaluators_.at(task.evalType)->evaluate(trajectory, env.files(), task.criteria);
        } catch (const std::exception& error) {
            evaluation = {false, error.what()};
            if (trajectory.result().status == "not_started") {
                const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start);
                trajectory.finish({false, "harness_error", error.what()}, elapsed.count());
            }
        }

        const auto filename = "trajectory_" + task.id + ".json";
        auto trace = trajectory.toJson();
        trace["evaluation"] = {{"passed", evaluation.passed}, {"detail", evaluation.detail}};
        writeJson(outputDir / filename, trace);

        auto& [passedAtLevel, totalAtLevel] = difficultyTotals[task.difficulty];
        ++totalAtLevel;
        if (evaluation.passed) {
            ++passed;
            ++passedAtLevel;
        }
        results.push_back({{"id", task.id}, {"difficulty", task.difficulty}, {"eval_type", task.evalType},
                           {"passed", evaluation.passed}, {"detail", evaluation.detail},
                           {"status", trajectory.result().status}, {"trajectory", filename},
                           {"total_tokens", trace.at("total_tokens")}, {"total_time_ms", trace.at("total_time_ms")}});
        std::cout << task.id << ' ' << (evaluation.passed ? "PASS" : "FAIL") << " - " << evaluation.detail << std::endl;
    }

    auto byDifficulty = json::object();
    for (const auto& [level, totals] : difficultyTotals) {
        const auto& [successes, total] = totals;
        byDifficulty[level] = {{"passed", successes}, {"total", total}};
    }
    const json report = {{"model", model_}, {"total", tasks.size()}, {"passed", passed},
                         {"success_rate", static_cast<double>(passed) / tasks.size()},
                         {"by_difficulty", byDifficulty}, {"tasks", results}};
    writeJson(outputDir / "results.json", report);
    std::cout << "Report: " << pathToUtf8(outputDir / "results.json") << '\n';
    return report;
}
