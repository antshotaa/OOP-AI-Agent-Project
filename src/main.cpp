#include "app/config.h"
#include "agent/agent_loop.h"
#include "client/image.h"
#include "client/ollama_client.h"
#include "harness/trajectory.h"
#include "path_utf8.h"

#include <chrono>
#include <iostream>
#include <optional>
#include <stdexcept>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    try {
        std::optional<std::string> prompt;
        std::vector<std::string> images;
        for (int i = 1; i < argc; ++i) {
            const std::string argument = argv[i];
            if (argument == "--help") {
                std::cout << "Usage: OllamaTest [--prompt TEXT] [--image PATH]\n";
                return 0;
            }
            if (i + 1 == argc) throw std::invalid_argument("Missing value after " + argument);
            if (argument == "--prompt") prompt = argv[++i];
            else if (argument == "--image") {
                if (images.size() == 4) throw std::invalid_argument("Use at most four images");
                images.push_back(loadImageBase64(pathFromUtf8(argv[++i])));
            } else throw std::invalid_argument("Unknown option: " + argument);
        }
        if (!images.empty() && !prompt) throw std::invalid_argument("--image requires --prompt");

        const auto config = AppConfig::fromEnvironment();
        OllamaClient client(config.baseUrl, config.model, config.temperature, config.maxTokens, config.timeoutSeconds);
        NativeEnvironment environment(config.workspace, config.tools);
        SkillLoader skills;
        skills.loadSkills(config.assets / "skills");
        AgentLoop agent(client, environment.registry(), skills, loadSystemPrompt(config.assets),
                        config.maxSteps, config.thresholds);
        auto history = nlohmann::json::array();

        const auto run = [&](const std::string& input) {
            const auto output = createRunDirectory(config.output, "chat-");
            Trajectory trajectory("chat", client.getModel());
            const auto start = std::chrono::steady_clock::now();
            auto result = agent.run(history, input, images, [&](const Step& step) { trajectory.record(step); });
            const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start);
            trajectory.finish(std::move(result), elapsed.count());
            writeJson(output / "trajectory_chat.json", trajectory.toJson());
            std::cout << trajectory.result().answer << '\n';
            std::clog << "Trajectory: " << pathToUtf8(output / "trajectory_chat.json") << '\n';
            return trajectory.result().success ? 0 : 1;
        };

        if (prompt) return run(*prompt);
        std::cout << "OOP AI Agent (" << client.getModel() << "). Use /exit to quit.\n";
        std::string input;
        while (std::cout << "> " && std::getline(std::cin, input) && input != "/exit") {
            if (!input.empty()) run(input);
        }
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
