#include "tools/memory_tool.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "agent/skill_loader.h"
#include "client/llm_client.h"
#include "client/ollama_client.h"
#include "client/openai_client.h"
#include "harness/evaluator.h"
#include "harness/harness_runner.h"
#include "tools/calc_tool.h"
#include "tools/exec_tool.h"
#include "tools/file_manager.h"
#include "tools/read_file_tool.h"
#include "tools/tool_registry.h"
#include "tools/web_search_tool.h"
#include "tools/write_file_tool.h"

namespace fs = std::filesystem;

namespace {

std::string loadTextFile(const std::string& filePath) {
    std::ifstream file(filePath);
    if (!file.is_open()) {
        throw std::runtime_error("Cannot open file: " + filePath);
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

// Offline mock LLM client for testing the harness & evaluators without Ollama.
class MockLLMClient : public LLMClient {
public:
    nlohmann::json chat(
        const nlohmann::json& messages,
        const nlohmann::json& /*tools*/
    ) override {
        if (!messages.is_array() || messages.empty()) {
            return {{"error", "Empty messages"}};
        }

        const auto& last = messages.back();
        const std::string lastRole = last.value("role", "");

        if (lastRole == "tool") {
            std::string combined;
            for (const auto& msg : messages) {
                if (msg.value("role", "") == "tool") {
                    combined += msg.value("content", "") + " ";
                }
            }
            if (combined.find("56088") != std::string::npos) {
                return {{"message", {{"role", "assistant"}, {"content", "123 * 456 = 56088"}}}};
            }
            if (combined.find("2442") != std::string::npos &&
                combined.find("4169") != std::string::npos) {
                return {{"message", {{"role", "assistant"}, {"content", "Kết quả là 2442 và 4169."}}}};
            }
            if (combined.find("40") != std::string::npos) {
                return {{"message", {{"role", "assistant"}, {"content", "15 + 25 = 40"}}}};
            }
            if (combined.find("C++17") != std::string::npos) {
                return {{"message", {{"role", "assistant"}, {"content", "This project uses C++17."}}}};
            }
            if (combined.find("agent_core") != std::string::npos) {
                return {{"message", {{"role", "assistant"}, {"content", "The core static library target is agent_core."}}}};
            }
            if (combined.find("255") != std::string::npos &&
                combined.find("benchmark_result.txt") == std::string::npos &&
                combined.find("File written") == std::string::npos) {
                return {{"message", {{"role", "assistant"}, {"tool_calls", nlohmann::json::array({
                    {{"function", {{"name", "write_file"}, {"arguments", {{"path", "benchmark_result.txt"}, {"contents", "255"}}}}}}
                })}}}};
            }
            if (combined.find("255") != std::string::npos) {
                return {{"message", {{"role", "assistant"}, {"content", "Calculated 255 and saved to benchmark_result.txt."}}}};
            }
            if (combined.find("144") != std::string::npos) {
                return {{"message", {{"role", "assistant"}, {"content", "Read instructions and 12 * 12 = 144."}}}};
            }
            return {{"message", {{"role", "assistant"}, {"content", "Tool result: " + combined}}}};
        }

        const std::string prompt = last.value("content", "");
        if (prompt.find("123 * 456") != std::string::npos) {
            return {{"message", {{"role", "assistant"}, {"tool_calls", nlohmann::json::array({
                {{"function", {{"name", "Calculator"}, {"arguments", {{"expression", "123*456"}}}}}}
            })}}}};
        }
        if (prompt.find("66 * 37") != std::string::npos) {
            return {{"message", {{"role", "assistant"}, {"tool_calls", nlohmann::json::array({
                {{"function", {{"name", "Calculator"}, {"arguments", {{"expression", "66*37"}}}}}},
                {{"function", {{"name", "Calculator"}, {"arguments", {{"expression", "1907+2262"}}}}}}
            })}}}};
        }
        if (prompt.find("10 / 0") != std::string::npos) {
            return {{"message", {{"role", "assistant"}, {"content", "Division by zero is undefined."}}}};
        }
        if (prompt.find("15 + 25") != std::string::npos) {
            return {{"message", {{"role", "assistant"}, {"tool_calls", nlohmann::json::array({
                {{"function", {{"name", "Calculator"}, {"arguments", {{"expression", "15+25"}}}}}}
            })}}}};
        }
        if (prompt.find("README.md") != std::string::npos) {
            return {{"message", {{"role", "assistant"}, {"tool_calls", nlohmann::json::array({
                {{"function", {{"name", "read_file"}, {"arguments", {{"path", "README.md"}}}}}}
            })}}}};
        }
        if (prompt.find("CMakeLists.txt") != std::string::npos) {
            return {{"message", {{"role", "assistant"}, {"tool_calls", nlohmann::json::array({
                {{"function", {{"name", "read_file"}, {"arguments", {{"path", "CMakeLists.txt"}}}}}}
            })}}}};
        }
        if (prompt.find("15 * 17") != std::string::npos) {
            return {{"message", {{"role", "assistant"}, {"tool_calls", nlohmann::json::array({
                {{"function", {{"name", "Calculator"}, {"arguments", {{"expression", "15*17"}}}}}}
            })}}}};
        }
        if (prompt.find("skill_format_instructions.txt") != std::string::npos) {
            return {{"message", {{"role", "assistant"}, {"tool_calls", nlohmann::json::array({
                {{"function", {{"name", "read_file"}, {"arguments", {{"path", "skill_format_instructions.txt"}}}}}},
                {{"function", {{"name", "Calculator"}, {"arguments", {{"expression", "12*12"}}}}}}
            })}}}};
        }

        return {{"message", {{"role", "assistant"}, {"content", "Xin chào! Tôi có thể giúp bạn giải đáp và lập kế hoạch công việc."}}}};
    }
};

std::unique_ptr<Evaluator> makeEvaluator(const std::string& kind) {
    if (kind == "placeholder") {
        return std::make_unique<PlaceholderEvaluator>();
    }
    if (kind == "functional") {
        return std::make_unique<FunctionalEvaluator>();
    }
    if (kind == "composite") {
        auto comp = std::make_unique<CompositeEvaluator>();
        comp->addEvaluator(std::make_unique<PlaceholderEvaluator>());
        comp->addEvaluator(std::make_unique<RuleBasedEvaluator>());
        comp->addEvaluator(std::make_unique<FunctionalEvaluator>());
        return comp;
    }
    return std::make_unique<RuleBasedEvaluator>();
}

void printUsage() {
    std::cout
        << "Usage: run_eval [options]\n"
        << "  --tasks <path>         Path to tasks JSON (default: benchmark/tasks.json)\n"
        << "  --output <path>        Path to output report JSON (default: benchmark/eval_report.json)\n"
        << "  --trajectories <dir>   Directory to save per-task trajectories (default: benchmark/trajectories)\n"
        << "  --evaluator <name>     Evaluator: rule | placeholder | functional | composite (default: rule)\n"
        << "  --max-steps <n>        Max agent steps per task (default: 5)\n"
        << "  --mock                 Use offline MockLLMClient instead of Ollama\n"
        << "  --openai               Use OpenAI-compatible endpoint (e.g. Strata/ngrok)\n"
        << "  --url <base_url>       Base URL for --openai (e.g. https://xxxx.ngrok-free.app)\n"
        << "  --key <api_key>        Bearer API key for --openai\n"
        << "  --model <name>         Model name for --openai (default: qwen4-35b-a3b)\n"
        << "  --help                 Show this help message\n";
}

} // namespace

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    std::string tasksPath = "benchmark/tasks.json";
    std::string outputPath = "benchmark/eval_report.json";
    std::string trajectoryDir = "benchmark/trajectories";
    std::string evaluatorKind = "rule";
    int maxSteps = 5;
    bool useMock = false;
    bool useOpenAI = false;
    std::string openAiUrl = "http://127.0.0.1:8080";
    std::string openAiKey;
    std::string openAiModel = "qwen4-35b-a3b";

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printUsage();
            return 0;
        } else if (arg == "--mock") {
            useMock = true;
        } else if (arg == "--openai") {
            useOpenAI = true;
        } else if (arg == "--url" && i + 1 < argc) {
            openAiUrl = argv[++i];
        } else if (arg == "--key" && i + 1 < argc) {
            openAiKey = argv[++i];
        } else if (arg == "--model" && i + 1 < argc) {
            openAiModel = argv[++i];
        } else if (arg == "--tasks" && i + 1 < argc) {
            tasksPath = argv[++i];
        } else if (arg == "--output" && i + 1 < argc) {
            outputPath = argv[++i];
        } else if (arg == "--trajectories" && i + 1 < argc) {
            trajectoryDir = argv[++i];
        } else if (arg == "--evaluator" && i + 1 < argc) {
            evaluatorKind = argv[++i];
        } else if (arg == "--max-steps" && i + 1 < argc) {
            maxSteps = std::stoi(argv[++i]);
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << '\n';
            printUsage();
            return 1;
        }
    }

    try {
        std::unique_ptr<LLMClient> client;
        if (useMock) {
            client = std::make_unique<MockLLMClient>();
            std::cout << "Running evaluation in MOCK mode...\n";
        } else if (useOpenAI) {
            client = std::make_unique<OpenAIClient>(openAiUrl, openAiKey, openAiModel);
            std::cout << "Running evaluation with OpenAIClient (" << openAiModel << " @ " << openAiUrl << ")...\n";
        } else {
            client = std::make_unique<OllamaClient>();
            std::cout << "Running evaluation with OllamaClient...\n";
        }

        fs::path workspace = fs::current_path();
        FileManager fileManager(workspace);

        ToolRegistry registry;
        registry.registerTool(std::make_unique<Calculator>());
        registry.registerTool(std::make_unique<ReadFileTool>(fileManager));
        registry.registerTool(std::make_unique<WriteFileTool>(fileManager));
        registry.registerTool(std::make_unique<ExecTool>());
        registry.registerTool(std::make_unique<WebSearchTool>());
        registry.registerTool(std::make_unique<MemorySaveTool>());
        registry.registerTool(std::make_unique<MemorySearchTool>());
        registry.registerTool(std::make_unique<MemoryDeleteTool>());

        SkillLoader skillLoader;
        skillLoader.loadSkills("skills");

        const std::string systemPrompt = loadTextFile("system_prompt.txt");
        auto evaluator = makeEvaluator(evaluatorKind);

        HarnessRunner runner(*client, registry, skillLoader, systemPrompt, maxSteps);
        std::vector<BenchmarkTask> tasks = runner.loadTasks(tasksPath);

        std::cout << "Loaded " << tasks.size() << " task(s) from " << tasksPath << '\n';
        BenchmarkSummary summary = runner.runAll(tasks, *evaluator, trajectoryDir);

        summary.printSummary(std::cout);

        if (summary.saveReport(outputPath)) {
            std::cout << "\nSaved evaluation report to: " << outputPath << '\n';
        } else {
            std::cerr << "\nWarning: Failed to save report to: " << outputPath << '\n';
        }

        return (summary.failedTasks == 0) ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << '\n';
        return 1;
    }
}
