#pragma once

#include "agent/agent_loop.h"
#include <filesystem>

class Trajectory {
public:
    Trajectory(std::string taskId, std::string model);
    void record(const Step& step);
    void finish(RunResult run, std::int64_t elapsedMs);
    const RunResult& result() const { return result_; }
    const std::vector<Step>& steps() const { return steps_; }
    nlohmann::json toJson() const;

private:
    std::string taskId_;
    std::string model_;
    RunResult result_{false, "not_started", {}};
    std::int64_t totalTimeMs_ = 0;
    std::vector<Step> steps_;
};

void writeJson(const std::filesystem::path& destination, const nlohmann::json& data);
