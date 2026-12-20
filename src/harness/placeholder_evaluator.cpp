#include "evaluator.h"

namespace {

std::vector<std::string> readStringArray(
    const nlohmann::json& j,
    const std::string& key
) {
    std::vector<std::string> result;
    if (!j.is_object() || !j.contains(key) || !j[key].is_array()) {
        return result;
    }
    for (const auto& item : j[key]) {
        if (item.is_string()) {
            result.push_back(item.get<std::string>());
        }
    }
    return result;
}

} // namespace

BenchmarkTask BenchmarkTask::fromJson(const nlohmann::json& j) {
    BenchmarkTask task;
    if (!j.is_object()) {
        return task;
    }

    if (j.contains("id") && j["id"].is_string()) {
        task.id = j["id"].get<std::string>();
    }
    if (j.contains("category") && j["category"].is_string()) {
        task.category = j["category"].get<std::string>();
    }
    if (j.contains("prompt") && j["prompt"].is_string()) {
        task.prompt = j["prompt"].get<std::string>();
    }

    task.expectedTools = readStringArray(j, "expected_tools");
    task.forbiddenTools = readStringArray(j, "forbidden_tools");
    task.expectedSubstrings = readStringArray(j, "expected_substrings");
    task.forbiddenSubstrings = readStringArray(j, "forbidden_substrings");
    task.expectedFiles = readStringArray(j, "expected_files");

    if (j.contains("eval_script") && j["eval_script"].is_string()) {
        task.evalScript = j["eval_script"].get<std::string>();
    }

    if (j.contains("max_tool_calls") && j["max_tool_calls"].is_number_integer()) {
        task.maxToolCalls = j["max_tool_calls"].get<int>();
    }
    if (j.contains("expect_success") && j["expect_success"].is_boolean()) {
        task.expectSuccess = j["expect_success"].get<bool>();
    }

    return task;
}

nlohmann::json BenchmarkTask::toJson() const {
    return {
        {"id", id},
        {"category", category},
        {"prompt", prompt},
        {"expected_tools", expectedTools},
        {"forbidden_tools", forbiddenTools},
        {"expected_substrings", expectedSubstrings},
        {"forbidden_substrings", forbiddenSubstrings},
        {"expected_files", expectedFiles},
        {"eval_script", evalScript},
        {"max_tool_calls", maxToolCalls},
        {"expect_success", expectSuccess}
    };
}

nlohmann::json EvalResult::toJson() const {
    return {
        {"task_id", taskId},
        {"evaluator", evaluatorName},
        {"passed", passed},
        {"score", score},
        {"reason", reason},
        {"details", details}
    };
}

std::string PlaceholderEvaluator::name() const {
    return "PlaceholderEvaluator";
}

EvalResult PlaceholderEvaluator::evaluate(
    const BenchmarkTask& task,
    const Trajectory& trajectory
) const {
    EvalResult res;
    res.taskId = task.id;
    res.evaluatorName = name();

    if (trajectory.loopDetected) {
        res.passed = false;
        res.score = 0.0;
        res.reason = "Execution aborted due to loop detection.";
        res.details.push_back(res.reason);
        return res;
    }

    if (!trajectory.completed || trajectory.finalAnswer.empty()) {
        res.passed = false;
        res.score = 0.0;
        res.reason = trajectory.errorMessage.empty()
            ? "Agent did not produce a final answer."
            : trajectory.errorMessage;
        res.details.push_back(res.reason);
        return res;
    }

    res.passed = true;
    res.score = 1.0;
    res.reason = "Agent completed with a non-empty response.";
    res.details.push_back("Completed in " + std::to_string(trajectory.stepCount) + " step(s).");
    return res;
}
