#include "agent_loop.h"

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <utility>

using nlohmann::json;
using Clock = std::chrono::steady_clock;

namespace {
constexpr std::size_t maxCallsPerTurn = 8;

bool failed(const json& result) {
    if (!result.is_object()) return false;
    if (result.contains("success") && result["success"].is_boolean()) return !result["success"].get<bool>();
    return result.contains("error") && !result["error"].is_null() && result["error"] != "";
}

json toolMessage(const std::string& name, const json& result) {
    // Some chat templates render only content from tool messages.
    json content = result.is_object() ? result : json{{"result", result}};
    content["tool"] = name;
    return {{"role", "tool"}, {"tool_name", name},
            {"content", content.dump(-1, ' ', false, json::error_handler_t::replace)}};
}

std::int64_t readTokens(const json& response, const char* key) {
    const auto it = response.find(key);
    if (it == response.end() || !it->is_number_integer()) return 0;
    const auto count = it->get<std::int64_t>();
    return count > 0 && count <= 1000000000 ? count : 0;
}

bool normalizeCalls(json& calls) {
    if (!calls.is_array() || calls.size() > maxCallsPerTurn) return false;
    for (auto& call : calls) {
        if (!call.is_object() || !call.contains("function") || !call["function"].is_object()) return false;
        auto& function = call["function"];
        if (!function.contains("name") || !function["name"].is_string() ||
            function["name"].get_ref<const std::string&>().empty() || !function.contains("arguments")) {
            return false;
        }
        auto& args = function["arguments"];
        if (args.is_string()) args = json::parse(args.get_ref<const std::string&>(), nullptr, false);
        if (!args.is_object()) return false;
    }
    return true;
}
}

AgentLoop::AgentLoop(LLMClient& client, const ToolRegistry& registry, const SkillLoader& skills,
                     std::string systemPrompt, int maxSteps, LoopThresholds thresholds)
    : client_(client), registry_(registry), skills_(skills), systemPrompt_(std::move(systemPrompt)),
      maxSteps_(maxSteps), thresholds_(thresholds) {
    if (maxSteps_ < 1 || maxSteps_ > 100) throw std::invalid_argument("max_steps must be 1-100");
}

json AgentLoop::observe(const json& history, const json& tools) { return client_.chat(history, tools); }

json AgentLoop::act(const std::string& name, json arguments) {
    try {
        auto* tool = registry_.getTool(name);
        if (!tool) return {{"error", "Tool unavailable or denied: " + name}};
        return tool->exec(arguments);
    } catch (const std::exception& error) {
        return {{"error", error.what()}};
    }
}

RunResult AgentLoop::run(json& history, const std::string& userInput,
                         const std::vector<std::string>& images, const StepHook& onStep) {
    static const json noCalls = json::array();
    LoopDetector detector(thresholds_);
    if (!history.is_array()) throw std::invalid_argument("Conversation history must be an array");

    auto prompt = systemPrompt_;
    const auto* skill = skills_.selectSkill(userInput);
    const auto* recovery = skills_.findSkill("Error Recovery");
    bool recoveryActive = recovery && skill == recovery;
    if (skill) prompt += "\n\nActive skill: " + skill->name + "\n" + skill->content;
    const json systemMessage = {{"role", "system"}, {"content", prompt}};
    if (history.empty() || !history.front().is_object() || history.front().value("role", "") != "system") {
        history.insert(history.begin(), systemMessage);
    } else {
        history[0] = systemMessage;
    }

    json user = {{"role", "user"}, {"content", userInput}};
    if (!images.empty()) user["images"] = images;
    history.push_back(std::move(user));
    const auto tools = registry_.getToolDefinitions();

    for (int i = 0; i < maxSteps_; ++i) {
        const auto start = Clock::now();
        Step step{i, {}, json::object(), json::array()};
        const auto emit = [&] {
            step.latencyMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
            if (onStep) onStep(step);
        };
        const auto error = [&](const std::string& status, const std::string& message) {
            step.action = {{"type", "error"}, {"status", status}, {"message", message}};
            emit();
            return RunResult{false, status, message};
        };

        json response;
        try {
            response = observe(history, tools);
        } catch (const std::exception& failure) {
            return error("llm_error", failure.what());
        }
        step.tokens = readTokens(response, "prompt_eval_count") + readTokens(response, "eval_count");
        if (response.is_object() && response.contains("error")) {
            return error("llm_error", response["error"].is_string()
                ? response["error"].get<std::string>() : "LLM returned an invalid error");
        }
        if (!response.is_object() || !response.contains("message") || !response["message"].is_object()) {
            return error("invalid_response", "LLM response does not contain a message");
        }

        auto message = std::move(response["message"]);
        if (!message.contains("role") || message["role"] != "assistant" ||
            (message.contains("content") && !message["content"].is_string())) {
            return error("invalid_response", "Invalid assistant message");
        }
        const auto content = message.value("content", std::string{});
        auto calls = message.contains("tool_calls") ? message["tool_calls"] : noCalls;
        if (!normalizeCalls(calls)) return error("invalid_response", "Invalid assistant tool calls");
        if (message.contains("thinking") && message["thinking"].is_string()) {
            step.thought = message["thinking"].get<std::string>();
        } else if (!calls.empty()) {
            step.thought = content;
        }

        if (calls.empty()) {
            if (content.empty()) return error("invalid_response", "LLM returned an empty answer");
            if (response.contains("done_reason") && response["done_reason"] == "length") {
                return error("token_limit", "LLM reached the output token limit before completing the answer");
            }
            step.action = {{"type", "final"}, {"answer", content}};
            history.push_back(std::move(message));
            emit();
            return {true, "completed", content};
        }

        message["tool_calls"] = calls;
        history.push_back(std::move(message));
        step.action = {{"type", "tool_calls"}, {"calls", calls}};
        const auto& firstName = calls.front()["function"]["name"].get_ref<const std::string&>();
        const auto* firstTool = registry_.getTool(firstName);
        bool canContinueBatch = firstTool && !firstTool->mutatesState();
        std::size_t processed = 0;
        bool stopped = false;
        for (const auto& call : calls) {
            const auto& function = call["function"];
            const auto& name = function["name"].get_ref<const std::string&>();
            const auto& args = function["arguments"];
            if (processed++ > 0 && !stopped && (!canContinueBatch || name != firstName)) {
                canContinueBatch = false;
                const json result = {{"success", false}, {"skipped", true},
                    {"error", "Deferred. Read the earlier tool results before calling " +
                              name + " with concrete arguments."}};
                step.toolResult.push_back(result);
                history.push_back(toolMessage(name, result));
                continue;
            }
            json result;
            if (!stopped) {
                if (const auto notice = detector.observe(name, args)) {
                    std::clog << "Tool loop " << (notice->critical ? "critical" : "warning")
                              << " (" << notice->pattern << "): " << name << '\n';
                    step.action["loop_notices"].push_back(
                        {{"tool", name}, {"pattern", notice->pattern}, {"critical", notice->critical}});
                    stopped = notice->critical;
                }
            }
            result = stopped ? json{{"error", "Tool call skipped after loop detection"}, {"skipped", true}}
                             : act(name, args);
            step.toolResult.push_back(result);
            history.push_back(toolMessage(name, result));

            if (failed(result) && recovery && !recoveryActive && !stopped) {
                prompt += "\n\nActive skill: " + recovery->name + "\n" + recovery->content;
                history[0]["content"] = prompt;
                recoveryActive = true;
            }
        }
        emit();
        if (stopped) return {false, "loop_detected", "Agent stopped after detecting a tool loop"};
    }
    return {false, "step_limit", "Agent reached its maximum number of steps"};
}
