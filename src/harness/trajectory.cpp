#include "trajectory.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace {

bool isAgentErrorAnswer(const std::string& answer) {
    return answer.rfind("Lỗi từ Ollama:", 0) == 0 ||
           answer == "Ollama trả về lỗi không hợp lệ." ||
           answer == "Phản hồi từ LLM không hợp lệ." ||
           answer == "Cấu trúc tool call không hợp lệ." ||
           answer == "Tên tool hoặc arguments không hợp lệ." ||
           answer == "Phản hồi từ LLM không có nội dung hợp lệ." ||
           answer == "Phản hồi cuối cùng từ LLM không hợp lệ." ||
           answer == "LLM không trả về câu trả lời cuối cùng hợp lệ.";
}

bool isLoopDetectedAnswer(const std::string& answer) {
    return answer == "Phát hiện có vòng lặp. Ngừng thực thi.";
}

bool inferToolSuccess(const nlohmann::json& result) {
    if (!result.is_object()) {
        return true;
    }
    if (result.contains("success") && result["success"].is_boolean()) {
        return result["success"].get<bool>();
    }
    if (result.contains("error")) {
        return false;
    }
    return true;
}

} // namespace

nlohmann::json ToolCallRecord::toJson() const {
    return {
        {"tool_name", toolName},
        {"arguments", arguments},
        {"result", result},
        {"success", success}
    };
}

bool Trajectory::usedTool(const std::string& toolName) const {
    for (const auto& call : toolCalls) {
        if (call.toolName == toolName) {
            return true;
        }
    }
    return false;
}

int Trajectory::toolCallCount() const {
    return static_cast<int>(toolCalls.size());
}

int Trajectory::failedToolCallCount() const {
    int count = 0;
    for (const auto& call : toolCalls) {
        if (!call.success) {
            ++count;
        }
    }
    return count;
}

nlohmann::json Trajectory::toJson() const {
    nlohmann::json callsJson = nlohmann::json::array();
    for (const auto& call : toolCalls) {
        callsJson.push_back(call.toJson());
    }

    return {
        {"task_id", taskId},
        {"prompt", prompt},
        {"final_answer", finalAnswer},
        {"tool_calls", callsJson},
        {"tool_call_count", toolCallCount()},
        {"failed_tool_call_count", failedToolCallCount()},
        {"step_count", stepCount},
        {"latency_ms", latencyMs},
        {"loop_detected", loopDetected},
        {"completed", completed},
        {"error_message", errorMessage},
        {"history", history}
    };
}

bool Trajectory::saveToFile(const std::string& filePath) const {
    fs::path path(filePath);
    if (path.has_parent_path()) {
        std::error_code ec;
        fs::create_directories(path.parent_path(), ec);
        if (ec) {
            return false;
        }
    }

    std::ofstream out(filePath);
    if (!out.is_open()) {
        return false;
    }

    out << toJson().dump(4) << '\n';
    return out.good();
}

Trajectory Trajectory::fromHistory(
    const std::string& taskId,
    const std::string& prompt,
    const std::string& finalAnswer,
    const nlohmann::json& history,
    long long latencyMs
) {
    Trajectory traj;
    traj.taskId = taskId;
    traj.prompt = prompt;
    traj.finalAnswer = finalAnswer;
    traj.history = history;
    traj.latencyMs = latencyMs;
    traj.loopDetected = isLoopDetectedAnswer(finalAnswer);

    if (traj.loopDetected || isAgentErrorAnswer(finalAnswer)) {
        traj.completed = false;
        traj.errorMessage = finalAnswer;
    } else {
        traj.completed = !finalAnswer.empty();
    }

    if (!history.is_array()) {
        return traj;
    }

    std::vector<ToolCallRecord> pendingCalls;
    size_t pendingIndex = 0;

    for (const auto& msg : history) {
        if (!msg.is_object() || !msg.contains("role") || !msg["role"].is_string()) {
            continue;
        }

        const std::string role = msg["role"].get<std::string>();
        if (role == "assistant" && msg.contains("tool_calls") && msg["tool_calls"].is_array()) {
            ++traj.stepCount;
            for (const auto& call : msg["tool_calls"]) {
                if (!call.is_object() || !call.contains("function") || !call["function"].is_object()) {
                    continue;
                }
                const auto& fn = call["function"];
                ToolCallRecord record;
                if (fn.contains("name") && fn["name"].is_string()) {
                    record.toolName = fn["name"].get<std::string>();
                }
                if (fn.contains("arguments") && fn["arguments"].is_object()) {
                    record.arguments = fn["arguments"];
                }
                pendingCalls.push_back(std::move(record));
            }
        } else if (role == "tool") {
            nlohmann::json parsedResult = nlohmann::json::object();
            if (msg.contains("content") && msg["content"].is_string()) {
                const std::string raw = msg["content"].get<std::string>();
                try {
                    parsedResult = nlohmann::json::parse(raw);
                } catch (...) {
                    parsedResult = {{"raw", raw}};
                }
            }

            if (pendingIndex < pendingCalls.size()) {
                pendingCalls[pendingIndex].result = parsedResult;
                pendingCalls[pendingIndex].success = inferToolSuccess(parsedResult);
                traj.toolCalls.push_back(std::move(pendingCalls[pendingIndex]));
                ++pendingIndex;
            } else {
                ToolCallRecord extra;
                if (msg.contains("tool_name") && msg["tool_name"].is_string()) {
                    extra.toolName = msg["tool_name"].get<std::string>();
                }
                extra.result = parsedResult;
                extra.success = inferToolSuccess(parsedResult);
                traj.toolCalls.push_back(std::move(extra));
            }
        }
    }

    // Flush any tool calls that didn't receive a corresponding tool message (e.g. loop abort)
    while (pendingIndex < pendingCalls.size()) {
        pendingCalls[pendingIndex].success = false;
        traj.toolCalls.push_back(std::move(pendingCalls[pendingIndex]));
        ++pendingIndex;
    }

    if (traj.completed) {
        ++traj.stepCount;
    }

    return traj;
}
