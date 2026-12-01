#include "ollama_client.h"
#include "http.h"

#include <cmath>
#include <stdexcept>
#include <utility>

using nlohmann::json;

OllamaClient::OllamaClient(std::string url, std::string model, double temperature,
                           int maxTokens, long timeoutSeconds)
    : endpoint_(http::endpoint(std::move(url), "/api/chat")), model_(std::move(model)),
      temperature_(temperature), maxTokens_(maxTokens), timeoutSeconds_(timeoutSeconds) {
    if (model_.empty() || !std::isfinite(temperature_) || temperature_ < 0 ||
        temperature_ > 2 || maxTokens_ <= 0 || timeoutSeconds_ <= 0) {
        throw std::invalid_argument("Invalid Ollama configuration");
    }
}

json OllamaClient::chat(const json& messages, const json& tools) {
    try {
        json body = {
            {"model", model_}, {"messages", messages}, {"stream", false},
            {"options", {{"temperature", temperature_}, {"num_predict", maxTokens_}}}
        };
        if (!tools.empty()) body["tools"] = tools;
        const auto response = http::request(endpoint_, timeoutSeconds_, body.dump());
        auto data = json::parse(response.body, nullptr, false);
        if (response.status < 200 || response.status >= 300) {
            auto message = "Ollama HTTP " + std::to_string(response.status);
            if (data.is_object() && data.contains("error") && data["error"].is_string()) {
                message += ": " + data["error"].get<std::string>();
            }
            return {{"error", message}};
        }
        if (!data.is_object()) return {{"error", "Malformed Ollama JSON response"}};
        return data;
    } catch (const std::exception& error) {
        return {{"error", error.what()}};
    }
}
