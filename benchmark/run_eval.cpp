#include "app/config.h"
#include "client/ollama_client.h"
#include "harness/harness_runner.h"
#include "path_utf8.h"

#include <iostream>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    try {
        if (argc > 3 || (argc > 1 && std::string(argv[1]) == "--help")) {
            std::cout << "Usage: run_eval [TASKS_JSON] [OUTPUT_DIRECTORY]\n";
            return argc > 3 ? 2 : 0;
        }
        const auto config = AppConfig::fromEnvironment();
        const auto tasksPath = argc > 1 ? pathFromUtf8(argv[1]) : config.assets / "benchmark/tasks.json";
        const auto outputPath = argc > 2 ? pathFromUtf8(argv[2]) : config.output;
        const auto tasks = loadTasks(tasksPath);
        OllamaClient client(config.baseUrl, config.model, config.temperature, config.maxTokens, config.timeoutSeconds);
        SkillLoader skills;
        skills.loadSkills(config.assets / "skills");
        HarnessRunner harness(client, skills, loadSystemPrompt(config.assets), client.getModel(),
                              config.tools, config.thresholds);
        const auto report = harness.runBatch(tasks, outputPath);
        std::cout << report.at("passed") << '/' << report.at("total")
                  << " passed (" << report.at("success_rate").get<double>() * 100 << "%)\n";
        return report.at("passed") == report.at("total") ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << "Benchmark error: " << error.what() << '\n';
        return 2;
    }
}
