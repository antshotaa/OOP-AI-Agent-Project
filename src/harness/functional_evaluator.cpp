#include "evaluator.h"

#include <cstdlib>
#include <filesystem>

namespace fs = std::filesystem;

std::string FunctionalEvaluator::name() const {
    return "FunctionalEvaluator";
}

EvalResult FunctionalEvaluator::evaluate(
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

    recordCheck(
        trajectory.completed && !trajectory.loopDetected,
        "Agent completed without loop or fatal error.",
        trajectory.errorMessage.empty()
            ? "Agent did not complete."
            : "Agent failed: " + trajectory.errorMessage
    );

    for (const auto& expectedFile : task.expectedFiles) {
        std::error_code ec;
        const bool exists = fs::exists(expectedFile, ec) && fs::is_regular_file(expectedFile, ec);
        recordCheck(
            exists,
            "Expected file exists: '" + expectedFile + "'.",
            "Missing expected file: '" + expectedFile + "'."
        );
    }

    if (!task.evalScript.empty()) {
        const int exitCode = std::system(task.evalScript.c_str());
        recordCheck(
            exitCode == 0,
            "eval_script exited with code 0.",
            "eval_script failed with exit code " + std::to_string(exitCode) + "."
        );
    }

    res.score = (totalChecks > 0)
        ? static_cast<double>(passedChecks) / static_cast<double>(totalChecks)
        : 1.0;
    res.passed = (passedChecks == totalChecks);
    res.reason = std::to_string(passedChecks) + "/" +
        std::to_string(totalChecks) + " functional checks passed.";
    return res;
}
