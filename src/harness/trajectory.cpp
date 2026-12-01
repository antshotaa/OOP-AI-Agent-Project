#include "trajectory.h"

#include <fstream>
#include <stdexcept>
#include <utility>

using nlohmann::json;

Trajectory::Trajectory(std::string taskId, std::string model)
    : taskId_(std::move(taskId)), model_(std::move(model)) {}

void Trajectory::record(const Step& step) { steps_.push_back(step); }

void Trajectory::finish(RunResult run, std::int64_t elapsedMs) {
    result_ = std::move(run);
    totalTimeMs_ = elapsedMs;
}

json Trajectory::toJson() const {
    std::int64_t totalTokens = 0;
    auto steps = json::array();
    for (const auto& step : steps_) {
        totalTokens += step.tokens;
        steps.push_back({{"step_id", step.id}, {"thought", step.thought}, {"action", step.action},
                         {"tool_result", step.toolResult}, {"tokens_used", step.tokens},
                         {"latency_ms", step.latencyMs}});
    }
    return {{"task_id", taskId_}, {"model", model_}, {"success", result_.success},
            {"status", result_.status}, {"answer", result_.answer}, {"total_tokens", totalTokens},
            {"total_time_ms", totalTimeMs_}, {"steps", std::move(steps)}};
}

void writeJson(const std::filesystem::path& destination, const json& data) {
    std::ofstream output(destination, std::ios::binary);
    if (!output) throw std::runtime_error("Cannot open JSON output: " + destination.filename().string());
    output << data.dump(2, ' ', false, json::error_handler_t::replace) << '\n';
    output.close();
    if (!output) throw std::runtime_error("Cannot save JSON output: " + destination.filename().string());
}
