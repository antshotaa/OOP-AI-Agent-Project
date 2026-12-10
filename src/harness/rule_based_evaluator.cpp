#include "evaluator.h"

#include <algorithm>
#include <cctype>

namespace {

std::string toLowerAscii(const std::string& input) {
    std::string out = input;
    std::transform(out.begin(), out.end(), out.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return out;
}

bool containsCaseInsensitive(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) {
        return true;
    }
    return toLowerAscii(haystack).find(toLowerAscii(needle)) != std::string::npos;
}

} // namespace

std::string RuleBasedEvaluator::name() const {
    return "RuleBasedEvaluator";
}

EvalResult RuleBasedEvaluator::evaluate(
    const BenchmarkTask& task,
    const Trajectory& trajectory
) const {
    EvalResult res;
    res.taskId = task.id;
    res.evaluatorName = name();

    int totalChecks = 0;
    int passedChecks = 0;

    auto recordCheck = [&](bool ok, const std::string& passMsg, const std::string& failMsg) {
        ++totalChecks;
        if (ok) {
            ++passedChecks;
            res.details.push_back("[PASS] " + passMsg);
        } else {
            res.details.push_back("[FAIL] " + failMsg);
        }
    };

    if (task.expectSuccess) {
        recordCheck(
            trajectory.completed && !trajectory.loopDetected && !trajectory.finalAnswer.empty(),
            "Agent completed without errors or loops.",
            trajectory.errorMessage.empty()
                ? "Agent failed to complete with a valid answer."
                : "Agent failed: " + trajectory.errorMessage
        );
    } else {
        recordCheck(
            !trajectory.completed || trajectory.loopDetected,
            "Agent stopped/failed as expected.",
            "Expected failure or abort, but agent completed normally."
        );
    }

    for (const auto& expectedTool : task.expectedTools) {
        const bool used = trajectory.usedTool(expectedTool);
        recordCheck(
            used,
            "Called expected tool '" + expectedTool + "'.",
            "Missing expected tool call '" + expectedTool + "'."
        );
    }

    for (const auto& forbiddenTool : task.forbiddenTools) {
        const bool used = trajectory.usedTool(forbiddenTool);
        recordCheck(
            !used,
            "Avoided forbidden tool '" + forbiddenTool + "'.",
            "Called forbidden tool '" + forbiddenTool + "'."
        );
    }

    for (const auto& expectedSub : task.expectedSubstrings) {
        const bool found = containsCaseInsensitive(trajectory.finalAnswer, expectedSub);
        recordCheck(
            found,
            "Final answer contains '" + expectedSub + "'.",
            "Final answer missing expected text '" + expectedSub + "'."
        );
    }

    for (const auto& forbiddenSub : task.forbiddenSubstrings) {
        const bool found = containsCaseInsensitive(trajectory.finalAnswer, forbiddenSub);
        recordCheck(
            !found,
            "Final answer excludes '" + forbiddenSub + "'.",
            "Final answer contains forbidden text '" + forbiddenSub + "'."
        );
    }

    if (task.maxToolCalls >= 0) {
        const int actualCalls = trajectory.toolCallCount();
        recordCheck(
            actualCalls <= task.maxToolCalls,
            "Tool call count (" + std::to_string(actualCalls) + ") within limit (" +
                std::to_string(task.maxToolCalls) + ").",
            "Tool call count (" + std::to_string(actualCalls) + ") exceeded limit (" +
                std::to_string(task.maxToolCalls) + ")."
        );
    }

    res.score = (totalChecks > 0)
        ? static_cast<double>(passedChecks) / static_cast<double>(totalChecks)
        : 1.0;
    res.passed = (passedChecks == totalChecks);
    res.reason = std::to_string(passedChecks) + "/" + std::to_string(totalChecks) + " checks passed.";
    return res;
}

void CompositeEvaluator::addEvaluator(std::unique_ptr<Evaluator> evaluator) {
    if (evaluator) {
        _evaluators.push_back(std::move(evaluator));
    }
}

std::string CompositeEvaluator::name() const {
    return "CompositeEvaluator";
}

EvalResult CompositeEvaluator::evaluate(
    const BenchmarkTask& task,
    const Trajectory& trajectory
) const {
    EvalResult res;
    res.taskId = task.id;
    res.evaluatorName = name();

    if (_evaluators.empty()) {
        res.passed = true;
        res.score = 1.0;
        res.reason = "No child evaluators configured.";
        return res;
    }

    bool allPassed = true;
    double scoreSum = 0.0;
    int passedCount = 0;

    for (const auto& evaluator : _evaluators) {
        EvalResult child = evaluator->evaluate(task, trajectory);
        allPassed = allPassed && child.passed;
        scoreSum += child.score;
        if (child.passed) {
            ++passedCount;
        }
        res.details.push_back(
            "[" + child.evaluatorName + "] " +
            (child.passed ? "PASS" : "FAIL") + " (" + child.reason + ")"
        );
    }

    res.passed = allPassed;
    res.score = scoreSum / static_cast<double>(_evaluators.size());
    res.reason = std::to_string(passedCount) + "/" +
        std::to_string(_evaluators.size()) + " evaluators passed.";
    return res;
}
