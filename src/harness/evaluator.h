#pragma once

#include "agent/agent_loop.h"
#include "tools/file_manager.h"

struct Evaluation {
    bool passed;
    std::string detail;
};

class Trajectory;

class Evaluator {
public:
    virtual ~Evaluator() = default;
    virtual Evaluation evaluate(const Trajectory& trajectory, const FileManager& files,
                                const nlohmann::json& criteria) const = 0;
};

class KeywordEvaluator : public Evaluator {
public:
    Evaluation evaluate(const Trajectory&, const FileManager&, const nlohmann::json&) const override;
};

class FunctionalEvaluator : public Evaluator {
public:
    Evaluation evaluate(const Trajectory&, const FileManager&, const nlohmann::json&) const override;
};

class VLMEvaluator : public Evaluator {
public:
    explicit VLMEvaluator(LLMClient& judge) : judge_(judge) {}
    Evaluation evaluate(const Trajectory&, const FileManager&, const nlohmann::json&) const override;

private:
    LLMClient& judge_;
};
