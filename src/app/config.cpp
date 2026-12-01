#include "config.h"
#include "path_utf8.h"

#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace {
std::string env(const char* key, const std::string& fallback = {}) {
    if (const auto* value = std::getenv(key); value && *value) return value;
    return fallback;
}

long number(const char* name, long fallback, long minimum, long maximum) {
    const auto value = env(name);
    if (value.empty()) return fallback;
    std::size_t used = 0;
    const auto parsed = std::stol(value, &used);
    if (used != value.size() || parsed < minimum || parsed > maximum) {
        throw std::invalid_argument(std::string("Invalid value for ") + name);
    }
    return parsed;
}

std::set<std::string> names(const char* key) {
    std::istringstream input(env(key));
    std::set<std::string> result;
    for (std::string name; std::getline(input, name, ',');) {
        const auto first = name.find_first_not_of(" \t");
        if (first != std::string::npos) {
            result.insert(name.substr(first, name.find_last_not_of(" \t") - first + 1));
        }
    }
    return result;
}
}

AppConfig AppConfig::fromEnvironment() {
    AppConfig config;
    config.baseUrl = env("OLLAMA_BASE_URL", config.baseUrl);
    config.model = env("OLLAMA_MODEL", config.model);
    const auto temperature = env("OLLAMA_TEMPERATURE", "0");
    std::size_t used = 0;
    config.temperature = std::stod(temperature, &used);
    if (used != temperature.size()) throw std::invalid_argument("Invalid OLLAMA_TEMPERATURE");
    config.maxTokens = static_cast<int>(number("OLLAMA_MAX_TOKENS", config.maxTokens, 1, 65536));
    config.timeoutSeconds = number("OLLAMA_TIMEOUT_SECONDS", config.timeoutSeconds, 1, 3600);
    config.maxSteps = static_cast<int>(number("AGENT_MAX_STEPS", config.maxSteps, 1, 100));
    config.thresholds.warning = static_cast<unsigned>(number("AGENT_LOOP_WARNING", 2, 2, 99));
    config.thresholds.critical = static_cast<unsigned>(number("AGENT_LOOP_CRITICAL", 3, 3, 100));
    if (config.thresholds.critical <= config.thresholds.warning) {
        throw std::invalid_argument("AGENT_LOOP_CRITICAL must be larger than AGENT_LOOP_WARNING");
    }
    config.tools.searxngUrl = env("SEARXNG_BASE_URL");
    config.tools.policy.allow = names("AGENT_TOOL_ALLOW");
    config.tools.policy.deny = names("AGENT_TOOL_DENY");
    config.workspace = pathFromUtf8(env("AGENT_WORKSPACE", ".agent-workspace"));
    config.output = pathFromUtf8(env("AGENT_OUTPUT", ".agent-runs"));
    config.assets = pathFromUtf8(env("AGENT_ASSETS", "."));
    return config;
}

std::string loadSystemPrompt(const std::filesystem::path& assets) {
    std::ifstream file(assets / "system_prompt.txt", std::ios::binary);
    if (!file) throw std::runtime_error("Cannot open system_prompt.txt; run at repository root or set AGENT_ASSETS");
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
