#pragma once

#include "trajectory.h"

#include <memory>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

struct BenchmarkTask {
    std::string id;
    std::string category;
    std::string prompt;
    std::vector<std::string> expectedTools;
    std::vector<std::string> forbiddenTools;
    std::vector<std::string> expectedSubstrings;
    std::vector<std::string> forbiddenSubstrings;
    std::vector<std::string> expectedFiles;
    std::string evalScript;
    int maxToolCalls = -1;
    bool expectSuccess = true;

    static BenchmarkTask fromJson(const nlohmann::json& j);
    nlohmann::json toJson() const;
};

struct EvalResult {
    std::string taskId;
    std::string evaluatorName;
    bool passed = false;
    double score = 0.0;
    std::string reason;
    std::vector<std::string> details;

    nlohmann::json toJson() const;
};

class Evaluator {
public:
    virtual ~Evaluator() = default;

    virtual std::string name() const = 0;
    virtual EvalResult evaluate(
        const BenchmarkTask& task,
        const Trajectory& trajectory
    ) const = 0;
};

class PlaceholderEvaluator : public Evaluator {
public:
    std::string name() const override;
    EvalResult evaluate(
        const BenchmarkTask& task,
        const Trajectory& trajectory
    ) const override;
};

class RuleBasedEvaluator : public Evaluator {
public:
    std::string name() const override;
    EvalResult evaluate(
        const BenchmarkTask& task,
        const Trajectory& trajectory
    ) const override;
};

using KeywordEvaluator = RuleBasedEvaluator;

class FunctionalEvaluator : public Evaluator {
public:
    std::string name() const override;
    EvalResult evaluate(
        const BenchmarkTask& task,
        const Trajectory& trajectory
    ) const override;
};

class CompositeEvaluator : public Evaluator {
private:
    std::vector<std::unique_ptr<Evaluator>> _evaluators;

public:
    void addEvaluator(std::unique_ptr<Evaluator> evaluator);
    std::string name() const override;
    EvalResult evaluate(
        const BenchmarkTask& task,
        const Trajectory& trajectory
    ) const override;
};
