#include "exec_tool.h"

#include <array>
#include <cstdio>
#ifndef _WIN32
#include <sys/wait.h>
#endif

using nlohmann::json;

std::string ExecTool::name() const { return "exec"; }

std::string ExecTool::description() const {
    return "Run a predefined local diagnostic: 'platform', 'echo hello', or 'echo ready'. "
           "Returns stdout and stderr combined, and the process exit code.";
}

json ExecTool::parameters() const {
    return {
        {"type", "object"},
        {"properties", {{"command", {{"type", "string"},
                                      {"enum", {"platform", "echo hello", "echo ready"}}}}}},
        {"required", {"command"}}
    };
}

json ExecTool::exec(json& args) {
    const auto key = args.at("command").get<std::string>();
    const char* command = nullptr;
    if (key == "echo hello") command = "echo hello 2>&1";
    if (key == "echo ready") command = "echo ready 2>&1";
#ifdef _WIN32
    if (key == "platform") command = "ver 2>&1";
#else
    if (key == "platform") command = "/usr/bin/uname -s 2>&1";
#endif
    if (!command) return {{"error", "Command is not in the diagnostics allowlist"}};
#ifdef _WIN32
    auto* pipe = _popen(command, "r");
#else
    auto* pipe = popen(command, "r");
#endif
    if (!pipe) return {{"error", "Cannot start diagnostics"}};
    std::array<char, 256> buffer{};
    std::string output;
    while (std::fgets(buffer.data(), static_cast<int>(buffer.size()), pipe)) {
        output += buffer.data();
    }
#ifdef _WIN32
    const int code = _pclose(pipe);
#else
    const int status = pclose(pipe);
    const int code = status != -1 && WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
    return {{"success", code == 0}, {"exit_code", code}, {"output", output}};
}
