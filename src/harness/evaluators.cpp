#include "evaluator.h"
#include "trajectory.h"
#include "client/image.h"

#include <algorithm>
#include <cctype>
#include <limits>
#include <regex>
#include <stdexcept>

using nlohmann::json;

namespace {
std::string lower(std::string value) {
    std::ranges::transform(value, value.begin(),
                           [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

bool succeeded(const json& result) {
    if (!result.is_object()) return false;
    if (result.contains("success")) return result["success"] == true;
    return !result.contains("error") || result["error"].is_null() || result["error"] == "";
}

bool hasArguments(const json& actual, const json& expected) {
    for (const auto& [key, value] : expected.items()) {
        if (!actual.contains(key) || actual[key] != value) return false;
    }
    return true;
}

std::size_t occurrences(const Trajectory& trajectory, const std::string& tool,
                        const json& arguments, const bool countErrors) {
    std::size_t total = 0;
    for (const auto& step : trajectory.steps()) {
        if (step.action.value("type", "") != "tool_calls") continue;
        const auto& calls = step.action.at("calls");
        for (std::size_t i = 0; i < calls.size() && i < step.toolResult.size(); ++i) {
            const auto& function = calls[i].at("function");
            const auto& args = function.at("arguments");
            const auto& result = step.toolResult[i];
            if (result.is_object() && result.value("skipped", false)) continue;
            if (function.at("name") == tool && (countErrors || succeeded(result)) &&
                hasArguments(args, arguments)) {
                ++total;
            }
        }
    }
    return total;
}
}

Evaluation KeywordEvaluator::evaluate(const Trajectory& trajectory, const FileManager&, const json& criteria) const {
    if (!trajectory.result().success) return {false, trajectory.result().status};
    const auto answer = lower(trajectory.result().answer);
    const auto keywords = criteria.at("keywords").get<std::vector<std::string>>();
    if (keywords.empty()) throw std::invalid_argument("Keyword evaluation requires at least one keyword");
    for (const auto& keyword : keywords) {
        if (keyword.empty()) throw std::invalid_argument("Keyword must be nonempty");
        if (!answer.contains(lower(keyword))) return {false, "Missing keyword: " + keyword};
    }
    return {true, "All keywords found in final answer"};
}

Evaluation FunctionalEvaluator::evaluate(const Trajectory& trajectory, const FileManager& files,
                                           const json& criteria) const {
    if (!trajectory.result().success) return {false, trajectory.result().status};
    const auto& checks = criteria.at("checks");
    if (!checks.is_array() || checks.empty()) throw std::invalid_argument("Checks must be a nonempty array");
    for (const auto& check : checks) {
        const auto type = check.at("type").get<std::string>();
        if (type == "tool_count") {
            const auto name = check.at("tool").get<std::string>();
            const auto args = check.value("arguments", json::object());
            if (!args.is_object()) throw std::invalid_argument("Tool check arguments must be an object");
            const auto minimum = check.value("min", std::size_t{1});
            const auto maximum = check.value("max", std::numeric_limits<std::size_t>::max());
            const auto count = occurrences(trajectory, name, args, check.value("include_errors", false));
            if (count < minimum || count > maximum) {
                return {false, "Unexpected count for " + name + ": " + std::to_string(count)};
            }
        } else if (type == "file_equals") {
            const auto path = check.at("path").get<std::string>();
            const auto file = files.readFile(path);
            if (!file.success) return {false, "Cannot read expected file: " + path};
            if (file.content != check.at("content").get<std::string>()) {
                return {false, "Unexpected contents in " + path};
            }
        } else if (type == "answer_regex") {
            const auto pattern = check.at("pattern").get<std::string>();
            if (!std::regex_search(trajectory.result().answer, std::regex(pattern))) {
                return {false, "Final answer did not match the expected format or value"};
            }
        } else {
            throw std::invalid_argument("Unknown functional check: " + type);
        }
    }
    return {true, "All functional checks passed"};
}

Evaluation VLMEvaluator::evaluate(const Trajectory& trajectory, const FileManager& files, const json& criteria) const {
    if (!trajectory.result().success) return {false, trajectory.result().status};
    const auto image = files.readFile(criteria.at("image").get<std::string>());
    if (!image.success || image.content.empty()) return {false, "Cannot read evaluator image"};
    const json messages = json::array({
        {{"role", "system"}, {"content", "You are a visual benchmark evaluator. Reply exactly PASS or FAIL."}},
        {{"role", "user"}, {"content", criteria.at("prompt")}, {"images", {encodeBase64(image.content)}}}
    });
    const auto response = judge_.chat(messages);
    if (!response.is_object() || !response.contains("message") || !response["message"].is_object() ||
        !response["message"].contains("content") || !response["message"]["content"].is_string()) {
        return {false, "Visual judge did not return a valid answer"};
    }
    const auto verdict = lower(response["message"]["content"].get<std::string>());
    return {std::regex_match(verdict, std::regex(R"(\s*pass\s*)")), "Visual judge: " + verdict};
}
