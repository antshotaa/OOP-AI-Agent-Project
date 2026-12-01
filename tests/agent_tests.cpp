#include "agent/agent_loop.h"
#include "client/image.h"
#include "client/ollama_client.h"
#include "harness/harness_runner.h"
#include "tools/exec_tool.h"
#include "tools/calc_tool.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <utility>

using nlohmann::json;
namespace fs = std::filesystem;

namespace {
void check(bool condition, const char* description) {
    if (!condition) throw std::runtime_error(description);
}

json call(std::string name, json args) {
    return {{"function", {{"name", std::move(name)}, {"arguments", std::move(args)}}}};
}

json turn(const json& calls) {
    return {{"message", {{"role", "assistant"}, {"content", ""}, {"tool_calls", calls}}},
            {"eval_count", 4}, {"prompt_eval_count", 12}};
}

json final(std::string answer) {
    return {{"message", {{"role", "assistant"}, {"content", std::move(answer)}}}};
}

struct Replay : LLMClient {
    std::vector<json> replies;
    std::vector<json> histories;
    nlohmann::json chat(const json& history, const json&) override {
        histories.push_back(history);
        return replies.at(histories.size() - 1);
    }
};

void testTools(const fs::path& temp) {
    SandboxEnvironment env(temp, {});
    json args = {{"expression", "(3 + 4) * -2 / 4"}};
    auto calc = env.registry().getTool("calculator")->exec(args);
    check(std::abs(calc.at("result").get<double>() + 3.5) < 1e-12, "Arithmetic precedence or decimal division");
    args["expression"] = "7 * 12";
    calc = env.registry().getTool("calculator")->exec(args);
    check(calc.at("result").is_number_integer() && calc.at("result") == 84, "Serialize exact integers without a decimal suffix");
    args["expression"] = "1/0";
    check(env.registry().getTool("calculator")->exec(args).contains("error"), "Division by zero");
    args["expression"] = "1 2";
    check(env.registry().getTool("calculator")->exec(args).contains("error"), "Adjacent numbers");

    check(!env.files().writeFile("../outside.txt", "denied").success, "Workspace traversal");
    check(!env.files().writeFile(".agent-memory.sqlite", "denied").success, "Hidden store access");
    check(env.files().writeFile("nested/note.txt", "hello draft").success, "Nested write");
    args = {{"path", "nested/note.txt"}, {"old_text", "draft"}, {"new_text", "ready"}};
    check(env.registry().getTool("edit_file")->exec(args)["success"] == true, "Edit an exact match");
    check(env.files().readFile("nested/note.txt").content == "hello ready", "Read edited file");

    const auto outside = temp / "outside.txt";
    const auto linkRoot = createRunDirectory(temp, "link-");
    FileManager outer(temp);
    check(outer.writeFile("outside.txt", "original").success, "External fixture");
    std::error_code linkError;
    fs::create_hard_link(outside, linkRoot / "alias.txt", linkError);
    if (!linkError) {
        FileManager inside(linkRoot);
        check(!inside.writeFile("alias.txt", "denied").success, "External hard link");
    }

    args = {{"key", "test'key"}, {"value", "sample"}};
    check(env.registry().getTool("memory_save")->exec(args)["success"] == true, "Memory save");
    args = {{"query", "test'"}};
    check(env.registry().getTool("memory_search")->exec(args)["results"].size() == 1, "Memory search");
    SandboxEnvironment independent(temp, {});
    check(independent.registry().getTool("memory_search")->exec(args)["results"].empty(), "Memory isolation");

    args = {{"command", "echo hello"}};
    const auto exec = env.registry().getTool("exec")->exec(args);
    check(exec["success"] == true && exec["output"].get<std::string>().contains("hello"), "Diagnostic command");
    args["command"] = "echo hello & echo extra";
    check(env.registry().getTool("exec")->exec(args).contains("error"), "Command allowlist");

    ToolRegistry policy({{"calculator", "exec"}, {"exec"}});
    check(policy.registerTool(std::make_unique<Calculator>()), "Runtime registration");
    check(!policy.registerTool(std::make_unique<Calculator>()), "Reject duplicate registration");
    check(policy.registerTool(std::make_unique<ExecTool>()), "Register denied tool");
    check(policy.getTool("exec") == nullptr && policy.getToolDefinitions().size() == 1, "Deny precedence");

    const std::string gif("GIF89a\x02\x00\x03\x00\x00\x00\x00", 13);
    check(env.files().writeFile("sample.gif", gif).success, "Write image fixture");
    args = {{"path", "sample.gif"}};
    const auto dimensions = env.registry().getTool("image_info")->exec(args);
    check(dimensions["width"] == 2 && dimensions["height"] == 3, "Image dimensions");
}

void testLoops() {
    const auto args = json::object();
    LoopDetector repeat;
    check(!repeat.observe("a", args), "No repeat on first call");
    auto warning = repeat.observe("a", args);
    check(warning && !warning->critical && warning->pattern == "repeat", "Repeat warning");
    auto critical = repeat.observe("a", args);
    check(critical && critical->critical, "Repeat critical");

    LoopDetector alternating;
    for (int i = 0; i < 6; ++i) {
        auto notice = alternating.observe(i % 2 == 0 ? "a" : "b", args);
        if (i < 3) check(!notice, "Alternating warm-up");
        if (i == 3) check(notice && !notice->critical && notice->pattern == "ping-pong", "Ping-pong warning");
        if (i == 5) check(notice && notice->critical && notice->pattern == "ping-pong", "Ping-pong critical");
    }
}

void testAgent(const fs::path& temp, const SkillLoader& skills) {
    SandboxEnvironment env(temp, {});
    Replay model;
    model.replies = {
        turn(json::array({call("calculator", {{"expression", "1/0"}}),
                          call("calculator", "{\"expression\":\"6*7\"}")})),
        final("42"),
        final("next answer")
    };
    AgentLoop agent(model, env.registry(), skills, "base", 4);
    auto history = json::array();
    std::vector<Step> steps;
    auto result = agent.run(history, "Read and write this file", {"aW1hZ2U="},
                            [&](const Step& step) { steps.push_back(step); });
    check(result.success && result.answer == "42", "Agent final response");
    check(model.histories[0][0]["content"].get<std::string>().contains("Workspace Files"), "Selected skill");
    check(model.histories[0][1]["images"][0] == "aW1hZ2U=", "Image on user message");
    check(model.histories[1].size() == 5 && model.histories[1][3]["role"] == "tool" &&
          model.histories[1][4]["tool_name"] == "calculator", "Both parallel calls get tool messages");
    const auto calculatorMessage = json::parse(model.histories[1][4]["content"].get<std::string>());
    check(calculatorMessage["tool"] == "calculator" && calculatorMessage["expression"] == "6*7",
          "Tool content identifies the producing call even when chat templates hide tool_name");
    check(model.histories[1][0]["content"].get<std::string>().contains("Error Recovery"), "Recovery skill");
    check(steps.size() == 2 && steps[0].tokens == 16 && steps[0].toolResult[1]["result"] == 42.0,
          "Recorded observations and tokens");
    check(agent.run(history, "Hello").success && model.histories[2][5]["content"] == "42",
          "Previous assistant response retained");
    check(model.histories[2][0]["content"] == "base", "Skills scoped to one run");

    Replay malformed;
    malformed.replies = {turn(json::array({call("write_file", {{"path", "bad.txt"}, {"contents", "x"}}),
                                          call("calculator", json::array())}))};
    AgentLoop invalid(malformed, env.registry(), skills, "base", 1);
    history = json::array();
    check(invalid.run(history, "example").status == "invalid_response" &&
          !env.files().readFile("bad.txt").success, "Validate entire batch before tool execution");

    Replay deferred;
    deferred.replies = {
        turn(json::array({call("calculator", {{"expression", "6 * 7"}}),
                          call("write_file", {{"path", "result.txt"}, {"contents", "guessed"}}),
                          call("calculator", {{"expression", "40 + 2"}})})),
        turn(json::array({call("write_file", {{"path", "result.txt"}, {"contents", "42"}})})),
        final("Saved 42")
    };
    AgentLoop guarded(deferred, env.registry(), skills, "base", 4);
    history = json::array();
    check(guarded.run(history, "Save the calculated result", {}, [&](const Step& step) {
        if (step.id == 0) {
            check(step.toolResult[0]["result"] == 42 && step.toolResult[1].value("skipped", false) &&
                  step.toolResult[2].value("skipped", false), "Only the first read-only group runs");
            check(!env.files().readFile("result.txt").success, "Deferred call leaves no file");
        } else if (step.id == 1) {
            check(step.toolResult[0]["path"] == "result.txt" && step.toolResult[0]["bytes_written"] == 2,
                  "Standalone write returns the exact destination and byte count");
        }
    }).success && env.files().readFile("result.txt").content == "42", "Model can reissue the deferred operation");

    Replay limited;
    limited.replies = {turn(json::array({call("calculator", {{"expression", "2+2"}})}))};
    AgentLoop bounded(limited, env.registry(), skills, "base", 1);
    history = json::array();
    check(bounded.run(history, "example").status == "step_limit" && limited.histories.size() == 1,
          "Max steps is a strict bound");

    Replay looping;
    looping.replies = {turn(json::array({call("calculator", {{"expression", "2+2"}}),
                                         call("calculator", {{"expression", "2+2"}}),
                                         call("calculator", {{"expression", "2+2"}})}))};
    AgentLoop repeated(looping, env.registry(), skills, "base", 4);
    history = json::array();
    check(repeated.run(history, "example").status == "loop_detected" &&
          looping.histories.size() == 1 && history.size() == 6, "Stop and preserve matched tool history");
}

void testHarness(const fs::path& temp, const SkillLoader& skills) {
    const auto tasks = loadTasks("benchmark/tasks.json");
    check(tasks.size() == 10, "Ten benchmark tasks");
    for (const auto& [difficulty, expected] : std::map<std::string, int>{{"easy", 4}, {"medium", 4}, {"hard", 2}}) {
        check(std::ranges::count_if(tasks, [&](const auto& task) { return task.difficulty == difficulty; })
                  == expected, "Benchmark difficulty split");
    }

    Replay model;
    model.replies = {
        turn(json::array({call("write_file", {{"path", "greeting.txt"}, {"contents", "READY"}})})),
        final("Saved greeting.txt"),
        final("Wrong answer")
    };
    HarnessRunner runner(model, skills, "base", "replay-fixture", {});
    auto report = runner.runBatch({tasks[2], tasks[1]}, temp / "report");
    check(report["success_rate"] == 0.5 && report["passed"] == 1, "Batch success rate");
    const auto batch = fs::directory_iterator(temp / "report")->path();
    check(fs::exists(batch / "results.json") && fs::exists(batch / "trajectory_easy_write.json"),
          "Batch and trajectory JSON export");
    check(model.histories[2].size() == 2, "New history per task");
}
}

int main() {
    fs::path temp;
    try {
        temp = createRunDirectory(fs::temp_directory_path(), "oop-agent-test-");
        SkillLoader skills;
        skills.loadSkills("skills");
        check(encodeBase64("foo") == "Zm9v" && encodeBase64("f") == "Zg==" &&
              encodeBase64("fo") == "Zm8=", "Base64 encoding and padding");
        testTools(temp);
        testLoops();
        testAgent(temp, skills);
        testHarness(temp, skills);
        fs::remove_all(temp);
        std::cout << "All agent tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Agent tests failed: " << error.what() << "\nArtifacts: " << temp << '\n';
        return 1;
    }
}
