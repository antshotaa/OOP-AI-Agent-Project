#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "agent/agent_loop.h"
#include "agent/loop_detector.h"
#include "agent/skill_loader.h"
#include "client/llm_client.h"
#include "harness/evaluator.h"
#include "harness/harness_runner.h"
#include "harness/trajectory.h"
#include "tools/calc_tool.h"
#include "tools/file_manager.h"
#include "tools/read_file_tool.h"
#include "tools/tool_registry.h"
#include "tools/write_file_tool.h"

namespace fs = std::filesystem;

namespace {

int g_passed = 0;
int g_failed = 0;

void expect(bool condition, const std::string& expr, const char* file, int line) {
    if (!condition) {
        std::ostringstream oss;
        oss << "Assertion failed (" << file << ":" << line << "): " << expr;
        throw std::runtime_error(oss.str());
    }
}

#define EXPECT_TRUE(cond) expect(static_cast<bool>(cond), #cond, __FILE__, __LINE__)
#define EXPECT_FALSE(cond) expect(!static_cast<bool>(cond), "!(" #cond ")", __FILE__, __LINE__)
#define EXPECT_EQ(a, b) expect((a) == (b), #a " == " #b, __FILE__, __LINE__)

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

class ScriptedLLMClient : public LLMClient {
private:
    std::vector<nlohmann::json> _responses;
    size_t _index = 0;

public:
    explicit ScriptedLLMClient(std::vector<nlohmann::json> responses)
        : _responses(std::move(responses)) {}

    nlohmann::json chat(
        const nlohmann::json& /*messages*/,
        const nlohmann::json& /*tools*/
    ) override {
        if (_index >= _responses.size()) {
            return {{"error", "No more scripted responses"}};
        }
        return _responses[_index++];
    }
};

class BenchmarkMockLLMClient : public LLMClient {
public:
    nlohmann::json chat(
        const nlohmann::json& messages,
        const nlohmann::json& /*tools*/
    ) override {
        const auto& last = messages.back();
        if (last.value("role", "") == "tool") {
            std::string combined;
            for (const auto& m : messages) {
                if (m.value("role", "") == "tool") {
                    combined += m.value("content", "") + " ";
                }
            }
            if (combined.find("56088") != std::string::npos) {
                return {{"message", {{"role", "assistant"}, {"content", "123 * 456 = 56088"}}}};
            }
            if (combined.find("2442") != std::string::npos &&
                combined.find("4169") != std::string::npos) {
                return {{"message", {{"role", "assistant"}, {"content", "2442 and 4169"}}}};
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
            return {{"message", {{"role", "assistant"}, {"content", combined}}}};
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
        return {{"message", {{"role", "assistant"}, {"content", "Hello! Here is a clear plan."}}}};
    }
};

void testCalculator() {
    Calculator calc;
    EXPECT_EQ(calc.name(), "Calculator");

    nlohmann::json args1 = {{"expression", "123*456"}};
    nlohmann::json res1 = calc.exec(args1);
    EXPECT_TRUE(res1.contains("result"));
    EXPECT_EQ(res1["result"].get<double>(), 56088.0);

    nlohmann::json args2 = {{"expression", "2+3*4"}};
    nlohmann::json res2 = calc.exec(args2);
    EXPECT_TRUE(res2.contains("result"));
    EXPECT_EQ(res2["result"].get<double>(), 14.0);

    nlohmann::json invalidExpr = {{"expression", "abc"}};
    nlohmann::json resInvalid = calc.exec(invalidExpr);
    EXPECT_TRUE(resInvalid.contains("error"));

    nlohmann::json divZero = {{"expression", "10/0"}};
    nlohmann::json resZero = calc.exec(divZero);
    EXPECT_TRUE(resZero.contains("error"));
}

void testFileManagerAndTools() {
    const fs::path tempRoot = fs::temp_directory_path() / "oop_agent_test_ws";
    std::error_code ec;
    fs::remove_all(tempRoot, ec);
    fs::create_directories(tempRoot, ec);

    FileManager fm(tempRoot);
    WriteFileTool writer(fm);
    ReadFileTool reader(fm);

    nlohmann::json writeArgs = {{"path", "hello.txt"}, {"contents", "Hello OOP Agent"}};
    nlohmann::json writeRes = writer.exec(writeArgs);
    EXPECT_TRUE(writeRes.value("success", false));

    nlohmann::json readArgs = {{"path", "hello.txt"}};
    nlohmann::json readRes = reader.exec(readArgs);
    EXPECT_TRUE(readRes.value("success", false));
    EXPECT_EQ(readRes.value("content", ""), "Hello OOP Agent");

    nlohmann::json escapeArgs = {{"path", "../outside.txt"}};
    nlohmann::json escapeRes = reader.exec(escapeArgs);
    EXPECT_FALSE(escapeRes.value("success", true));

    nlohmann::json missingArgs = {{"path", "does_not_exist.txt"}};
    nlohmann::json missingRes = reader.exec(missingArgs);
    EXPECT_FALSE(missingRes.value("success", true));

    fs::remove_all(tempRoot, ec);
}

void testToolRegistry() {
    ToolRegistry registry;
    EXPECT_TRUE(registry.registerTool(std::make_unique<Calculator>()));
    EXPECT_FALSE(registry.registerTool(std::make_unique<Calculator>()));
    EXPECT_FALSE(registry.registerTool(nullptr));

    EXPECT_TRUE(registry.getTool("Calculator") != nullptr);
    EXPECT_TRUE(registry.getTool("unknown_tool") == nullptr);

    nlohmann::json defs = registry.getToolDefinitions();
    EXPECT_TRUE(defs.is_array());
    EXPECT_EQ(defs.size(), static_cast<size_t>(1));
    EXPECT_EQ(defs[0]["function"]["name"].get<std::string>(), "Calculator");

    // Policy: deny/allow
    registry.denyTool("Calculator");
    EXPECT_TRUE(registry.getTool("Calculator") == nullptr);
    EXPECT_EQ(registry.getToolDefinitions().size(), static_cast<size_t>(0));

    registry.allowTool("Calculator");
    EXPECT_TRUE(registry.getTool("Calculator") != nullptr);
    EXPECT_EQ(registry.getToolDefinitions().size(), static_cast<size_t>(1));
}

void testLoopDetector() {
    LoopDetector detector;
    nlohmann::json argsA = {{"expression", "1+1"}};
    nlohmann::json argsB = {{"expression", "2+2"}};

    EXPECT_FALSE(detector.isLoop("Calculator", argsA));
    EXPECT_FALSE(detector.isLoop("Calculator", argsB));
    EXPECT_FALSE(detector.isLoop("Calculator", argsA));
    EXPECT_FALSE(detector.isLoop("Calculator", argsB));
    EXPECT_FALSE(detector.isLoop("Calculator", argsA));
    EXPECT_FALSE(detector.isLoop("Calculator", argsB));
    EXPECT_FALSE(detector.isLoop("Calculator", argsA));
    EXPECT_FALSE(detector.isLoop("Calculator", argsB));
    EXPECT_FALSE(detector.isLoop("Calculator", argsA));
    EXPECT_FALSE(detector.isLoop("Calculator", argsB));
    EXPECT_TRUE(detector.isLoop("Calculator", argsA));

    LoopDetector thresholdDetector(1, 2);
    EXPECT_EQ(thresholdDetector.checkLoop("exec", argsA), LoopStatus::None);
    EXPECT_EQ(thresholdDetector.checkLoop("exec", argsA), LoopStatus::Warning);
    EXPECT_EQ(thresholdDetector.checkLoop("exec", argsA), LoopStatus::Critical);
}

void testSkillLoader() {
    SkillLoader loader;
    loader.loadSkills("skills");

    const Skill* recovery = loader.findSkill("Error Recovery");
    EXPECT_TRUE(recovery != nullptr);

    const Skill* planner = loader.selectSkill("PLANNING steps for this task");
    EXPECT_TRUE(planner != nullptr);
    EXPECT_EQ(planner->name, "Task Planner");

    const Skill* fileOps = loader.selectSkill("Please read file README.md");
    EXPECT_TRUE(fileOps != nullptr);
    EXPECT_EQ(fileOps->name, "File Operations");
}

void testAgentLoopNormalAndErrorRecovery() {
    const fs::path tempRoot = fs::temp_directory_path() / "oop_agent_loop_ws";
    std::error_code ec;
    fs::remove_all(tempRoot, ec);
    fs::create_directories(tempRoot, ec);

    FileManager fm(tempRoot);
    ToolRegistry registry;
    registry.registerTool(std::make_unique<Calculator>());
    registry.registerTool(std::make_unique<ReadFileTool>(fm));

    SkillLoader loader;
    loader.loadSkills("skills");

    // 1. Multi-tool call
    {
        ScriptedLLMClient client({
            {{"message", {{"role", "assistant"}, {"tool_calls", nlohmann::json::array({
                {{"function", {{"name", "Calculator"}, {"arguments", {{"expression", "2+3"}}}}}},
                {{"function", {{"name", "Calculator"}, {"arguments", {{"expression", "4*5"}}}}}}
            })}}}},
            {{"message", {{"role", "assistant"}, {"content", "Results: 5 and 20"}}}}
        });

        AgentLoop loop(client, registry, loader, "System prompt", 5);
        int hookCalls = 0;
        loop.setStepHook([&hookCalls](const AgentStepEvent& /*evt*/) {
            ++hookCalls;
        });
        nlohmann::json history = nlohmann::json::array({{{"role", "system"}, {"content", "System prompt"}}});
        const std::string ans = loop.run(history, "Compute 2+3 and 4*5");
        EXPECT_EQ(ans, "Results: 5 and 20");
        EXPECT_EQ(hookCalls, 3); // 2 tool calls + 1 final answer
    }

    // 2. Error Recovery activation when read_file fails
    {
        ScriptedLLMClient client({
            {{"message", {{"role", "assistant"}, {"tool_calls", nlohmann::json::array({
                {{"function", {{"name", "read_file"}, {"arguments", {{"path", "missing.txt"}}}}}}
            })}}}},
            {{"message", {{"role", "assistant"}, {"content", "File missing.txt does not exist."}}}}
        });

        AgentLoop loop(client, registry, loader, "System prompt", 5);
        nlohmann::json history = nlohmann::json::array({{{"role", "system"}, {"content", "System prompt"}}});
        const std::string ans = loop.run(history, "Read missing.txt");
        EXPECT_EQ(ans, "File missing.txt does not exist.");
        const std::string sysContent = history[0]["content"].get<std::string>();
        EXPECT_TRUE(sysContent.find("Active Skill: Error Recovery") != std::string::npos);
    }

    // 3. Loop detection abort
    {
        nlohmann::json repeatCall = {{"message", {{"role", "assistant"}, {"tool_calls", nlohmann::json::array({
            {{"function", {{"name", "Calculator"}, {"arguments", {{"expression", "1+1"}}}}}}
        })}}}};
        ScriptedLLMClient client(std::vector<nlohmann::json>(8, repeatCall));

        AgentLoop loop(client, registry, loader, "System prompt", 10);
        nlohmann::json history = nlohmann::json::array({{{"role", "system"}, {"content", "System prompt"}}});
        const std::string ans = loop.run(history, "Loop test");
        EXPECT_EQ(ans, "Phát hiện có vòng lặp. Ngừng thực thi.");
    }

    fs::remove_all(tempRoot, ec);
}

void testTrajectoryAndEvaluators() {
    nlohmann::json history = nlohmann::json::array({
        {{"role", "system"}, {"content", "sys"}},
        {{"role", "user"}, {"content", "Calculate 6*7"}},
        {{"role", "assistant"}, {"tool_calls", nlohmann::json::array({
            {{"function", {{"name", "Calculator"}, {"arguments", {{"expression", "6*7"}}}}}}
        })}},
        {{"role", "tool"}, {"tool_name", "Calculator"}, {"content", R"({"result": 42})"}}
    });

    Trajectory traj = Trajectory::fromHistory("t1", "Calculate 6*7", "The answer is 42.", history, 15);
    EXPECT_TRUE(traj.completed);
    EXPECT_FALSE(traj.loopDetected);
    EXPECT_EQ(traj.toolCallCount(), 1);
    EXPECT_TRUE(traj.usedTool("Calculator"));
    EXPECT_FALSE(traj.usedTool("exec"));

    BenchmarkTask task;
    task.id = "t1";
    task.expectedTools = {"Calculator"};
    task.forbiddenTools = {"exec"};
    task.expectedSubstrings = {"42"};
    task.forbiddenSubstrings = {"error"};
    task.maxToolCalls = 2;

    PlaceholderEvaluator placeholder;
    EvalResult pRes = placeholder.evaluate(task, traj);
    EXPECT_TRUE(pRes.passed);
    EXPECT_EQ(pRes.score, 1.0);

    RuleBasedEvaluator ruleEval;
    EvalResult rRes = ruleEval.evaluate(task, traj);
    EXPECT_TRUE(rRes.passed);
    EXPECT_EQ(rRes.score, 1.0);

    // Negative check: forbidden substring present
    BenchmarkTask badTask = task;
    badTask.forbiddenSubstrings = {"answer"};
    EvalResult badRes = ruleEval.evaluate(badTask, traj);
    EXPECT_FALSE(badRes.passed);
    EXPECT_TRUE(badRes.score < 1.0);
}

void testHarnessEndToEnd() {
    BenchmarkMockLLMClient client;
    const fs::path tempWs = fs::temp_directory_path() / "oop_agent_eval_ws";
    std::error_code ec;
    fs::remove_all(tempWs, ec);
    fs::create_directories(tempWs, ec);
    FileManager fileManager(tempWs);
    // Copy files needed by read_file tasks into isolated temp workspace, or use current_path and clean up benchmark_result.txt.
    FileManager repoFm(fs::current_path());

    ToolRegistry registry;
    registry.registerTool(std::make_unique<Calculator>());
    registry.registerTool(std::make_unique<ReadFileTool>(repoFm));
    registry.registerTool(std::make_unique<WriteFileTool>(repoFm));

    SkillLoader skillLoader;
    skillLoader.loadSkills("skills");

    HarnessRunner runner(client, registry, skillLoader, "You are a helpful AI assistant.", 5);
    std::vector<BenchmarkTask> tasks = runner.loadTasks("benchmark/tasks.json");
    EXPECT_EQ(tasks.size(), static_cast<size_t>(10));

    CompositeEvaluator evaluator;
    evaluator.addEvaluator(std::make_unique<PlaceholderEvaluator>());
    evaluator.addEvaluator(std::make_unique<RuleBasedEvaluator>());
    evaluator.addEvaluator(std::make_unique<FunctionalEvaluator>());

    const fs::path tempOutDir = fs::temp_directory_path() / "oop_agent_eval_out";
    fs::remove_all(tempOutDir, ec);

    BenchmarkSummary summary = runner.runAll(tasks, evaluator, (tempOutDir / "traj").string());
    EXPECT_EQ(summary.totalTasks, 10);
    EXPECT_EQ(summary.passedTasks, 10);
    EXPECT_EQ(summary.failedTasks, 0);
    EXPECT_EQ(summary.passRate, 1.0);

    const fs::path reportPath = tempOutDir / "report.json";
    EXPECT_TRUE(summary.saveReport(reportPath.string()));
    EXPECT_TRUE(fs::exists(reportPath));
    EXPECT_TRUE(fs::exists(tempOutDir / "traj" / "calc_basic.json"));

    fs::remove("benchmark_result.txt", ec);
    fs::remove_all(tempWs, ec);
    fs::remove_all(tempOutDir, ec);
}

} // namespace

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    const std::vector<TestCase> tests = {
        {"Calculator", testCalculator},
        {"FileManagerAndTools", testFileManagerAndTools},
        {"ToolRegistry", testToolRegistry},
        {"LoopDetector", testLoopDetector},
        {"SkillLoader", testSkillLoader},
        {"AgentLoopNormalAndErrorRecovery", testAgentLoopNormalAndErrorRecovery},
        {"TrajectoryAndEvaluators", testTrajectoryAndEvaluators},
        {"HarnessEndToEnd", testHarnessEndToEnd}
    };

    for (const auto& tc : tests) {
        try {
            tc.fn();
            ++g_passed;
            std::cout << "[PASS] " << tc.name << '\n';
        } catch (const std::exception& e) {
            ++g_failed;
            std::cout << "[FAIL] " << tc.name << ": " << e.what() << '\n';
        } catch (...) {
            ++g_failed;
            std::cout << "[FAIL] " << tc.name << ": unknown exception\n";
        }
    }

    std::cout << "\nTest summary: " << g_passed << " passed, " << g_failed << " failed.\n";
    return (g_failed == 0) ? 0 : 1;
}
